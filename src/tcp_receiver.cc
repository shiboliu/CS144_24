#include "tcp_receiver.hh"
#include "wrapping_integers.hh"

using namespace std;

void TCPReceiver::receive( TCPSenderMessage message )
{
  // RST 是网络层发来的强制终止信号，优先级永远高于本地状态
  // 处理 RST (Reset)
  if ( message.RST ) {
    reader().set_error();
    return;
  }

  // 如果 Writer 已经报错，不再处理
  if ( writer().has_error() ) {
    return;
  }

  // 处理 SYN (建立连接)
  if ( !zero_point_.has_value() ) {
    if ( !message.SYN ) {
      return; // 还没收到 SYN 之前，丢弃所有包
    }
    zero_point_ = message.seqno;
  }

  // 索引转换
  // checkpoint 是期望收到的下一个字节的绝对序列号
  // AbsSeq 0 是 SYN, 所以对应的绝对序列号起点是 bytes_pushed + 1
  uint64_t checkpoint = writer().bytes_pushed() + 1;
  uint64_t abs_seqno = message.seqno.unwrap( zero_point_.value(), checkpoint );

  // 计算 Stream Index (Reassembler 使用的索引)
  // SYN 占据了 AbsSeq 0，因此 Stream Index = AbsSeq - 1
  // 如果当前 message 包含 SYN，payload 的起始 AbsSeq 是 abs_seqno + 1
  // 那么它的 Stream Index 就是 (abs_seqno + 1) - 1 = abs_seqno
  // 如果不包含 SYN，abs_seqno 本身就是 payload 第一个字节的 AbsSeq，
  // 那么它的 Stream Index 就是 abs_seqno - 1
  uint64_t first_index = abs_seqno + ( message.SYN ? 1 : 0 ) - 1;

  // 插入重组器
  // 注意：stream_index 如果出现 abs_seqno=0 且 SYN=false 的异常情况（非法包），
  // 这里需要确保不会发生 uint64 下溢，但逻辑上由 unwrap 和 checkpoint 保证了 abs_seqno >= 1
  reassembler_.insert( first_index, std::move( message.payload ), message.FIN );
}

TCPReceiverMessage TCPReceiver::send() const
{
  TCPReceiverMessage msg;

  // 计算 Window Size (16位)，截断，无符号整数之间的转换是模 2^N 运算
  msg.window_size
    = static_cast<uint16_t>( min( writer().available_capacity(), static_cast<uint64_t>( UINT16_MAX ) ) );

  // 计算 ACK No
  if ( zero_point_.has_value() ) {
    // Ackno 是接收方期待的下一个绝对序列号，1 (SYN) + 已推入流的字节数
    uint64_t abs_ackno = writer().bytes_pushed() + 1;

    // 如果流已关闭（FIN 已重组完成），FIN 也要占据一个序号
    if ( writer().is_closed() ) {
      abs_ackno += 1;
    }

    msg.ackno = Wrap32::wrap( abs_ackno, zero_point_.value() );
  }

  msg.RST = writer().has_error();

  return msg;
}
