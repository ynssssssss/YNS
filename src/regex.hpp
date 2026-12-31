#include <regex>
static Outcome<bool> lib_regex_match(const str& text,const str& pattern){
    try { return success(std::regex_match(text,std::regex(pattern))); }
    catch(const std::regex_error& error){return failure<bool>(error.what());}
}
