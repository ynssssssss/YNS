template<class T> using Outcome=std::variant<T,str>;
template<class T> static Outcome<T> success(T value){return Outcome<T>{std::in_place_index<0>,std::move(value)};}
template<class T> static Outcome<T> failure(str reason){return Outcome<T>{std::in_place_index<1>,std::move(reason)};}
