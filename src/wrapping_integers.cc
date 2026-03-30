#include "wrapping_integers.hh"

#include <cstdlib> // c std lib

using namespace std;

//
// (absolute seqno + zero_point) % (1 << 32) = seqno
// uint32_t 相加溢出后会相当于 % (1 << 32)
//
Wrap32 Wrap32::wrap( uint64_t n, Wrap32 zero_point )
{
  return Wrap32 { zero_point + static_cast<uint32_t>( n ) };
}

/* absolute seqno = n * (1 << 32) + (seqno - zero_point)，n 未知 */
uint64_t Wrap32::unwrap( Wrap32 zero_point, uint64_t checkpoint ) const
{
  uint32_t offset = this->raw_value_ - zero_point.raw_value_;
  uint64_t tmp = ( checkpoint & 0xFFFFFFFF00000000 ) + offset;
  uint64_t ans = tmp;
  // 无需考虑上溢，进行类型转换，+ ( 1UL << 32 )
  if ( abs( static_cast<int64_t>( tmp + ( 1UL << 32 ) - checkpoint ) )
       < abs( static_cast<int64_t>( tmp - checkpoint ) ) ) {
    ans = tmp + ( 1UL << 32 );
  }
  // 考虑下溢，- ( 1UL << 32 )
  if ( tmp >= ( 1UL << 32 )
       && abs( static_cast<int64_t>( tmp - ( 1UL << 32 ) - checkpoint ) )
            < abs( static_cast<int64_t>( ans - checkpoint ) ) ) {
    ans = tmp - ( 1UL << 32 );
  }
  return ans;
}