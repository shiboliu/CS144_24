#include "reassembler.hh"

#include <vector>

using namespace std;

void Reassembler::insert( uint64_t first_index, string data, bool is_last_substring )
{
  // 1. 处理 EOF 标记，保证 eof 之前的数据被接收
  if ( is_last_substring ) {
    eof_idx_ = first_index + data.length();
  }

  // 2. 计算当前可接受的索引范围 [next_expected, upper_bound)
  uint64_t upper_bound = next_expected_idx_ + output_.writer().available_capacity();

  // 3. 裁剪输入数据，使其落在有效窗口内
  uint64_t first_idx = max( first_index, next_expected_idx_ );
  uint64_t last_idx = min( first_index + data.length(), upper_bound );

  if ( first_idx < last_idx ) {
    // 提取有效部分的字符串
    string valid_data = data.substr( first_idx - first_index, last_idx - first_idx );
    add_to_storage( first_idx, std::move( valid_data ) );
  }

  // 4. 将 storage 中准备就绪的连续区间写入 ByteStream
  while ( !buf_.empty() && buf_.begin()->begin == next_expected_idx_ ) {
    auto it = buf_.begin();
    next_expected_idx_ = it->end();
    bytes_pending_ -= it->data.length();
    output_.writer().push( std::move( it->data ) );
    buf_.erase( it );
  }

  // 5. 检查是否可以关闭流
  if ( next_expected_idx_ == eof_idx_ ) {
    output_.writer().close();
  }
}

void Reassembler::add_to_storage( uint64_t first_index, string data )
{
  Interval new_int { first_index, std::move( data ) };

  // 查找第一个起始位置不小于 new_int.begin 的区间 O(log N)
  auto it = buf_.lower_bound( new_int );

  // --- 向后合并 (Merge with successors) ---
  while ( it != buf_.end() && it->begin <= new_int.end() ) {
    if ( it->end() > new_int.end() ) {
      // 部分重叠，截取后缀并拼接到新区间
      new_int.data += it->data.substr( new_int.end() - it->begin );
    }
    bytes_pending_ -= it->data.length();
    it = buf_.erase( it ); // 删除被合并的旧区间
  }

  // --- 向前合并 (Merge with predecessor) ---
  it = buf_.lower_bound( new_int );
  if ( it != buf_.begin() ) {
    auto prev = std::prev( it );
    if ( prev->end() >= new_int.begin ) {
      if ( prev->end() >= new_int.end() ) {
        // 新区间被完全包含在之前的区间中，直接放弃
        return;
      }
      // 部分重叠，截取新区间后缀拼接到前一个区间
      string combined_data = prev->data + new_int.data.substr( prev->end() - new_int.begin );
      uint64_t combined_begin = prev->begin;

      bytes_pending_ -= prev->data.length();
      buf_.erase( prev );

      new_int.begin = combined_begin;
      new_int.data = std::move( combined_data );
    }
  }

  // 最后插入合并后的区间
  bytes_pending_ += new_int.data.length();
  buf_.insert( std::move( new_int ) );
}

uint64_t Reassembler::bytes_pending() const
{
  return bytes_pending_;
}
