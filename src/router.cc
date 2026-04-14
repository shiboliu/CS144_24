#include "router.hh"

#include <bit>
#include <cstddef>
#include <iostream>
#include <optional>
#include <ranges>

using namespace std;

// route_prefix: The "up-to-32-bit" IPv4 address prefix to match the datagram's destination address against
// prefix_length: For this route to be applicable, how many high-order (most-significant) bits of
//    the route_prefix will need to match the corresponding bits of the datagram's destination address?
// next_hop: The IP address of the next hop. Will be empty if the network is directly attached to the router (in
//    which case, the next hop address should be the datagram's final destination).
// interface_num: The index of the interface to send the datagram out on.
void Router::add_route( const uint32_t route_prefix,
                        const uint8_t prefix_length,
                        const optional<Address> next_hop,
                        const size_t interface_num )
{
  // * rotr 20 循环右移
  routing_table_[prefix_length][rotr( route_prefix, 32 - prefix_length )] = { interface_num, next_hop };
}

// 遍历所有接口，并将每个传入的数据报路由到其正确的传出接口
void Router::route()
{
  for ( const auto& interface : _interfaces ) {                    // 遍历所有接口
    auto&& datagrams_received { interface->datagrams_received() }; // 左值引用
    while ( not datagrams_received.empty() ) {                     // 遍历当前接接收到的数据报
      InternetDatagram datagram { move( datagrams_received.front() ) };
      datagrams_received.pop();

      if ( datagram.header.ttl <= 1 ) { // TTL
        continue;
      }
      datagram.header.ttl -= 1;
      datagram.header.compute_checksum(); // 检验和

      const optional<info>& mp { match( datagram.header.dst ) }; // 最长前缀匹配
      if ( not mp.has_value() ) {                                // 没有默认路由，丢弃
        continue;
      }
      const auto& [num, next_hop] { mp.value() };
      _interfaces[num]->send_datagram( datagram,
                                       next_hop.value_or( Address::from_ipv4_numeric( datagram.header.dst ) ) );
    }
  }
}

[[nodiscard]] auto Router::match( uint32_t addr ) const noexcept -> optional<info>
{
  auto adaptor = views::filter( [&addr]( const auto& mp ) { return mp.contains( addr >>= 1 ); } )
                 | views::transform( [&addr]( const auto& mp ) -> info { return mp.at( addr ); } );
  auto res { routing_table_ | views::reverse | adaptor | views::take( 1 ) }; //
  return res.empty() ? nullopt : optional<info> { res.front() };
}

// 20 管道
// 20 惰性视图