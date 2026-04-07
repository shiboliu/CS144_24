#include "tcp_receiver.hh"
#include "wrapping_integers.hh"

using namespace std;

void TCPReceiver::receive( TCPSenderMessage message )
{
  if ( writer().has_error() )
    return;
  if ( message.RST ) {
    reader().set_error();
    return;
  }
  if ( !zero_point_.has_value() ) {
    if ( !message.SYN )
      return;
    zero_point_.emplace( message.seqno );
  }
  uint64_t checkpoint = writer().bytes_pushed() + static_cast<uint64_t>( message.SYN );
  uint64_t abs_seqno = message.seqno.unwrap( zero_point_.value(), checkpoint );
  uint64_t stream_idx = abs_seqno + static_cast<uint64_t>( message.SYN ) - 1;
  reassembler_.insert( stream_idx, move( message.payload ), message.FIN );
}

TCPReceiverMessage TCPReceiver::send() const
{
  uint16_t window_size
    = static_cast<uint16_t>( min( writer().available_capacity(), static_cast<uint64_t>( UINT16_MAX ) ) );
  if ( zero_point_.has_value() ) {
    Wrap32 ackno
      = Wrap32::wrap( writer().bytes_pushed() + static_cast<uint64_t>( writer().is_closed() ), zero_point_.value() )
        + 1;
    return { ackno, window_size, writer().has_error() };
  } else {
    return { nullopt, window_size, writer().has_error() };
  }
}
