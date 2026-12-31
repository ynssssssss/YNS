#include <optional>
#include <variant>
#include <map>
#include <set>
#include <algorithm>
template<class K,class V> static std::optional<V> lookup(const std::map<K,V>& m,const K& key) {
    auto it=m.find(key);
    if(it==m.end()) return {};
    return it->second;
}
template<class T> static std::optional<T> lookup(const std::vector<T>& v,u64 i) {
    if(i>=v.size()) return {};
    return v[i];
}
template<class T> static T fallback(const std::optional<T>& a,const T& b){return a.value_or(b);}
template<class T,class E> static T fallback(const std::variant<T,E>& a,const T& b){return a.index()==0?std::get<0>(a):b;}
template<class T> static void sort_vec(std::vector<T>& v){std::sort(v.begin(),v.end());}
template<class T,class F> static auto vec_map(const std::vector<T>& v,F f){
    std::vector<decltype(f(v[0]))> out;
    out.reserve(v.size());
    for(const auto& x:v) out.push_back(f(x));
    return out;
}
template<class T,class F> static auto vec_filter(const std::vector<T>& v,F f){
    std::vector<T> out;
    for(const auto& x:v) if(f(x)) out.push_back(x);
    return out;
}
template<class T,class F> static bool vec_any(const std::vector<T>& v,F f){return std::any_of(v.begin(),v.end(),f);}
template<class T,class F> static bool vec_all(const std::vector<T>& v,F f){return std::all_of(v.begin(),v.end(),f);}
static u64 byte_at(const str& text,u64 offset){
    if(offset>=text.size()) panic("index_out_of_bounds");
    return static_cast<unsigned char>(text[offset]);
}
static str slice_bytes(const str& text,u64 first,u64 end){
    if(first>end || end>text.size()) panic("invalid_slice");
    return text.substr(first,end-first);
}
static str join_text(const std::vector<str>& texts,const str& sep){
    str result;
    for(size_t i=0;i<texts.size();++i){
        if(i) result+=sep;
        result+=texts[i];
    }
    return result;
}
static std::vector<str> split_text(const str& s,const str& delim){
    if(delim.empty()) panic("empty_delimiter");
    std::vector<str> out;
    size_t start=0;
    for(;;) {
        auto pos=s.find(delim,start);
        out.push_back(s.substr(start,pos-start));
        if(pos==str::npos) return out;
        start=pos+delim.size();
    }
}
