#include <cstdio>
#include <cstdint>
#include <cstring>
#include <vector>
#include <io.h>
#include <fcntl.h>
using u64=std::uint64_t;
u64 fib(u64 n){return n<2?n:fib(n-1)+fib(n-2);}
bool prime(u64 n){
    for(u64 d=2;d*d<=n;++d)if(n%d==0)return false;
    return true;
}
int main(int argc,char** argv){
    if(argc!=2)return 1;
    u64 n=0,total=0;
    if(!std::strcmp(argv[1],"text")){
        _setmode(_fileno(stdin),_O_BINARY);
        std::vector<unsigned char> text; text.reserve(16777216);
        unsigned char block[65536];
        while(auto count=std::fread(block,1,sizeof block,stdin))text.insert(text.end(),block,block+count);
        for(auto c:text)if(c==44)++total;
    }else{
        if(std::scanf("%llu",&n)!=1)return 2;
        if(!std::strcmp(argv[1],"recursion"))total=fib(n);
        else if(!std::strcmp(argv[1],"primes")){
            for(u64 i=2;i<n;++i)if(prime(i))++total;
        }else if(!std::strcmp(argv[1],"vectors")){
            std::vector<u64> values;values.reserve(n);
            for(u64 i=0;i<n;++i)values.push_back(i%256);
            for(auto x:values)total+=x;
        }else return 3;
    }
    std::printf("%llu\n",total);
}
