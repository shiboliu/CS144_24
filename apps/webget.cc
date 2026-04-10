#include "socket.hh"
// #include "tcp_minnow_socket.hh"

#include <cstdlib>
#include <iostream>
#include <span> // * 20 范围视图
#include <string>

using namespace std;

// TODO:
void get_URL( const string& host, const string& path )
{
  Address addr( host, "http" );                  // srv addr
  TCPSocket sock;                                // create TCPSocket
  sock.connect( addr );                          // conn with srv addr
  sock.write( "GET " + path + " HTTP/1.1\r\n" ); // \r\n 换行
  sock.write( "Host: " + host + "\r\n" );
  sock.write( "Connection: close\r\n\r\n" );
  sock.shutdown( SHUT_WR ); // shutdown write
  string buf;
  while ( !sock.eof() ) { // read HTTP response msg
    sock.read( buf );
    std::cout << buf;
  }
  sock.close(); // close conn
}

int main( int argc, char* argv[] )
{
  try {
    if ( argc <= 0 ) {
      // * core dump
      abort(); // For sticklers: don't try to access argv[0] if argc <= 0.
    }

    auto args = span( argv, argc ); // * std::span<char*> program_name, arguments...

    // The program takes two command-line arguments: the hostname and "path" part of the URL.
    // Print the usage message unless there are these two arguments (plus the program name
    // itself, so arg count = 3 in total).
    if ( argc != 3 ) {
      cerr << "Usage: " << args.front() << " HOST PATH\n";
      cerr << "\tExample: " << args.front() << " stanford.edu /class/cs144\n";
      return EXIT_FAILURE;
    }

    // Get the command-line arguments.
    const string host { args[1] }; // * 11 列表初始化
    const string path { args[2] };

    // Call the student-written function.
    get_URL( host, path );
  } catch ( const exception& e ) {
    cerr << e.what() << "\n";
    return EXIT_FAILURE;
  }

  // * echo $? 打印退出状态码
  return EXIT_SUCCESS;
}
