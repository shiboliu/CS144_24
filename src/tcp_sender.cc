#include "tcp_sender.hh"
#include "tcp_config.hh"

using namespace std;

uint64_t TCPSender::sequence_numbers_in_flight() const
{
  return next_seqno_ - last_acked_seqno_;
}

uint64_t TCPSender::consecutive_retransmissions() const
{
  return consecutive_retransmissions_;
}

void TCPSender::push( const TransmitFunction& transmit )
{
  // 零窗口探测
  uint64_t effective_window = ( window_size_ == 0 ) ? 1 : window_size_;

  // 尽可能多地发送
  while ( effective_window > sequence_numbers_in_flight() ) {
    if ( fin_sent_ )
      break;

    TCPSenderMessage msg;
    msg.seqno = Wrap32::wrap( next_seqno_, isn_ );

    // 同步 RST 状态
    msg.RST = input_.has_error();

    if ( !syn_sent_ ) {
      msg.SYN = true;
      syn_sent_ = true;
    }

    uint64_t remaining_capacity = effective_window - sequence_numbers_in_flight() - msg.sequence_length();
    uint64_t payload_len = min(
      { static_cast<uint64_t>( TCPConfig::MAX_PAYLOAD_SIZE ), remaining_capacity, reader().bytes_buffered() } );

    if ( payload_len > 0 ) {
      string_view buffer = reader().peek();
      msg.payload = string( buffer.substr( 0, payload_len ) );
      input_.reader().pop( payload_len );
    }

    if ( !fin_sent_ && reader().is_finished()
         && ( sequence_numbers_in_flight() + msg.sequence_length() < effective_window ) ) {
      msg.FIN = true;
      fin_sent_ = true;
    }

    // 即使 sequence_length 为 0，如果 RST 为 true，也应该允许发送并退出
    if ( msg.sequence_length() == 0 && !msg.RST )
      break;

    transmit( msg );

    // 如果报文占据序列号，才进行重传队列管理
    if ( msg.sequence_length() > 0 ) {
      if ( !timer_running_ ) {
        timer_running_ = true;
        timer_ms_ = 0;
      }
      outstanding_segments_.push( msg );
      next_seqno_ += msg.sequence_length();
    }

    // 如果发送了 RST 或 FIN，通常发送端就不再继续循环了
    if ( msg.RST || msg.FIN )
      break;
  }
}

TCPSenderMessage TCPSender::make_empty_message() const
{
  return { Wrap32::wrap( next_seqno_, isn_ ), false, {}, false, input_.has_error() };
}

void TCPSender::receive( const TCPReceiverMessage& msg )
{
  if ( msg.RST ) {
    input_.set_error();
    return;
  }

  window_size_ = msg.window_size;

  if ( !msg.ackno.has_value() )
    return;

  uint64_t abs_ackno = msg.ackno->unwrap( isn_, last_acked_seqno_ );

  // 丢弃不可靠的确认号 (未来的 seqno 或已经被确认过的 seqno)
  if ( abs_ackno > next_seqno_ || abs_ackno < last_acked_seqno_ )
    return;

  // 只有确认了新数据才重置 RTO
  if ( abs_ackno > last_acked_seqno_ ) {
    last_acked_seqno_ = abs_ackno;
    cur_RTO_ms_ = initial_RTO_ms_;
    consecutive_retransmissions_ = 0;

    // 重置计时器
    timer_ms_ = 0;

    // 清空已被确认的报文
    while ( !outstanding_segments_.empty() ) {
      auto& front_msg = outstanding_segments_.front();
      uint64_t msg_end_seqno = front_msg.seqno.unwrap( isn_, last_acked_seqno_ ) + front_msg.sequence_length();

      if ( msg_end_seqno <= last_acked_seqno_ ) {
        outstanding_segments_.pop();
      } else {
        break;
      }
    }

    // 如果还有在途报文，重启计时器；否则关闭
    timer_running_ = !outstanding_segments_.empty();
  }

  // 确认收到新窗口信息后，尝试发送新数据
}

void TCPSender::tick( uint64_t ms_since_last_tick, const TransmitFunction& transmit )
{
  if ( !timer_running_ )
    return;

  timer_ms_ += ms_since_last_tick;

  // 超时重传
  if ( timer_ms_ >= cur_RTO_ms_ && !outstanding_segments_.empty() ) {
    // 仅重传最早的未确认段
    transmit( outstanding_segments_.front() );

    // 如果窗口不为 0，才进行退避，延长当前超时时间
    // window_size_ > 0 这个判断是在区分 拥塞控制 和 流量控制
    // 窗口>0，网络丢了包，必须指数退避，计入重传次数
    // 窗口=0，对端没地方放，只是探针，别退避，别计数，保持固定频率探针
    if ( window_size_ > 0 ) {
      consecutive_retransmissions_++;
      cur_RTO_ms_ *= 2;
    }

    // 重置计时器
    timer_ms_ = 0;
  }
}