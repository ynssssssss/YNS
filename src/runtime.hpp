#define WIN32_LEAN_AND_ME
#define NOMINMAX
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>
#include <utility>
#include <limits>
using u64 = std::uint64_t;
using i64 = std::int64_t;
using f64 = double;
using str = std::string;

[[noreturn]] static void panic(const str& message) {
    std::fprintf(stderr,"%s\n",message.c_str());
    std::exit(1);
}
static str show(const str& s) { return s; }
static str show(bool b) { return b ? "true" : "false"; }
static str show(u64 n) { return std::to_string(n); }
static str show(i64 n) { return std::to_string(n); }
static str show(double n) {
    char buf[64];
    std::snprintf(buf,sizeof(buf),"%.17g",n);
    str s(buf);
    if (s.find_first_not_of("-0123456789")==str::npos) s += ".0";
    return s;
}
static void print(const str& s) {
    std::fwrite(s.data(),1,s.size(),stdout);
    std::putchar('\n');
}
static str trim(const str& s) {
    const auto first=s.find_first_not_of(" \t\r\n");
    return first==str::npos ? "" : s.substr(first,s.find_last_not_of(" \t\r\n")-first+1);
}
static str read_all(u64 limit) {
    str result;
    char buf[4096];
    while (auto n=std::fread(buf,1,sizeof(buf),stdin)) {
        if (n>limit-result.size()) panic("input_limit");
        result.append(buf,n);
    }
    if (std::ferror(stdin)) panic("input_error");
    return result;
}
static u64 parse_u64(const str& s) {
    if (s.empty()) panic("invalid_u64");
    u64 value=0;
    for (char c:s) {
        if (c<'0'||c>'9'||value>(UINT64_MAX-(c-'0'))/10) panic("invalid_u64");
        value=value*10+c-'0';
    }
    return value;
}
template<class T> static std::vector<T> reserve_vec(u64 n) {
    std::vector<T> v;
    if(n>v.max_size()) panic("invalid_size");
    v.reserve(n);
    return v;
}
template<class T> static std::vector<T> filled_vec(u64 n,const T& value) {
    if(n>std::vector<T>().max_size()) panic("invalid_size");
    return std::vector<T>(n,value);
}
// Iteration owns its storage, including when the loop mutates the source.
template<class T> static T snapshot(T value){return value;}
template<class V> static decltype(auto) element(V&& v,u64 i) {
    if(i>=v.size()) panic("index_out_of_bounds");
    return v[i];
}
template<class T> static T divisor(T a,T b,bool rem) {
    if(!b || (std::numeric_limits<T>::is_signed && a==std::numeric_limits<T>::min() && b==T(-1))) panic("invalid_division");
    return rem ? a%b : a/b;
}
#ifndef __wasm__
#include <memory>
#include <map>
#include <mutex>
struct MemoryFiles {
    std::mutex guard;
    std::map<str,str> entries;
    std::map<std::pair<str,str>,str> http;
    u64 clock_ms=0;
};
static thread_local std::shared_ptr<MemoryFiles> active_files;
struct ProvideMemoryFiles {
    std::shared_ptr<MemoryFiles> previous = active_files;
    ProvideMemoryFiles(){active_files=std::make_shared<MemoryFiles>();}
    ~ProvideMemoryFiles(){active_files=previous;}
};
#endif
#ifdef YNS_TASKS
static thread_local bool serial_tasks=false;
struct ProvideSerial {
    bool previous=serial_tasks;
    ProvideSerial(){serial_tasks=true;}
    ~ProvideSerial(){serial_tasks=previous;}
};
#ifdef __wasm__
template<class F> static auto spawn(F fn) { return fn(); }
template<class T> static T finish(T& x) { return x; }
#else
#include <future>
template<class F> static auto spawn(F fn) {
    if(serial_tasks){
        std::packaged_task<decltype(fn())()> work(std::move(fn));
        auto result=work.get_future();
        work();
        return result;
    }
    return std::async(std::launch::async,[fn=std::move(fn),files=active_files]() mutable {
        active_files=std::move(files);
        return fn();
    });
}
template<class T> static T finish(std::future<T>& x) { return x.get(); }
#endif
#endif
#include "collections.hpp"
