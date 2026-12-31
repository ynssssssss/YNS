#define YNS_TASKS
#include "runtime.hpp"
#include "channel.hpp"
#include "outcome.hpp"
#include "native.hpp"
#include "host.hpp"
struct c_Fragment{str c_text; u64 c_next;};
static c_Fragment c_part(const str& c_text,const u64& c_next);
static bool c_letter(const u64& c_c);
static bool c_digit(const u64& c_c);
static std::vector<str> c_scan(const str& c_source);
static str c_ident(const str& c_word);
static c_Fragment c_datatype(const std::vector<str>& c_w,const u64& c_start);
static bool c_binary(const str& c_op);
static c_Fragment c_arguments(const std::vector<str>& c_w,const u64& c_start);
static str c_literal(const str& c_token);
static str c_number(const str& c_token);
static str c_module_for(const str& c_name);
static c_Fragment c_pattern(const std::vector<str>& c_w,const u64& c_start);
static c_Fragment c_primary(const std::vector<str>& c_w,const u64& c_start);
static c_Fragment c_operand(const std::vector<str>& c_w,const u64& c_start);
static c_Fragment c_expression(const std::vector<str>& c_w,const u64& c_start);
static c_Fragment c_block(const std::vector<str>& c_w,const u64& c_start,const bool& c_tail);
static c_Fragment c_enumeration(const std::vector<str>& c_w,const u64& c_start,const str& c_name);
static str c_translate(const std::vector<str>& c_w,const bool& c_testing);
static str c_parent_path(const str& c_path);
static std::vector<str> c_imports(const str& c_path,const u64& c_depth);
static void c_main();
static c_Fragment c_part(const str& c_text,const u64& c_next){
return c_Fragment{c_text,c_next};
}
static bool c_letter(const u64& c_c){
return (c_c >= u64(65ULL) && c_c <= u64(90ULL)) || (c_c >= u64(97ULL) && c_c <= u64(122ULL)) || c_c == u64(95ULL);
}
static bool c_digit(const u64& c_c){
return c_c >= u64(48ULL) && c_c <= u64(57ULL);
}
static std::vector<str> c_scan(const str& c_source){
std::vector<str> c_words{};
auto c_i = u64(0ULL);
auto c_n = u64(c_source.size());
while(c_i < c_n){
auto c_start = c_i;
auto c_c = byte_at(c_source,c_i);
c_i = c_i + u64(1ULL);
if(c_c <= u64(32ULL)){
continue;
}
if(c_c == u64(47ULL) && c_i < c_n && byte_at(c_source,c_i) == u64(47ULL)){
while(c_i < c_n && byte_at(c_source,c_i) != u64(10ULL)){
c_i = c_i + u64(1ULL);
}
continue;
}
if(c_c == u64(114ULL) && c_i + u64(1ULL) < c_n && byte_at(c_source,c_i) == u64(35ULL) && byte_at(c_source,c_i + u64(1ULL)) == u64(34ULL)){
c_i = c_i + u64(2ULL);
while(c_i + u64(1ULL) < c_n && (!(byte_at(c_source,c_i) == u64(34ULL) && byte_at(c_source,c_i + u64(1ULL)) == u64(35ULL)))){
c_i = c_i + u64(1ULL);
}
if(!(c_i + u64(1ULL) < c_n)) panic("assertion failed");
c_words.push_back(slice_bytes(c_source,c_start,c_i + u64(2ULL)));
c_i = c_i + u64(2ULL);
continue;
}
if(c_c == u64(34ULL)){
while(c_i < c_n && byte_at(c_source,c_i) != u64(34ULL)){
if(!(byte_at(c_source,c_i) >= u64(32ULL))) panic("assertion failed");
if(byte_at(c_source,c_i) == u64(92ULL)){
c_i = c_i + u64(1ULL);
}
c_i = c_i + u64(1ULL);
}
if(!(c_i < c_n)) panic("assertion failed");
c_i = c_i + u64(1ULL);
}
if(c_letter(c_c)){
while(c_i < c_n && (c_letter(byte_at(c_source,c_i)) || c_digit(byte_at(c_source,c_i)))){
c_i = c_i + u64(1ULL);
}
}
if(c_digit(c_c)){
while(c_i < c_n && c_digit(byte_at(c_source,c_i))){
c_i = c_i + u64(1ULL);
}
if(c_i + u64(1ULL) < c_n && byte_at(c_source,c_i) == u64(46ULL) && c_digit(byte_at(c_source,c_i + u64(1ULL)))){
c_i = c_i + u64(1ULL);
while(c_i < c_n && c_digit(byte_at(c_source,c_i))){
c_i = c_i + u64(1ULL);
}
}
if(c_i + u64(3ULL) <= c_n){
auto c_suffix = slice_bytes(c_source,c_i,c_i + u64(3ULL));
if(c_suffix == (str("i64")) || c_suffix == (str("u64")) || c_suffix == (str("f64"))){
c_i = c_i + u64(3ULL);
}
}
}
if(c_i < c_n && c_i == c_start + u64(1ULL)){
auto c_pair = slice_bytes(c_source,c_start,c_i + u64(1ULL));
if(c_pair == (str("..")) || c_pair == (str("=>")) || c_pair == (str("==")) || c_pair == (str("!=")) || c_pair == (str("->")) || c_pair == (str("<=")) || c_pair == (str(">=")) || c_pair == (str("||")) || c_pair == (str("&&"))){
c_i = c_i + u64(1ULL);
}
}
c_words.push_back(slice_bytes(c_source,c_start,c_i));
}
c_words.push_back((str("")));
return c_words;
}
static str c_ident(const str& c_word){
if(!(u64(c_word.size()) > u64(0ULL) && c_letter(byte_at(c_word,u64(0ULL))))) panic("assertion failed");
return (str("c_")) + c_word;
}
static c_Fragment c_datatype(const std::vector<str>& c_w,const u64& c_start){
if(element(c_w,c_start) == (str("["))){
auto c_inside = c_datatype(c_w,c_start + u64(1ULL));
if(!(element(c_w,c_inside.c_next) == (str("]")))) panic("assertion failed");
return c_part((str("std::vector<")) + c_inside.c_text + (str(">")),c_inside.c_next + u64(1ULL));
}
auto c_tag = element(c_w,c_start);
if(element(c_w,c_start + u64(1ULL)) == (str("<"))){
auto c_pos = c_start + u64(2ULL);
std::vector<str> c_types{};
while(element(c_w,c_pos) != (str(">"))){
auto c_arg = c_datatype(c_w,c_pos);
c_types.push_back(c_arg.c_text);
c_pos = c_arg.c_next;
if(element(c_w,c_pos) != (str(","))){
break;
}
c_pos = c_pos + u64(1ULL);
}
if(!(element(c_w,c_pos) == (str(">")))) panic("assertion failed");
auto c_base = c_ident(c_tag);
if(c_tag == (str("Vec"))){
c_base = (str("std::vector"));
}
if(c_tag == (str("Map"))){
c_base = (str("std::map"));
}
if(c_tag == (str("Set"))){
c_base = (str("std::set"));
}
if(c_tag == (str("Channel"))){
c_base = (str("Channel"));
}
if(c_tag == (str("Option"))){
c_base = (str("std::optional"));
}
if(c_tag == (str("Result"))){
c_base = (str("std::variant"));
if(u64(c_types.size()) == u64(1ULL)){
c_types.push_back((str("str")));
}
}
return c_part(c_base + (str("<")) + join_text(c_types,(str(","))) + (str(">")),c_pos + u64(1ULL));
}
if(c_tag == (str("f64")) || c_tag == (str("i64")) || c_tag == (str("str")) || c_tag == (str("bool")) || c_tag == (str("u64"))){
return c_part(c_tag,c_start + u64(1ULL));
}
return c_part(c_ident(c_tag),c_start + u64(1ULL));
}
static bool c_binary(const str& c_op){
return c_op == (str("+")) || c_op == (str("-")) || c_op == (str("*")) || c_op == (str("/")) || c_op == (str("%")) || c_op == (str("==")) || c_op == (str("!=")) || c_op == (str("||")) || c_op == (str("&&")) || c_op == (str("<")) || c_op == (str(">")) || c_op == (str(">=")) || c_op == (str("<="));
}
static c_Fragment c_arguments(const std::vector<str>& c_w,const u64& c_start){
auto c_i = c_start;
std::vector<str> c_parts{};
while(element(c_w,c_i) != (str(")"))){
auto c_arg = c_expression(c_w,c_i);
c_parts.push_back(c_arg.c_text);
c_i = c_arg.c_next;
if(element(c_w,c_i) == (str(")"))){
break;
}
if(!(element(c_w,c_i) == (str(",")))) panic("assertion failed");
c_i = c_i + u64(1ULL);
}
return c_part(join_text(c_parts,(str(","))),c_i + u64(1ULL));
}
static str c_literal(const str& c_token){
auto c_n = u64(c_token.size());
if(byte_at(c_token,u64(0ULL)) == u64(114ULL)){
auto c_raw = slice_bytes(c_token,u64(3ULL),c_n - u64(2ULL));
auto c_result = (str("str(\""));
auto c_j = u64(0ULL);
while(c_j < u64(c_raw.size())){
auto c_b = byte_at(c_raw,c_j);
if(c_b == u64(34ULL) || c_b == u64(92ULL)){
c_result = c_result + (str("\\"));
}
if(c_b == u64(10ULL)){
c_result = c_result + (str("\\n"));
}
else {
if(c_b == u64(13ULL)){
c_result = c_result + (str("\\r"));
}
else {
c_result = c_result + slice_bytes(c_raw,c_j,c_j + u64(1ULL));
}
}
c_j = c_j + u64(1ULL);
}
return c_result + (str("\")"));
}
auto c_code = (str("str(\""));
auto c_i = u64(1ULL);
while(c_i < c_n - u64(1ULL)){
if(byte_at(c_token,c_i) == u64(36ULL) && c_letter(byte_at(c_token,c_i + u64(1ULL)))){
auto c_start = c_i + u64(1ULL);
c_i = c_start;
while(c_i < c_n && (c_letter(byte_at(c_token,c_i)) || c_digit(byte_at(c_token,c_i)))){
c_i = c_i + u64(1ULL);
}
c_code = c_code + (str("\")+show(")) + c_ident(slice_bytes(c_token,c_start,c_i)) + (str(")+str(\""));
}
else {
c_code = c_code + slice_bytes(c_token,c_i,c_i + u64(1ULL));
c_i = c_i + u64(1ULL);
}
}
return (str("(")) + c_code + (str("\"))"));
}
static str c_number(const str& c_token){
auto c_n = u64(c_token.size());
if(c_n > u64(3ULL)){
auto c_suffix = slice_bytes(c_token,c_n - u64(3ULL),c_n);
if(c_suffix == (str("u64")) || c_suffix == (str("i64")) || c_suffix == (str("f64"))){
return c_suffix + (str("(")) + slice_bytes(c_token,u64(0ULL),c_n - u64(3ULL)) + (str(")"));
}
}
auto c_i = u64(0ULL);
while(c_i < c_n){
if(byte_at(c_token,c_i) == u64(46ULL)){
return (str("f64(")) + c_token + (str(")"));
}
c_i = c_i + u64(1ULL);
}
return (str("u64(")) + c_token + (str("ULL)"));
}
static str c_module_for(const str& c_name){
if(c_name == (str("http_serve_once"))){
return (str("server"));
}
if(c_name == (str("http_get")) || c_name == (str("http_post"))){
return (str("http"));
}
if(c_name == (str("args")) || c_name == (str("env")) || c_name == (str("now_ms")) || c_name == (str("sleep_ms")) || c_name == (str("log")) || c_name == (str("read_file")) || c_name == (str("write_file")) || c_name == (str("exists")) || c_name == (str("date_utc")) || c_name == (str("parse_int"))){
return (str("host"));
}
if(c_name == (str("http_serve"))){
return (str("service"));
}
if(c_name == (str("regex_match"))){
return (str("regex"));
}
if(c_name == (str("json_valid")) || c_name == (str("json_quote")) || c_name == (str("json_get")) || c_name == (str("json_keys"))){
return (str("json"));
}
if(c_name == (str("sqlite_query"))){
return (str("sqlite"));
}
return (str(""));
}
static c_Fragment c_pattern(const std::vector<str>& c_w,const u64& c_start){
auto c_subject = c_expression(c_w,c_start);
if(!(element(c_w,c_subject.c_next) == (str("{")))) panic("assertion failed");
auto c_i = c_subject.c_next + u64(1ULL);
std::vector<str> c_arms{};
std::vector<str> c_names{};
auto c_count = (str("v.alternatives"));
while(element(c_w,c_i) != (str("}"))){
auto c_tag = element(c_w,c_i);
auto c_j = u64(0ULL);
while(c_j < u64(c_names.size())){
if(!(element(c_names,c_j) != c_tag)) panic("assertion failed");
c_j = c_j + u64(1ULL);
}
c_names.push_back(c_tag);
c_i = c_i + u64(1ULL);
auto c_condition = (str("v.is_")) + c_ident(c_tag) + (str("()"));
auto c_payload = (str("v.get_")) + c_ident(c_tag) + (str("()"));
if(c_tag == (str("Some")) || c_tag == (str("Ok"))){
c_count = (str("2"));
c_condition = (str("good(v)"));
c_payload = (str("contents(v)"));
}
if(c_tag == (str("None")) || c_tag == (str("Err"))){
c_count = (str("2"));
c_condition = (str("!good(v)"));
c_payload = (str("std::get<1>(v)"));
}
auto c_prefix = (str(""));
if(element(c_w,c_i) == (str("("))){
if(!(element(c_w,c_i + u64(2ULL)) == (str(")")))) panic("assertion failed");
c_prefix = (str("const auto& ")) + c_ident(element(c_w,c_i + u64(1ULL))) + (str("=")) + c_payload + (str(";"));
c_i = c_i + u64(3ULL);
}
if(!(element(c_w,c_i) == (str("=>")))) panic("assertion failed");
auto c_value = c_expression(c_w,c_i + u64(1ULL));
c_arms.push_back((str("if(")) + c_condition + (str("){")) + c_prefix + (str("return ")) + c_value.c_text + (str(";}")));
c_i = c_value.c_next;
if(element(c_w,c_i) == (str(","))){
c_i = c_i + u64(1ULL);
}
}
return c_part((str("([&](){const auto& v=")) + c_subject.c_text + (str(";static_assert(")) + c_count + (str("==")) + show(u64(c_arms.size())) + (str(",\"non_exhaustive\");")) + join_text(c_arms,(str(""))) + (str("panic(\"unmatched\");}())")),c_i + u64(1ULL));
}
static c_Fragment c_primary(const std::vector<str>& c_w,const u64& c_start){
auto c_token = element(c_w,c_start);
auto c_i = c_start + u64(1ULL);
if(!(u64(c_token.size()) > u64(0ULL))) panic("assertion failed");
if(c_token == (str("match"))){
return c_pattern(c_w,c_i);
}
if(c_token == (str("None"))){
return c_part((str("std::nullopt")),c_i);
}
if(c_token == (str("if"))){
auto c_cond = c_expression(c_w,c_i);
auto c_yes = c_block(c_w,c_cond.c_next,true);
if(!(element(c_w,c_yes.c_next) == (str("else")))) panic("assertion failed");
auto c_no = c_block(c_w,c_yes.c_next + u64(1ULL),true);
return c_part((str("([&](){if(")) + c_cond.c_text + (str(")")) + c_yes.c_text + (str("else")) + c_no.c_text + (str("}())")),c_no.c_next);
}
if(c_token == (str("fork"))){
auto c_body = c_block(c_w,c_i,true);
return c_part((str("spawn([=]()")) + c_body.c_text + (str(")")),c_body.c_next);
}
if(c_token == (str("|"))){
if(!(element(c_w,c_i + u64(1ULL)) == (str("|")))) panic("assertion failed");
auto c_body = c_expression(c_w,c_i + u64(2ULL));
return c_part((str("[&](const auto& ")) + c_ident(element(c_w,c_i)) + (str("){return ")) + c_body.c_text + (str(";}")),c_body.c_next);
}
if(c_token == (str("["))){
std::vector<str> c_items{};
while(element(c_w,c_i) != (str("]"))){
auto c_item = c_expression(c_w,c_i);
c_items.push_back(c_item.c_text);
c_i = c_item.c_next;
if(element(c_w,c_i) == (str("]"))){
break;
}
if(!(element(c_w,c_i) == (str(",")))) panic("assertion failed");
c_i = c_i + u64(1ULL);
}
if(u64(c_items.size()) == u64(0ULL)){
return c_part((str("{}")),c_i + u64(1ULL));
}
return c_part((str("std::vector{")) + join_text(c_items,(str(","))) + (str("}")),c_i + u64(1ULL));
}
if(c_token == (str("move")) || c_token == (str("-"))){
auto c_arg = c_operand(c_w,c_i);
if(c_token == (str("move"))){
return c_part((str("std::move(")) + c_arg.c_text + (str(")")),c_arg.c_next);
}
if(c_digit(byte_at(element(c_w,c_i),u64(0ULL))) && slice_bytes(c_arg.c_text,u64(0ULL),u64(3ULL)) == (str("u64"))){
return c_part((str("(-i64(")) + c_arg.c_text + (str("))")),c_arg.c_next);
}
return c_part((str("(-")) + c_arg.c_text + (str(")")),c_arg.c_next);
}
if(c_token == (str("!"))){
auto c_arg = c_operand(c_w,c_i);
return c_part((str("(!")) + c_arg.c_text + (str(")")),c_arg.c_next);
}
if(c_token == (str("("))){
auto c_inner = c_expression(c_w,c_i);
if(!(element(c_w,c_inner.c_next) == (str(")")))) panic("assertion failed");
return c_part((str("(")) + c_inner.c_text + (str(")")),c_inner.c_next + u64(1ULL));
}
if(c_token == (str("true")) || c_token == (str("false"))){
return c_part(c_token,c_i);
}
if(byte_at(c_token,u64(0ULL)) == u64(34ULL) || (u64(c_token.size()) >= u64(3ULL) && byte_at(c_token,u64(1ULL)) == u64(35ULL))){
return c_part(c_literal(c_token),c_i);
}
if(c_digit(byte_at(c_token,u64(0ULL)))){
return c_part(c_number(c_token),c_i);
}
if((c_token == (str("Vec")) || c_token == (str("Map")) || c_token == (str("Set")) || c_token == (str("Channel"))) && element(c_w,c_i) == (str("."))){
auto c_method = element(c_w,c_i + u64(1ULL));
if(!(element(c_w,c_i + u64(2ULL)) == (str("<")))) panic("assertion failed");
auto c_value = c_datatype(c_w,c_i + u64(3ULL));
auto c_pos = c_value.c_next;
auto c_base = (str("Channel"));
if(c_token == (str("Vec"))){
if(c_method == (str("filled"))){
c_base = (str("filled_vec"));
}
else {
c_base = (str("reserve_vec"));
}
}
if(c_token == (str("Map"))){
c_base = (str("std::map"));
}
if(c_token == (str("Set"))){
c_base = (str("std::set"));
}
auto c_types = c_value.c_text;
if(element(c_w,c_pos) == (str(","))){
auto c_second = c_datatype(c_w,c_pos + u64(1ULL));
c_types = c_types + (str(",")) + c_second.c_text;
c_pos = c_second.c_next;
}
if(!(element(c_w,c_pos) == (str(">")) && element(c_w,c_pos + u64(1ULL)) == (str("(")))) panic("assertion failed");
auto c_params = c_arguments(c_w,c_pos + u64(2ULL));
return c_part(c_base + (str("<")) + c_types + (str(">(")) + c_params.c_text + (str(")")),c_params.c_next);
}
auto c_name = c_ident(c_token);
if(element(c_w,c_i) == (str("("))){
auto c_args = c_arguments(c_w,c_i + u64(1ULL));
if(c_module_for(c_token) != (str(""))){
c_name = (str("lib_")) + c_token;
}
if(c_token == (str("Ok"))){
c_name = (str("ok_value"));
}
if(c_token == (str("Err"))){
c_name = (str("err_value"));
}
if(c_token == (str("Some"))){
c_name = (str("std::make_optional"));
}
if(c_token == (str("str"))){
c_name = (str("show"));
}
if(c_token == (str("print"))){
return c_part((str("print(show(")) + c_args.c_text + (str("))")),c_args.c_next);
}
if(c_token == (str("join"))){
c_name = (str("finish"));
}
if(c_token == (str("f64"))){
c_name = (str("f64"));
}
if(c_token == (str("len"))){
return c_part((str("u64((")) + c_args.c_text + (str(").size())")),c_args.c_next);
}
if(c_token == (str("read_all"))){
c_name = (str("read_all"));
}
if(c_token == (str("parse_u64"))){
c_name = (str("parse_u64"));
}
return c_part(c_name + (str("(")) + c_args.c_text + (str(")")),c_args.c_next);
}
if(byte_at(c_token,u64(0ULL)) >= u64(65ULL) && byte_at(c_token,u64(0ULL)) <= u64(90ULL) && element(c_w,c_i) == (str("."))){
auto c_constructor = c_name + (str("::")) + c_ident(element(c_w,c_i + u64(1ULL)));
if(element(c_w,c_i + u64(2ULL)) == (str("("))){
auto c_variant = c_arguments(c_w,c_i + u64(3ULL));
return c_part(c_constructor + (str("(")) + c_variant.c_text + (str(")")),c_variant.c_next);
}
return c_part(c_constructor + (str("()")),c_i + u64(2ULL));
}
if(byte_at(c_token,u64(0ULL)) >= u64(65ULL) && byte_at(c_token,u64(0ULL)) <= u64(90ULL) && element(c_w,c_i) == (str("{"))){
std::vector<str> c_values{};
c_i = c_i + u64(1ULL);
while(element(c_w,c_i) != (str("}"))){
if(element(c_w,c_i + u64(1ULL)) == (str(":"))){
auto c_field = c_expression(c_w,c_i + u64(2ULL));
c_values.push_back(c_field.c_text);
c_i = c_field.c_next;
}
else {
c_values.push_back(c_ident(element(c_w,c_i)));
c_i = c_i + u64(1ULL);
}
if(element(c_w,c_i) == (str("}"))){
break;
}
if(!(element(c_w,c_i) == (str(",")))) panic("assertion failed");
c_i = c_i + u64(1ULL);
}
return c_part(c_name + (str("{")) + join_text(c_values,(str(","))) + (str("}")),c_i + u64(1ULL));
}
return c_part(c_name,c_i);
}
static c_Fragment c_operand(const std::vector<str>& c_w,const u64& c_start){
auto c_item = c_primary(c_w,c_start);
auto c_code = c_item.c_text;
auto c_i = c_item.c_next;
while(element(c_w,c_i) == (str("[")) || element(c_w,c_i) == (str("."))){
if(element(c_w,c_i) == (str("["))){
auto c_index = c_expression(c_w,c_i + u64(1ULL));
if(!(element(c_w,c_index.c_next) == (str("]")))) panic("assertion failed");
c_code = (str("element(")) + c_code + (str(",")) + c_index.c_text + (str(")"));
c_i = c_index.c_next + u64(1ULL);
continue;
}
auto c_member = element(c_w,c_i + u64(1ULL));
c_i = c_i + u64(2ULL);
if(element(c_w,c_i) != (str("("))){
c_code = c_code + (str(".")) + c_ident(c_member);
continue;
}
auto c_args = c_arguments(c_w,c_i + u64(1ULL));
c_i = c_args.c_next;
if(c_member == (str("len"))){
c_code = (str("u64(")) + c_code + (str(".size())"));
continue;
}
if(c_member == (str("push"))){
c_code = c_code + (str(".push_back(")) + c_args.c_text + (str(")"));
continue;
}
if(c_member == (str("unwrap_or")) && c_args.c_text == (str("{}"))){
c_code = (str("otherwise_empty(")) + c_code + (str(")"));
continue;
}
if(c_member == (str("trim"))){
c_code = (str("trim(")) + c_code + (str(")"));
continue;
}
if(c_member == (str("is_ok"))){
c_code = (str("(")) + c_code + (str(".index()==0)"));
continue;
}
if(c_member == (str("is_some"))){
c_code = c_code + (str(".has_value()"));
continue;
}
if(c_member == (str("send")) || c_member == (str("receive")) || c_member == (str("close")) || c_member == (str("insert"))){
c_code = c_code + (str(".")) + c_member + (str("(")) + c_args.c_text + (str(")"));
continue;
}
if(c_member == (str("set"))){
c_code = c_code + (str(".insert_or_assign(")) + c_args.c_text + (str(")"));
continue;
}
if(c_member == (str("contains"))){
c_code = (str("includes_value(")) + c_code + (str(",")) + c_args.c_text + (str(")"));
continue;
}
auto c_helper = (str(""));
if(c_member == (str("get"))){
c_helper = (str("lookup"));
}
if(c_member == (str("unwrap_or"))){
c_helper = (str("fallback"));
}
if(c_member == (str("map")) || c_member == (str("filter")) || c_member == (str("all")) || c_member == (str("any"))){
c_helper = (str("vec_")) + c_member;
}
if(c_member == (str("slice"))){
c_helper = (str("slice_bytes"));
}
if(c_member == (str("byte"))){
c_helper = (str("byte_at"));
}
if(c_member == (str("join"))){
c_helper = (str("join_text"));
}
if(c_helper == (str(""))){
auto c_extra = (str(""));
if(c_args.c_text != (str(""))){
c_extra = (str(",")) + c_args.c_text;
}
c_code = (str("method_")) + c_ident(c_member) + (str("(")) + c_code + c_extra + (str(")"));
continue;
}
c_code = c_helper + (str("(")) + c_code + (str(",")) + c_args.c_text + (str(")"));
}
return c_part(c_code,c_i);
}
static c_Fragment c_expression(const std::vector<str>& c_w,const u64& c_start){
auto c_first = c_operand(c_w,c_start);
auto c_code = c_first.c_text;
auto c_i = c_first.c_next;
while(c_binary(element(c_w,c_i))){
auto c_rhs = c_operand(c_w,c_i + u64(1ULL));
c_code = c_code + (str(" ")) + element(c_w,c_i) + (str(" ")) + c_rhs.c_text;
c_i = c_rhs.c_next;
}
return c_part(c_code,c_i);
}
static c_Fragment c_block(const std::vector<str>& c_w,const u64& c_start,const bool& c_tail){
if(!(element(c_w,c_start) == (str("{")))) panic("assertion failed");
auto c_i = c_start + u64(1ULL);
std::vector<str> c_lines{};
while(element(c_w,c_i) != (str("}"))){
auto c_keyword = element(c_w,c_i);
if(c_keyword == (str(";"))){
c_i = c_i + u64(1ULL);
continue;
}
if(c_keyword == (str("scope"))){
auto c_scoped = c_block(c_w,c_i + u64(1ULL),c_tail);
c_lines.push_back(c_scoped.c_text);
c_i = c_scoped.c_next;
continue;
}
if(c_keyword == (str("for"))){
auto c_variable = c_ident(element(c_w,c_i + u64(1ULL)));
if(!(element(c_w,c_i + u64(2ULL)) == (str("in")))) panic("assertion failed");
auto c_first = c_expression(c_w,c_i + u64(3ULL));
c_i = c_first.c_next;
auto c_header = (str("const auto& ")) + c_variable + (str(":")) + c_first.c_text;
if(element(c_w,c_i) == (str(".."))){
auto c_end = c_expression(c_w,c_i + u64(1ULL));
c_header = (str("u64 ")) + c_variable + (str("=")) + c_first.c_text + (str(",limit=")) + c_end.c_text + (str(";")) + c_variable + (str("<limit;++")) + c_variable;
c_i = c_end.c_next;
}
auto c_body = c_block(c_w,c_i,false);
c_lines.push_back((str("for(")) + c_header + (str(")")) + c_body.c_text);
c_i = c_body.c_next;
continue;
}
if(c_keyword == (str("if")) || c_keyword == (str("while"))){
auto c_cond = c_expression(c_w,c_i + u64(1ULL));
auto c_body = c_block(c_w,c_cond.c_next,false);
if(c_tail && element(c_w,c_body.c_next) == (str("else"))){
auto c_alternate = c_block(c_w,c_body.c_next + u64(1ULL),false);
if(element(c_w,c_alternate.c_next) == (str("}"))){
auto c_yes = c_block(c_w,c_cond.c_next,true);
auto c_no = c_block(c_w,c_body.c_next + u64(1ULL),true);
c_lines.push_back((str("if(")) + c_cond.c_text + (str(")")) + c_yes.c_text + (str("else")) + c_no.c_text);
c_i = c_no.c_next;
continue;
}
}
c_lines.push_back(c_keyword + (str("(")) + c_cond.c_text + (str(")")) + c_body.c_text);
c_i = c_body.c_next;
if(element(c_w,c_i) == (str("else"))){
auto c_other = c_block(c_w,c_i + u64(1ULL),false);
c_lines.push_back((str("else ")) + c_other.c_text);
c_i = c_other.c_next;
}
continue;
}
if(c_keyword == (str("break")) || c_keyword == (str("continue"))){
c_lines.push_back(c_keyword + (str(";")));
c_i = c_i + u64(1ULL);
continue;
}
if(c_keyword == (str("let"))){
auto c_variable = c_ident(element(c_w,c_i + u64(1ULL)));
auto c_kind = (str("auto"));
c_i = c_i + u64(2ULL);
if(element(c_w,c_i) == (str(":"))){
auto c_explicit = c_datatype(c_w,c_i + u64(1ULL));
c_kind = c_explicit.c_text;
c_i = c_explicit.c_next;
}
if(!(element(c_w,c_i) == (str("=")))) panic("assertion failed");
c_i = c_i + u64(1ULL);
if(element(c_w,c_i) == (str("[")) && element(c_w,c_i + u64(1ULL)) == (str("]"))){
c_lines.push_back(c_kind + (str(" ")) + c_variable + (str("{};")));
c_i = c_i + u64(2ULL);
continue;
}
auto c_value = c_expression(c_w,c_i);
c_i = c_value.c_next;
if(element(c_w,c_i) == (str("?"))){
auto c_tmp = (str("checked_")) + c_variable;
c_lines.push_back((str("auto ")) + c_tmp + (str(" = ")) + c_value.c_text + (str("; if(!good(")) + c_tmp + (str(")) return propagate(")) + c_tmp + (str(");")));
c_lines.push_back(c_kind + (str(" ")) + c_variable + (str(" = contents(")) + c_tmp + (str(");")));
c_i = c_i + u64(1ULL);
}
else {
c_lines.push_back(c_kind + (str(" ")) + c_variable + (str(" = ")) + c_value.c_text + (str(";")));
}
continue;
}
if(c_keyword == (str("return")) || c_keyword == (str("assert"))){
auto c_value = c_expression(c_w,c_i + u64(1ULL));
if(c_keyword == (str("return"))){
c_lines.push_back((str("return ")) + c_value.c_text + (str(";")));
}
if(c_keyword == (str("assert"))){
c_lines.push_back((str("if(!(")) + c_value.c_text + (str(")) panic(\"assertion failed\");")));
}
c_i = c_value.c_next;
continue;
}
auto c_lhs = c_expression(c_w,c_i);
c_i = c_lhs.c_next;
if(element(c_w,c_i) == (str("="))){
auto c_rhs = c_expression(c_w,c_i + u64(1ULL));
c_lines.push_back(c_lhs.c_text + (str(" = ")) + c_rhs.c_text + (str(";")));
c_i = c_rhs.c_next;
}
else {
if(c_tail && element(c_w,c_i) == (str("}"))){
c_lines.push_back((str("return ")) + c_lhs.c_text + (str(";")));
}
else {
c_lines.push_back(c_lhs.c_text + (str(";")));
}
}
}
return c_part((str("{\n")) + join_text(c_lines,(str("\n"))) + (str("\n}")),c_i + u64(1ULL));
}
static c_Fragment c_enumeration(const std::vector<str>& c_w,const u64& c_start,const str& c_name){
if(!(element(c_w,c_start) == (str("{")))) panic("assertion failed");
std::vector<str> c_variants{};
std::vector<str> c_functions{};
auto c_i = c_start + u64(1ULL);
while(element(c_w,c_i) != (str("}"))){
auto c_tag = c_ident(element(c_w,c_i));
auto c_index = show(u64(c_variants.size()));
c_i = c_i + u64(1ULL);
auto c_kind = (str("std::monostate"));
auto c_param = (str(""));
auto c_argument = (str(""));
if(element(c_w,c_i) == (str("("))){
auto c_payload = c_datatype(c_w,c_i + u64(1ULL));
c_kind = c_payload.c_text;
c_param = (str("const ")) + c_kind + (str("& x"));
c_argument = (str(",x"));
if(!(element(c_w,c_payload.c_next) == (str(")")))) panic("assertion failed");
c_i = c_payload.c_next + u64(1ULL);
c_functions.push_back((str("const auto& get_")) + c_tag + (str("()const{return std::get<")) + c_index + (str(">(data);}")));
}
c_variants.push_back(c_kind);
c_functions.push_back((str("bool is_")) + c_tag + (str("()const{return data.index()==")) + c_index + (str(";}")));
c_functions.push_back((str("static ")) + c_name + (str(" ")) + c_tag + (str("(")) + c_param + (str("){return {V(std::in_place_index<")) + c_index + (str(">")) + c_argument + (str(")};}")));
if(element(c_w,c_i) == (str(","))){
c_i = c_i + u64(1ULL);
}
}
auto c_code = (str("struct ")) + c_name + (str("{using V=std::variant<")) + join_text(c_variants,(str(","))) + (str(">;V data;static constexpr int alternatives=")) + show(u64(c_variants.size())) + (str(";"));
return c_part(c_code + join_text(c_functions,(str(""))) + (str("};")),c_i + u64(1ULL));
}
static str c_translate(const std::vector<str>& c_w,const bool& c_testing){
std::vector<str> c_tests{};
auto c_include = (str("#define YNS_TASKS\n#include \"runtime.hpp\"\n#include \"channel.hpp\"\n#include \"outcome.hpp\"\n"));
c_include = c_include + (str("#include \"native.hpp\"\n"));
auto c_setup = (str(""));
auto c_k = u64(0ULL);
while(element(c_w,c_k) != (str(""))){
if(element(c_w,c_k + u64(1ULL)) == (str("("))){
auto c_module = c_module_for(element(c_w,c_k));
if(c_module != (str(""))){
auto c_header = (str("#include \"")) + c_module + (str(".hpp\"\n"));
if((!includes_value(c_include,c_header))){
c_include = c_include + c_header;
}
if(c_module == (str("host"))){
c_setup = (str("for(int i=1;i<argc;++i)app_args.emplace_back(argv[i]);"));
}
}
}
c_k = c_k + u64(1ULL);
}
auto c_foundMain = false;
std::vector<str> c_headers{};
std::vector<str> c_definitions{};
auto c_receiver = (str(""));
auto c_i = u64(0ULL);
while(element(c_w,c_i) != (str(""))){
auto c_keyword = element(c_w,c_i);
if(c_keyword == (str("}")) && c_receiver != (str(""))){
c_receiver = (str(""));
c_i = c_i + u64(1ULL);
continue;
}
if(c_keyword == (str("trait"))){
c_i = c_i + u64(3ULL);
while(element(c_w,c_i) != (str("}"))){
c_i = c_i + u64(1ULL);
}
c_i = c_i + u64(1ULL);
continue;
}
if(c_keyword == (str("impl"))){
if(!(element(c_w,c_i + u64(2ULL)) == (str("for")))) panic("assertion failed");
auto c_target = c_datatype(c_w,c_i + u64(3ULL));
c_receiver = c_target.c_text;
if(!(element(c_w,c_target.c_next) == (str("{")))) panic("assertion failed");
c_i = c_target.c_next + u64(1ULL);
continue;
}
if(c_keyword == (str("pub")) || c_keyword == (str("priv"))){
c_i = c_i + u64(1ULL);
continue;
}
if(c_keyword == (str("test"))){
c_i = c_i + u64(2ULL);
auto c_prefix = (str(""));
if(element(c_w,c_i) == (str("("))){
auto c_counter = c_ident(element(c_w,c_i + u64(1ULL)));
c_prefix = (str("for(u64 ")) + c_counter + (str("=0;")) + c_counter + (str("<256;++")) + c_counter + (str(")"));
c_i = c_i + u64(5ULL);
}
auto c_body = c_block(c_w,c_i,false);
c_tests.push_back(c_prefix + c_body.c_text);
c_i = c_body.c_next;
continue;
}
auto c_name = c_ident(element(c_w,c_i + u64(1ULL)));
if(c_name == (str("c_main"))){
c_foundMain = true;
}
c_i = c_i + u64(2ULL);
if(c_keyword == (str("enum"))){
auto c_decl = c_enumeration(c_w,c_i,c_name);
c_headers.push_back(c_decl.c_text);
c_i = c_decl.c_next;
continue;
}
std::vector<str> c_typeNames{};
auto c_generic = (str(""));
if(element(c_w,c_i) == (str("<"))){
c_i = c_i + u64(1ULL);
std::vector<str> c_types{};
while(element(c_w,c_i) != (str(">"))){
c_typeNames.push_back(c_ident(element(c_w,c_i)));
c_types.push_back((str("class ")) + c_ident(element(c_w,c_i)));
c_i = c_i + u64(1ULL);
if(element(c_w,c_i) == (str(":"))){
c_i = c_i + u64(2ULL);
}
if(element(c_w,c_i) == (str(","))){
c_i = c_i + u64(1ULL);
}
}
c_generic = (str("template<")) + join_text(c_types,(str(","))) + (str("> "));
c_i = c_i + u64(1ULL);
}
if(c_keyword == (str("struct"))){
if(!(element(c_w,c_i) == (str("{")))) panic("assertion failed");
c_i = c_i + u64(1ULL);
std::vector<str> c_fields{};
std::vector<str> c_guide{};
while(element(c_w,c_i) != (str("}"))){
if(!(element(c_w,c_i + u64(1ULL)) == (str(":")))) panic("assertion failed");
auto c_field = c_datatype(c_w,c_i + u64(2ULL));
c_guide.push_back(c_field.c_text);
c_fields.push_back(c_field.c_text + (str(" ")) + c_ident(element(c_w,c_i)) + (str(";")));
c_i = c_field.c_next;
if(element(c_w,c_i) == (str("}"))){
break;
}
if(!(element(c_w,c_i) == (str(",")))) panic("assertion failed");
c_i = c_i + u64(1ULL);
}
c_headers.push_back(c_generic + (str("struct ")) + c_name + (str("{")) + join_text(c_fields,(str(" "))) + (str("};")));
if(c_generic != (str(""))){
c_headers.push_back(c_generic + c_name + (str("(")) + join_text(c_guide,(str(","))) + (str(")->")) + c_name + (str("<")) + join_text(c_typeNames,(str(","))) + (str(">;")));
}
c_i = c_i + u64(1ULL);
continue;
}
if(!(c_keyword == (str("fn")) && element(c_w,c_i) == (str("(")))) panic("assertion failed");
c_i = c_i + u64(1ULL);
std::vector<str> c_params{};
while(element(c_w,c_i) != (str(")"))){
if(!(element(c_w,c_i + u64(1ULL)) == (str(":")))) panic("assertion failed");
auto c_param = c_datatype(c_w,c_i + u64(2ULL));
auto c_paramType = c_param.c_text;
if(c_paramType == (str("c_Self"))){
c_paramType = c_receiver;
}
c_params.push_back((str("const ")) + c_paramType + (str("& ")) + c_ident(element(c_w,c_i)));
c_i = c_param.c_next;
if(element(c_w,c_i) == (str(")"))){
break;
}
if(!(element(c_w,c_i) == (str(",")))) panic("assertion failed");
c_i = c_i + u64(1ULL);
}
c_i = c_i + u64(1ULL);
auto c_output = (str("void"));
if(element(c_w,c_i) == (str("->"))){
auto c_result = c_datatype(c_w,c_i + u64(1ULL));
c_output = c_result.c_text;
c_i = c_result.c_next;
}
if(c_receiver != (str(""))){
c_name = (str("method_")) + c_name;
if(c_output == (str("c_Self"))){
c_output = c_receiver;
}
}
auto c_signature = c_generic + (str("static ")) + c_output + (str(" ")) + c_name + (str("(")) + join_text(c_params,(str(","))) + (str(")"));
c_headers.push_back(c_signature + (str(";")));
auto c_body = c_block(c_w,c_i,c_output != (str("void")));
c_definitions.push_back(c_signature + c_body.c_text);
c_i = c_body.c_next;
}
auto c_entry = (str(""));
if(c_foundMain){
c_entry = (str("c_main();"));
}
if(c_testing){
c_entry = join_text(c_tests,(str("\n")));
}
return c_include + join_text(c_headers,(str("\n"))) + (str("\n")) + join_text(c_definitions,(str("\n"))) + (str("\nint main(int argc,char** argv){")) + c_setup + c_entry + (str("}"));
}
static str c_parent_path(const str& c_path){
auto c_i = u64(c_path.size());
while(c_i > u64(0ULL)){
c_i = c_i - u64(1ULL);
if(byte_at(c_path,c_i) == u64(47ULL) || byte_at(c_path,c_i) == u64(92ULL)){
return slice_bytes(c_path,u64(0ULL),c_i + u64(1ULL));
}
}
return (str(""));
}
static std::vector<str> c_imports(const str& c_path,const u64& c_depth){
if(!(c_depth < u64(64ULL))) panic("assertion failed");
auto c_file = lib_read_file(c_path);
if(!((c_file.index()==0))) panic("assertion failed");
auto c_words = c_scan(fallback(c_file,(str(""))));
std::vector<str> c_result{};
auto c_i = u64(0ULL);
while(element(c_words,c_i) != (str(""))){
if(element(c_words,c_i) == (str("use"))){
auto c_quoted = element(c_words,c_i + u64(1ULL));
auto c_child = c_imports(c_parent_path(c_path) + slice_bytes(c_quoted,u64(1ULL),u64(c_quoted.size()) - u64(1ULL)),c_depth + u64(1ULL));
auto c_j = u64(0ULL);
while(element(c_child,c_j) != (str(""))){
c_result.push_back(element(c_child,c_j));
c_j = c_j + u64(1ULL);
}
c_i = c_i + u64(2ULL);
}
else {
c_result.push_back(element(c_words,c_i));
c_i = c_i + u64(1ULL);
}
}
c_result.push_back((str("")));
return c_result;
}
static void c_main(){
auto c_options = lib_args();
if(u64(c_options.size()) > u64(0ULL)){
auto c_testing = u64(c_options.size()) > u64(1ULL) && element(c_options,u64(1ULL)) == (str("test"));
print(show(c_translate(c_imports(element(c_options,u64(0ULL)),u64(0ULL)),c_testing)));
}
else {
print(show(c_translate(c_scan(read_all(u64(4194304ULL))),false)));
}
}
int main(int argc,char** argv){for(int i=1;i<argc;++i)app_args.emplace_back(argv[i]);c_main();}
