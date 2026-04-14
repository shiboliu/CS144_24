#include <iostream>

#include "arp_message.hh"
#include "exception.hh"
#include "network_interface.hh"

using namespace std;

// \param[in] ethernet_address Ethernet (what ARP calls "hardware") address of the interface
// \param[in] ip_address IP (what ARP calls "protocol") address of the interface
NetworkInterface::NetworkInterface( string_view name,
                                    shared_ptr<OutputPort> port,
                                    const EthernetAddress& ethernet_address,
                                    const Address& ip_address )
  : name_( name )
  , port_( notnull( "OutputPort", move( port ) ) )
  , ethernet_address_( ethernet_address )
  , ip_address_( ip_address )
{
  cerr << "DEBUG: Network interface has Ethernet address " << to_string( ethernet_address ) << " and IP address "
       << ip_address.ip() << "\n";
}

// \param[in] dgram the IPv4 datagram to be sent
// \param[in] next_hop the IP address of the interface to send it to (typically a router or default gateway, but
// may also be another host if directly connected to the same network as the destination) Note: the Address type
// can be converted to a uint32_t (raw 32-bit IP address) by using the Address::ipv4_numeric() method.
void NetworkInterface::send_datagram( const InternetDatagram& dgram, const Address& next_hop )
{
  const AddressNumeric next_hop_numeric { next_hop.ipv4_numeric() };
  // know dst_mac_addr
  if ( ARP_cache_.contains( next_hop_numeric ) ) {
    const EthernetAddress& dst { ARP_cache_[next_hop_numeric].first };
    transmit( { { dst, ethernet_address_, EthernetHeader::TYPE_IPv4 }, serialize( dgram ) } );
    return;
  }
  // unknow dst_mac_addr
  dgrams_waitting_[next_hop_numeric].emplace_back( dgram ); // ipgram 排队
  if ( waitting_timer_.contains( next_hop_numeric ) ) {     // 已经发送 arp 广播 ip
    return;
  }

  waitting_timer_.emplace( next_hop_numeric, Timer {} ); // 计时
  const ARPMessage arp_request { make_arp( ARPMessage::OPCODE_REQUEST, {}, next_hop_numeric ) };
  transmit( { { ETHERNET_BROADCAST, ethernet_address_, EthernetHeader::TYPE_ARP },
              serialize( arp_request ) } ); // 发送 arp 广播 ip
}

// \param[in] frame the incoming Ethernet frame
void NetworkInterface::recv_frame( const EthernetFrame& frame )
{
  // dst 不是广播地址也不是自己的mac地址，不予理会
  if ( frame.header.dst != ethernet_address_ && frame.header.dst != ETHERNET_BROADCAST ) {
    return;
  }

  // IPv4
  if ( frame.header.type == EthernetHeader::TYPE_IPv4 ) {
    InternetDatagram ipv4_datagram;
    if ( parse( ipv4_datagram, frame.payload ) ) {
      // 将 payload 解析为 InternetDatagram 并送到 datagrams_received_
      datagrams_received_.emplace( move( ipv4_datagram ) );
    }
    return;
  }

  // ARP
  if ( frame.header.type == EthernetHeader::TYPE_ARP ) {
    ARPMessage msg;
    if ( not parse( msg, frame.payload ) ) { // 解析失败
      return;
    }

    const AddressNumeric sender_ip { msg.sender_ip_address };
    const EthernetAddress sender_eth { msg.sender_ethernet_address };
    ARP_cache_[sender_ip] = { sender_eth, Timer {} }; // 记录映射

    // 如果是 arp request 且是询问自己的 mac addr，发送 arp reply
    if ( msg.opcode == ARPMessage::OPCODE_REQUEST and msg.target_ip_address == ip_address_.ipv4_numeric() ) {
      const ARPMessage arp_reply { make_arp( ARPMessage::OPCODE_REPLY, sender_eth, sender_ip ) };
      transmit( { { sender_eth, ethernet_address_, EthernetHeader::TYPE_ARP }, serialize( arp_reply ) } );
    }

    // 处理积压的ipgram
    if ( dgrams_waitting_.contains( sender_ip ) ) {
      for ( const auto& dgram : dgrams_waitting_[sender_ip] ) {
        transmit( { { sender_eth, ethernet_address_, EthernetHeader::TYPE_IPv4 }, serialize( dgram ) } );
      }
      dgrams_waitting_.erase( sender_ip );
      waitting_timer_.erase( sender_ip );
    }
  }
}

// \param[in] ms_since_last_tick the number of milliseconds since the last call to this method
void NetworkInterface::tick( const size_t ms_since_last_tick )
{
  // * erase_if 20，
  // 删除过期映射 ARP Cache
  erase_if( ARP_cache_, [&]( auto&& item ) noexcept -> bool {
    return item.second.second.tick( ms_since_last_tick ).expired( ARP_ENTRY_TTL_ms );
  } );

  // 删除过期 arp 请求 ip
  erase_if( waitting_timer_, [&]( auto&& item ) noexcept -> bool {
    return item.second.tick( ms_since_last_tick ).expired( ARP_RESPONSE_TTL_ms );
  } );
}

auto NetworkInterface::make_arp( uint16_t opcode,
                                 const EthernetAddress& target_ethernet_address,
                                 uint32_t target_ip_address ) const noexcept -> ARPMessage
{
  ARPMessage arp;
  arp.opcode = opcode; // request or reply
  arp.sender_ethernet_address = ethernet_address_;
  arp.sender_ip_address = ip_address_.ipv4_numeric();
  arp.target_ethernet_address = target_ethernet_address;
  arp.target_ip_address = target_ip_address;
  return arp;
}