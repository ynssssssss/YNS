#include <chrono>
#include <thread>
#include <fstream>
#include <filesystem>
#include <ctime>
#include <charconv>
#ifdef _WIN32
#include <io.h>
#include <fcntl.h>
#endif
// Preserve NUL, CRLF and the Windows text-mode EOF byte.
static str lib_read_bytes(u64 limit){
#ifdef _WIN32
    int previous = _setmode(_fileno(stdin),_O_BINARY);
    if(previous==-1) panic("input_mode");
#endif
    str data;
    data.reserve(limit<16777216?size_t(limit):16777216);
    char block[65536];
    while(auto n=std::fread(block,1,sizeof(block),stdin)){
        if(n>limit-data.size()) panic("input_limit");
        data.append(block,n);
    }
    if(std::ferror(stdin)) panic("input_error");
#ifdef _WIN32
    if(_setmode(_fileno(stdin),previous)==-1) panic("input_mode");
#endif
    return data;
}
static std::vector<str> app_args;
static const std::vector<str>& lib_args(){return app_args;}
static std::optional<str> lib_env(const str& key) {
    auto v=std::getenv(key.c_str());
    if(v) return str(v);
    return {};
}
static u64 lib_now_ms(){
    if(active_files){
        std::lock_guard<std::mutex> lock(active_files->guard);
        return active_files->clock_ms;
    }
    using namespace std::chrono;
    return duration_cast<milliseconds>(system_clock::now().time_since_epoch()).count();
}
static void lib_sleep_ms(u64 ms){
    if(active_files){
        std::lock_guard<std::mutex> lock(active_files->guard);
        active_files->clock_ms+=ms;
    } else std::this_thread::sleep_for(std::chrono::milliseconds(ms));
}
static void lib_log(const str& msg){std::fprintf(stderr,"%s\n",msg.c_str());}
static str lib_date_utc(){
    std::time_t now=active_files?std::time_t(lib_now_ms()/1000):std::time(nullptr);
    std::tm utc{};
#ifdef _WIN32
    gmtime_s(&utc,&now);
#else
    gmtime_r(&now,&utc);
#endif
    char buf[32]={};
    std::strftime(buf,sizeof(buf),"%Y-%m-%dT%H:%M:%SZ",&utc);
    return buf;
}
static bool lib_exists(const str& path){
    if(active_files){
        std::lock_guard<std::mutex> lock(active_files->guard);
        return active_files->entries.count(path)!=0;
    }
    std::error_code ec;
    return std::filesystem::exists(std::filesystem::u8path(path),ec);
}
static Outcome<str> lib_read_file(const str& path){
    if(active_files){
        std::lock_guard<std::mutex> lock(active_files->guard);
        const auto& data=active_files->entries;
        auto it=data.find(path);
        if(it==data.end()) return failure<str>("Cannot open "+path);
        return success(it->second);
    }
    std::ifstream f(std::filesystem::u8path(path),std::ios::binary);
    if(!f) return failure<str>("Cannot open "+path);
    str value((std::istreambuf_iterator<char>(f)),{});
    if(f.bad()) return failure<str>("Read failed "+path);
    return success(value);
}
static Outcome<u64> lib_write_file(const str& path,const str& content){
    if(active_files){
        std::lock_guard<std::mutex> lock(active_files->guard);
        active_files->entries[path]=content;
        return success(u64(content.size()));
    }
    std::ofstream f(std::filesystem::u8path(path),std::ios::binary);
    f.write(content.data(),content.size());
    f.close();
    if(!f) return failure<u64>("Write failed "+path);
    return success(u64(content.size()));
}
static Outcome<i64> lib_parse_int(const str& input) {
    i64 value;
    auto end=input.data()+input.size();
    auto r=std::from_chars(input.data(),end,value);
    if(r.ec!=std::errc{} || r.ptr!=end) return failure<i64>("Invalid signed integer");
    return success(value);
}
