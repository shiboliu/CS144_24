#include "byte_stream.hh"

using namespace std;

// 成员变量的初始化顺序应该与它们在类中声明的顺序保持一致，以避免编译器警告和潜在的程序逻辑错误
ByteStream::ByteStream( uint64_t capacity ) : capacity_( capacity ) {}

bool Writer::is_closed() const
{
  return closed_;
}

void Writer::push( string data )
{
  if ( data.empty() || available_capacity() == 0 ) {
    return;
  }

  uint64_t len = min( data.size(), available_capacity() );
  if ( len < data.size() ) {
    data.resize( len ); // size变小，后面添加'\0'，capacity 不变
  }

  bytes_pushed_ += len;
  bytes_buffered_ += len;

  // 将数据移动进容器，避免深度拷贝
  buffer_.emplace_back( std::move( data ) );

  // 如果之前是空的，需要初始化视图
  if ( buffer_.size() == 1 ) {
    front_view_ = buffer_.front();
  }
}

void Writer::close()
{
  closed_ = true;
}

uint64_t Writer::available_capacity() const
{
  return capacity_ - bytes_buffered_;
}

uint64_t Writer::bytes_pushed() const
{
  return bytes_pushed_;
}

bool Reader::is_finished() const
{
  return bytes_buffered_ == 0 && closed_;
}

uint64_t Reader::bytes_popped() const
{
  return bytes_popped_;
}

// 返回视图而非拷贝，时间复杂度 O(1)
// 只要不 pop_front() 那块，视图就有效
// string_view 必须指向连续内存
string_view Reader::peek() const
{
  return front_view_;
}

void Reader::pop( uint64_t len )
{
  uint64_t n = min( len, bytes_buffered_ );
  bytes_popped_ += n;
  bytes_buffered_ -= n;

  while ( n > 0 && !buffer_.empty() ) {
    if ( n >= front_view_.size() ) { // 当前第一个块被完全弹出
      n -= front_view_.size();
      buffer_.pop_front();
      if ( buffer_.empty() ) {
        front_view_ = {};
      } else {
        front_view_ = buffer_.front();
      }
    } else { // 当前块只弹出了一部分，仅移动视图指针 O(1)，避免了频繁的字符串切片（Substr）和内存拷贝
      front_view_.remove_prefix( n );
      n = 0;
    }
  }
}

uint64_t Reader::bytes_buffered() const
{
  return bytes_buffered_;
}
