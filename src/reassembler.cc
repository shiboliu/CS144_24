#include "reassembler.hh"

#include <vector>

using namespace std;

void Reassembler::insert( uint64_t first_index, string data, bool is_last_substring )
{
  if ( is_last_substring ) {
    eof_idx_ = first_index + data.length();
  }

  // uint64_t b_window_begin_idx = next_expected_idx_;
  uint64_t b_window_end_idx = next_expected_idx_ + output_.writer().available_capacity();

  if ( !( first_index > b_window_end_idx || first_index + data.length() <= next_expected_idx_ ) ) {
    uint64_t data_valid_begin_idx = max( first_index, next_expected_idx_ );
    uint64_t data_valid_end_idx = min( first_index + data.length(), b_window_end_idx );

    buf_.insert( { data.substr( data_valid_begin_idx - first_index, data_valid_end_idx - data_valid_begin_idx ),
                   data_valid_begin_idx,
                   data_valid_end_idx } );

    vector<Interval> tmp;
    tmp.emplace_back( *buf_.begin() );
    for ( auto it = ++buf_.begin(); it != buf_.end(); ++it ) {
      if ( it->begin_idx > tmp.back().end_idx ) {
        tmp.emplace_back( *it );
      } else if ( it->end_idx <= tmp.back().end_idx ) {
        continue;
      } else {
        tmp.back().data.append( it->data.substr( tmp.back().end_idx - it->begin_idx ) );
        tmp.back().end_idx = it->end_idx;
      }
    }

    if ( tmp.front().begin_idx == next_expected_idx_ ) {
      output_.writer().push( tmp.front().data );
      next_expected_idx_ = tmp.front().end_idx;
      buf_ = { tmp.begin() + 1, tmp.end() };
    } else {
      buf_ = { tmp.begin(), tmp.end() };
    }
  }

  if ( next_expected_idx_ == eof_idx_ ) {
    output_.writer().close();
  }
}

uint64_t Reassembler::bytes_pending() const
{
  uint64_t bytes { 0 };
  for ( auto i : buf_ ) {
    bytes += i.end_idx - i.begin_idx;
  }
  return bytes;
}
