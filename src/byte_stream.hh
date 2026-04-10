// 在代码实现中，使用 class Writer : public ByteStream 这种继承方式在单线程实验中可行
// 但现实中倾向于组合（Composition）设计
// 理想情况下，Reader 和 Writer 应该是 ByteStream 的内部接口类，共享同一份状态，而不是各自独立拥有缓冲区
// 非线程安全

// #ifndef/#define/#endif 条件编译
// C++ 的预处理器会把 #include 直接展开，一个头文件被多处包含就会被复制多次，类定义重复直接编译报错
#pragma once

#include <cstdint>
#include <deque> // 双端队列容器，分块数组的数组
#include <string>
#include <string_view> // * 17 视图，零拷贝读取

class Reader;
class Writer;

// 维护底层状态（私有数据）
// 存储 `deque<string>` 块缓冲区，不直接暴露给用户
class ByteStream
{
public:
  // * 避免单参隐式转换
  explicit ByteStream( uint64_t capacity );

  // Helper functions (provided) to access the ByteStream's Reader and Writer interfaces
  Reader& reader();
  const Reader& reader() const;
  Writer& writer();
  const Writer& writer() const;

  void set_error() { error_ = true; };       // Signal that the stream suffered an error.
  bool has_error() const { return error_; }; // Has the stream had an error?

protected:
  // Please add any additional state to the ByteStream here, and not to the Writer and Reader interfaces.

  // 单个 string 在 pop 前缀时需要 erase(0,len)，O(n)
  // deque<string> 让每个 push 成为一个独立块，pop 整个块是 O(1)
  // deque::push_back 和 pop_front 都不使其他元素的引用失效，保证 front_view_ 在跨块时仍然安全
  // vector 在扩容时会搬移全部元素，string_view 立刻悬空
  std::deque<std::string> buffer_ {}; // 存储原始数据块，避免大内存连续申请，避免`std::string`反复拷贝
  std::string_view front_view_ {}; // 总是指向 buffer_.front() 中未被弹出的部分
  uint64_t capacity_ { 0 };        // 容量

  uint64_t bytes_pushed_ { 0 };   // 累计写入
  uint64_t bytes_popped_ { 0 };   // 累计读出
  uint64_t bytes_buffered_ { 0 }; // 维护当前缓冲区大小

  bool closed_ { false };
  bool error_ { false };
};

// 负责写入（`push`）与关闭（`close`）
// 模拟 TCP 发送端
// 受 `capacity_` 限制，具备“写不下就丢弃”的背压（Backpressure）能力
class Writer : public ByteStream
{
public:
  // 模拟网卡收到数据放入内核缓冲区，处理溢出模拟了丢包或流量控制
  void push( std::string data ); // Push data to stream, but only as much as available capacity allows.
  void close();                  // Signal that the stream has reached its ending. Nothing more will be written. FIN

  bool is_closed() const;              // Has the stream been closed?
  uint64_t available_capacity() const; // How many bytes can be pushed to the stream right now?
  uint64_t bytes_pushed() const;       // Total number of bytes cumulatively pushed to the stream
};

// 负责查看（`peek`）与弹出（`pop`）
// 模拟 TCP 发送端
// 只能看到已确定有序、未弹出的数据
class Reader : public ByteStream
{
public:
  std::string_view peek() const; // Peek at the next bytes in the buffer
  // 对应应用层调用 read() 系统调用
  void pop( uint64_t len ); // Remove `len` bytes from the buffer

  bool is_finished() const;        // Is the stream finished (closed and fully popped)? EOF
  uint64_t bytes_buffered() const; // Number of bytes currently buffered (pushed and not popped)
  uint64_t bytes_popped() const;   // Total number of bytes cumulatively popped from stream
};

// read: A (provided) helper function thats peeks and pops up to `len` bytes
// from a ByteStream Reader into a string;
void read( Reader& reader, uint64_t len, std::string& out );
