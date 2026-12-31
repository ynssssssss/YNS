#ifndef _WIN32
#error "The loopback HTTP responder currently requires Windows"
#endif
#include <winsock2.h>
#pragma comment(lib,"ws2_32.lib")
struct SocketOwner {SOCKET s; ~SocketOwner(){if(s!=INVALID_SOCKET) closesocket(s);}};
struct NetworkScope {~NetworkScope(){WSACleanup();}};
static Outcome<str> lib_http_serve_once(u64 port,const str& response) {
    if(port==0 || port>65535) return failure<str>("Invalid port");
    WSADATA data{};
    if(WSAStartup(MAKEWORD(2,2),&data)) return failure<str>("Winsock unavailable");
    NetworkScope cleanup;
    SocketOwner listener{socket(AF_INET,SOCK_STREAM,IPPROTO_TCP)};
    sockaddr_in addr{};
    addr.sin_family=AF_INET;
    addr.sin_port=htons(u_short(port));
    addr.sin_addr.s_addr=htonl(INADDR_LOOPBACK);
    if(bind(listener.s,reinterpret_cast<sockaddr*>(&addr),sizeof(addr))||listen(listener.s,1))
        return failure<str>("Cannot listen on loopback");
    fd_set set;
    FD_ZERO(&set); FD_SET(listener.s,&set);
    timeval timeout{15,0};
    if(select(0,&set,nullptr,nullptr,&timeout)!=1) return failure<str>("Accept timeout");
    SocketOwner client{accept(listener.s,nullptr,nullptr)};
    if(client.s==INVALID_SOCKET) return failure<str>("Accept failed");
    DWORD ms=5000;
    setsockopt(client.s,SOL_SOCKET,SO_RCVTIMEO,reinterpret_cast<char*>(&ms),sizeof(ms));
    setsockopt(client.s,SOL_SOCKET,SO_SNDTIMEO,reinterpret_cast<char*>(&ms),sizeof(ms));
    str input;
    char buf[1024];
    while(input.find("\r\n\r\n")==str::npos){
        int n=recv(client.s,buf,sizeof(buf),0);
        if(n<=0 || input.size()+n>16384) return failure<str>("Invalid request headers");
        input.append(buf,n);
    }
    str out="HTTP/1.1 200 OK\r\nConnection: close\r\nContent-Type: text/plain; charset=utf-8\r\nContent-Length: "+std::to_string(response.size())+"\r\n\r\n"+response;
    for(size_t i=0;i<out.size();){
        int sent=send(client.s,out.data()+i,int((out.size()-i)>8192?8192:out.size()-i),0);
        if(sent<=0) return failure<str>("Send failed");
        i+=sent;
    }
    return success(input.substr(0,input.find("\r\n")));
}
