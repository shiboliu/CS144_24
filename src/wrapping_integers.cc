#include "wrapping_integers.hh"

#include <cstdlib> // c std lib

using namespace std;

// (absolute seqno + zero_point) % (1 << 32) = seqno
// uint32_t 相加溢出后会相当于 % (1 << 32)
Wrap32 Wrap32::wrap( uint64_t n, Wrap32 zero_point )
{
  // 利用 uint32_t 的自动溢出特性，相当于执行了 n mod 2^32
  return zero_point + static_cast<uint32_t>( n ); // * C++ 类型转换
}

// absolute seqno = n * (1 << 32) + (seqno - zero_point)，n 未知
// checkpoint 与真实值距离小于 2^31
uint64_t Wrap32::unwrap( Wrap32 zero_point, uint64_t checkpoint ) const
{
  // 计算 checkpoint 对应的 32 位值
  uint32_t checkpoint_32 = wrap( checkpoint, zero_point ).raw_value_;

  // 计算当前 raw_value_ 与 checkpoint_32 之间的 32 位差距
  // * 将其强制转换为 int32_t
  // 这样在 2^32 的圆环上，它会自动选择最短的路径（正向或反向），范围在 [-2^31, 2^31 - 1] 之间
  int32_t offset = raw_value_ - checkpoint_32;

  // 将这个位移应用到 64 位的 checkpoint 上
  uint64_t result = checkpoint + offset;

  // 处理边缘情况：下溢出（Underflow）
  // 如果 checkpoint 很小，而 offset 是负数，result 可能会因为 uint64 溢出变成一个巨大的数
  // 此时绝对序列号不可能是负的，所以我们要把它加回一个周期 (2^32)
  if ( offset < 0 && result > checkpoint ) {
    return result + ( 1ULL << 32 );
  }

  // * 不考虑上溢，不可能 1ULL << 64

  return result;
}