#pragma once
#include "vendor/json.hpp"
using Json=nlohmann::json;
static bool lib_json_valid(const str& input){return Json::accept(input);}
static str lib_json_quote(const str& input){return Json(input).dump(-1,' ',false,Json::error_handler_t::replace);}
static Outcome<str> lib_json_get(const str& input,const str& path){
    try {
        auto doc=Json::parse(input);
        const auto& value=doc.at(Json::json_pointer(path));
        return success(value.is_string()?value.get<str>():value.dump());
    } catch(const Json::exception& e){return failure<str>(e.what());}
}
static Outcome<std::vector<str>> lib_json_keys(const str& input){
    try {
        auto doc=Json::parse(input);
        if(!doc.is_object()) return failure<std::vector<str>>("Expected an object");
        std::vector<str> keys;
        for(const auto& item:doc.items()) keys.push_back(item.key());
        return success(std::move(keys));
    } catch(const Json::exception& e){return failure<std::vector<str>>(e.what());}
}
