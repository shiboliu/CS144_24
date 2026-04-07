#pragma once

#include "wrapping_integers.hh"

#include <optional> // * 17，一个包装对象，它要么包含一个 T 类型的值，要么什么都不包含（为空）

//
// The TCPReceiverMessage structure contains the information sent from a TCP receiver to its sender.
// It contains three fields:
// 1) The acknowledgment number (ackno): the *next* sequence number needed by the TCP Receiver.
//    This is an optional field that is empty if the TCPReceiver hasn't yet received the Initial Sequence Number.
// 2) The window size. This is the number of sequence numbers that the TCP receiver is interested
//    to receive, starting from the ackno if present. The maximum value is 65,535 (UINT16_MAX from
//    the <cstdint> header).
// 3) The RST (reset) flag. If set, the stream has suffered an error and the connection should be aborted.
//
struct TCPReceiverMessage
{
  std::optional<Wrap32> ackno {};
  uint16_t window_size {};
  bool RST {};
};
