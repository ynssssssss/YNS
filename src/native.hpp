#include <iterator>

template<class Tag,u64 Low,u64 High> class Refined {
    static_assert(Low<High,"Empty refinement");
    u64 value;
    explicit Refined(u64 n):value(n){}
public:
    static std::optional<Refined> c_new(u64 n){
        if(n<Low||n>=High)return {};
        return Refined(n);
    }
    template<u64 N> static Refined literal(){
        static_assert(N>=Low&&N<High,"Literal outside refinement");
        return Refined(N);
    }
    u64 number() const {return value;}
};
template<class Tag,u64 Low,u64 High>
static u64 method_c_number(const Refined<Tag,Low,High>& n){return n.number();}
// A forward range lets vector::insert construct the new tail in place,
// with one capacity decision and no initialization pass over the buffer.
template<class F> struct GeneratedRange {
    using iterator_category=std::forward_iterator_tag;
    using difference_type=std::ptrdiff_t;
    using value_type=decltype(std::declval<F>()(u64{}));
    using reference=value_type;
    using pointer=void;
    u64 index;
    const F* generate;
    value_type operator*() const { return (*generate)(index); }
    GeneratedRange& operator++(){ ++index; return *this; }
    GeneratedRange operator++(int){auto old=*this; ++index; return old;}
    bool operator==(const GeneratedRange& rhs)const{return index==rhs.index;}
    bool operator!=(const GeneratedRange& rhs)const{return !(*this==rhs);}
};
template<class T,class F>
static void append_range(std::vector<T>& out,u64 begin,u64 end,F generate){
    if(end<=begin) return;
    if(end-begin>out.max_size()-out.size()) panic("invalid_size");
    using It=GeneratedRange<F>;
    out.insert(out.end(),It{begin,&generate},It{end,&generate});
}
// Adapters for the YNS-written frontend. Keep the same storage as the runtime.
template<class T> static bool includes_value(const std::set<T>& set,const T& value){return set.count(value)!=0;}
static bool includes_value(const str& s,const str& sub){return s.find(sub)!=str::npos;}
template<size_t I,class T> struct Alternative {
    T value;
    template<class A,class B> operator std::variant<A,B>() const {
        return std::variant<A,B>(std::in_place_index<I>,value);
    }
};
template<class T> static auto ok_value(T x){return Alternative<0,T>{std::move(x)};}
template<class T> static auto err_value(T x){return Alternative<1,T>{std::move(x)};}
template<class T> static bool good(const std::optional<T>& x){return x.has_value();}
template<class T,class E> static bool good(const std::variant<T,E>& x){return x.index()==0;}
template<class T> static auto propagate(const std::optional<T>&){return std::nullopt;}
template<class T,class E> static auto propagate(const std::variant<T,E>& x){return err_value(std::get<1>(x));}
template<class T> static const T& contents(const std::optional<T>& x){return *x;}
template<class T,class E> static const T& contents(const std::variant<T,E>& x){return std::get<0>(x);}
template<class T> static std::vector<T> otherwise_empty(const std::optional<std::vector<T>>& x){return x.value_or(std::vector<T>{});}
template<class T,class E> static std::vector<T> otherwise_empty(const std::variant<std::vector<T>,E>& x){return good(x)?contents(x):std::vector<T>{};}
static i64 fallback(const Outcome<i64>& x,u64 value){return good(x)?contents(x):i64(value);}
static f64 divisor(f64 a,f64 b,bool){return a/b;}
template<class T> struct bound_c_Integer : std::bool_constant<std::is_same_v<T,u64>||std::is_same_v<T,i64>> {};
template<class T> struct bound_c_Number : std::bool_constant<bound_c_Integer<T>::value||std::is_same_v<T,double>> {};
template<class T> struct bound_c_Scalar : std::bool_constant<bound_c_Number<T>::value||std::is_same_v<T,bool>||std::is_same_v<T,str>> {};
