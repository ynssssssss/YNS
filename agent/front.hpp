#pragma once
#include "../src/vendor/json.hpp"
#include <filesystem>
#include <iostream>
#include <fstream>
#include <charconv>
#include <chrono>
#include <set>
#include <map>
#include <vector>
#include <string>
#include <algorithm>
#include <cctype>

namespace yns {
namespace fs=std::filesystem;
using namespace std;
using J=nlohmann::json;
using U=uint64_t;
struct Issue { J data; };
struct Token {
    string s,file;
    int line=1,col=1;
};
[[noreturn]] void fail(const Token& t,string code,string message,string hint="",string replace=""){
    J d={{"code",code},{"message",message},{"file",t.file},{"line",t.line},{"column",t.col},{"token",t.s}};
    if(!hint.empty()) d["hint"]=hint;
    if(!replace.empty()) d["edit"]={{"expected",t.s},{"replacement",replace},{"line",t.line},{"column",t.col}};
    throw Issue{d};
}
[[noreturn]] void full(const Token& t){
    fail(t,"full_check_required","This construct needs the full YNS compiler.","Run yns check FILE --full.");
}
bool letter(char c){return c=='_'||isalpha((unsigned char)c);}
bool digit(char c){return c>='0'&&c<='9';}
vector<Token> lex(const string& file,const string& src,bool index=false){
    vector<Token> out;
    size_t i=src.compare(0,3,"\xef\xbb\xbf")==0?3:0;
    int line=1,col=1;
    while(i<src.size()){
        char c=src[i];
        if(isspace((unsigned char)c)){++i;if(c=='\n'){++line;col=1;}else ++col;continue;}
        if(src.compare(i,2,"//")==0){while(i<src.size()&&src[i]!='\n')++i;continue;}
        size_t begin=i++;
        Token t{"",file,line,col};
        if(letter(c)){
            while(i<src.size()&&(letter(src[i])||digit(src[i]))) ++i;
            if(c=='r'&&src[i]=='#'){
                if(!index)full(t);
                auto end=src.find("\"#",i+2);
                if(end==string::npos)fail(t,"string","Unclosed raw string");
                i=end+2;
                int lines=int(count(src.begin()+begin,src.begin()+i,'\n'));
                if(lines){
                    line+=lines;col=int(i-src.rfind('\n',i-1));
                    t.s=src.substr(begin,i-begin);out.push_back(move(t));continue;
                }
            }
        }else if(digit(c)){
            while(digit(src[i]))++i;
            if(src.compare(i,3,"u64")==0)i+=3;
            else if(!index&&(letter(src[i])||(src[i]=='.'&&src[i+1]!='.')))full(t);
        }else if(c=='"'){
            while(i<src.size()&&src[i]!='"'){
                if(src[i]=='\n')break;
                if(src[i]=='\\'&&i+1<src.size())++i;
                ++i;
            }
            if(i==src.size()||src[i]!='"')fail(t,"string","Unclosed string","Insert a closing quote.");
            ++i;
        }else {
            static const set<string> pairs={"->","==","!=","<=",">=","&&","||","..","=>"};
            if(pairs.count(src.substr(begin,2)))++i;
        }
        t.s=src.substr(begin,i-begin);col+=int(i-begin);out.push_back(move(t));
    }
    out.push_back({"",file,line,col});
    return out;
}
struct Reader {
    const vector<Token>& w; size_t i=0;
    const Token& cur()const{return w.at(i);}
    bool at(const string& s)const{return cur().s==s;}
    bool eat(const string& s){if(!at(s))return false;++i;return true;}
    Token next(){if(at(""))fail(cur(),"syntax","Unexpected end of input");return w[i++];}
    Token take(string s){if(!at(s))fail(cur(),"syntax","Expected "+s,"Insert "+s+" before this token.");return next();}
    Token id(){
        auto t=next();
        static const set<string> reserved={"fn","let","true","false","assert","test","if","else","return","use","move","for","in","while","match","enum","struct","model","trait","impl","priv","pub","scope","fork","continue","break"};
        if(!letter(t.s.front())||reserved.count(t.s))fail(t,"identifier","Expected a name");
        return t;
    }
    string type(){auto t=next();if(t.s!="u64"&&t.s!="bool"&&t.s!="str")full(t);return t.s;}
    string quoted(){
        auto t=next();
        if(t.s.front()!='"')fail(t,"syntax","Expected a quoted string");
        auto v=J::parse(t.s,nullptr,false);
        if(!v.is_string())fail(t,"string","Invalid string escape");
        return v.get<string>();
    }
};
struct Op { string kind; U n; string text; size_t pos; };
struct Function {
    Token name;
    vector<pair<string,string>> args;
    string result="void",signature,source;
    bool test=false;
    vector<Token> body;
    set<string> calls;
    vector<Op> code;
    size_t locals=0;
};
using Program=map<string,Function>;
struct Loader {
    Program p;
    bool shallow=false;
    map<string,vector<string>> imports;
    set<string> active,done;
    J sources=J::object();
    const J& overlays;
    explicit Loader(const J& o):overlays(o){}
    void load(const fs::path& input){
        auto path=fs::absolute(input).lexically_normal();
        string file=path.u8string();
        if(done.count(file))return;
        if(active.size()>=64||!active.insert(file).second)fail({"use",file},"import_cycle","Cyclic or excessively deep import");
        string text;
        if(overlays.contains(file))text=overlays.at(file).get<string>();
        else{
            ifstream f(path,ios::binary);
            if(!f)fail({"",file},"read","Cannot open source file");
            text.assign(istreambuf_iterator<char>(f),{});
        }
        sources[file]=text;
        auto tokens=lex(file,text);
        Reader r{tokens};
        while(!r.at("")){
            if(r.eat("use")){
                string target=r.quoted();
                if(target.empty()||target.front()=='@')full(r.cur());
                imports[file].push_back(target);
                if(!shallow)load(path.parent_path()/fs::u8path(target));
                r.eat(";");continue;
            }
            size_t start=r.i;
            Function fn;
            r.eat("pub");
            if(r.eat("test")){
                fn.test=true;fn.name=r.cur();fn.name.s="test:"+r.quoted();
            }else{
                if(!r.eat("fn"))full(r.cur());
                fn.name=r.id();
                static const set<string> builtins={"print","parse_u64","read_all","join","len","str","f64","u64","bool","i64","args","read_bytes","read_file","write_file","now_ms","log","exists","env","sleep_ms"};
                if(builtins.count(fn.name.s))full(fn.name);
                if(r.at("<"))full(r.cur());
            }
            if(!fn.test||r.at("(")){
                r.take("(");
                while(!r.at(")")){
                    auto n=r.id();r.take(":");
                    for(auto& a:fn.args)if(a.first==n.s)fail(n,"duplicate","Duplicate parameter");
                    fn.args.emplace_back(n.s,r.type());
                    if(!r.eat(","))break;
                }
                r.take(")");
            }
            if(!fn.test&&r.eat("->"))fn.result=r.type();
            if(r.at("needs"))full(r.cur());
            if(fn.name.s=="main"&&(!fn.args.empty()||fn.result!="void"))fail(fn.name,"entry","Expected fn main()");
            if(fn.test&&(fn.args.size()>1||(!fn.args.empty()&&fn.args[0].second!="u64")))fail(fn.name,"seed","Use one u64 test parameter");
            fn.signature=fn.result;
            for(auto& a:fn.args)fn.signature+=":"+a.second;
            r.take("{");size_t first=r.i;
            int depth=1;
            while(depth){
                auto t=r.next();
                if(t.s=="{")++depth;
                if(t.s=="}")--depth;
            }
            fn.body.assign(tokens.begin()+first,tokens.begin()+r.i);
            Token eof=fn.body.back();eof.s="";fn.body.push_back(eof);
            for(size_t j=start;j<r.i;++j){fn.source+=tokens[j].s;fn.source.push_back('\0');}
            string key=fn.name.s;
            if(p.count(key))fail(fn.name,"duplicate","Duplicate declaration "+key);
            p.emplace(key,move(fn));r.eat(";");
        }
        active.erase(file);done.insert(file);
    }
};
int distanceTo(const string& a,const string& b){
    if(a.size()>100||b.size()>100)return 999;
    vector<int> row(b.size()+1);
    for(size_t j=0;j<row.size();++j)row[j]=int(j);
    for(char c:a){
        int prev=row[0]++;
        for(size_t j=1;j<row.size();++j){
            int old=row[j];row[j]=min({prev+(c!=b[j-1]),old+1,row[j-1]+1});prev=old;
        }
    }
    return row.back();
}
struct Checker:Reader {
    Function& f;
    const Program& program;
    map<string,pair<string,size_t>> vars;
    int depth=0;
    Checker(Function& fn,const Program& p):Reader{fn.body},f(fn),program(p){
        for(auto& a:f.args)vars[a.first]={a.second,f.locals++};
    }
    size_t emit(string kind,U n=0,string value="",size_t loc=SIZE_MAX){
        f.code.push_back({kind,n,move(value),loc==SIZE_MAX?i-1:loc});return f.code.size()-1;
    }
    void patch(size_t k){f.code[k].n=f.code.size();}
    [[noreturn]] void unknown(const Token& t,bool call){
        int best=3;string replace;
        auto suggest=[&](string name){int d=distanceTo(t.s,name);if(d<best){best=d;replace=name;}else if(d==best){replace.clear();}};
        if(call){for(auto& pair:program)if(!pair.second.test)suggest(pair.first);}
        else for(auto& pair:vars)suggest(pair.first);
        fail(t,"unbound_name","Unknown "+string(call?"function ":"variable ")+t.s,replace.empty()?"Declare or import the name.":"Did you mean "+replace+"?",replace);
    }
    void expect(const Token& t,string required,string actual){
        if(required!=actual)fail(t,"type_mismatch","Expected "+required+", got "+actual,"Use a value of type "+required+".");
    }
    string value(){
        size_t pos=i;auto t=next();
        if(t.s=="("){auto type=expression();take(")");return type;}
        if(t.s=="!"){expect(t,"bool",expression(7));emit("!");return "bool";}
        if(t.s=="if"){
            expect(t,"bool",expression());auto no=emit("jz");
            take("{");auto yes=expression();take("}");auto end=emit("jmp");patch(no);
            take("else");take("{");auto other=expression();take("}");patch(end);expect(t,yes,other);return yes;
        }
        if(t.s=="true"||t.s=="false"){emit("const",t.s=="true");return "bool";}
        if(t.s.front()=='"'){
            if(t.s.find('$')!=string::npos)full(t);
            --i;emit("str",0,quoted(),pos);return "str";
        }
        if(digit(t.s.front())){
            U n=0;auto last=t.s.data()+t.s.size();
            if(t.s.size()>3&&t.s.substr(t.s.size()-3)=="u64")last-=3;
            auto v=from_chars(t.s.data(),last,n);
            if(v.ec!=errc()||v.ptr!=last)fail(t,"number","Expected a u64 literal in range");
            emit("const",n);return "u64";
        }
        if(!letter(t.s[0])||t.s=="fork"||t.s=="move"||t.s=="match"||at(".")||at("[")||at("{")&&isupper((unsigned char)t.s[0]))full(t);
        if(!eat("(")){
            if(!vars.count(t.s))unknown(t,false);
            auto& a=vars.at(t.s);emit("load",a.second);return a.first;
        }
        string result;vector<string> args;
        if(t.s=="print"){result="void";args={"scalar"};}
        else if(t.s=="parse_u64"){result="u64";args={"str"};}
        else if(t.s=="read_all"){result="str";args={"u64"};}
        else{
            if(!program.count(t.s)){
                static const set<string> other={"args","env","now_ms","sleep_ms","log","read_file","write_file","exists","read_bytes","join","str","f64","len","Ok","Err","Some","regex_match","date_utc","parse_int","sqlite_query","explore","mock_http","desktop_form"};
                if(other.count(t.s)||t.s.find("http_")==0||t.s.find("json_")==0)full(t);
                unknown(t,true);
            }
            auto& fn=program.at(t.s);
            for(auto& a:fn.args)args.push_back(a.second);
            result=fn.result;f.calls.insert(t.s);
        }
        size_t count=0;string actual;
        while(!at(")")){
            auto arg=cur();actual=expression();
            if(count>=args.size())fail(t,"arity","Too many arguments for "+t.s);
            if(args[count]!="scalar"||actual=="void")expect(arg,args[count],actual);
            ++count;if(!eat(","))break;
        }
        take(")");
        if(count!=args.size())fail(t,"arity","Expected "+to_string(args.size())+" arguments for "+t.s);
        if(t.s=="print")emit("print",0,actual,pos);
        else if(t.s=="parse_u64"||t.s=="read_all")emit(t.s,0,"",pos);
        else emit("call",count,t.s,pos);
        return result;
    }
    string expression(int minLevel=1){
        if(++depth>128)fail(cur(),"depth","Expression nesting exceeds 128");
        auto left=value();
        while(at(".")){
            auto dot=next();if(!eat("trim"))full(dot);take("(");take(")");expect(dot,"str",left);emit("trim");
        }
        static const map<string,int> rank={{"||",1},{"&&",2},{"==",3},{"!=",3},{"<",4},{"<=",4},{">",4},{">=",4},{"+",5},{"-",5},{"*",6},{"/",6},{"%",6}};
        while(true){
            if(at("[")||at("?"))full(cur());
            auto op=rank.find(cur().s);
            if(op==rank.end()||op->second<minLevel)break;
            size_t pos=i;auto t=next();
            if(t.s=="&&"||t.s=="||"){
                expect(t,"bool",left);
                if(t.s=="||")emit("!");
                auto skip=emit("jz");
                expect(t,"bool",expression(op->second+1));
                auto done=emit("jmp");
                patch(skip);
                emit("const",t.s=="||"?1:0);
                patch(done);
                continue;
            }
            auto right=expression(op->second+1);
            expect(t,left,right);
            if(left=="str"&&t.s=="+")full(t);
            if(op->second>3)expect(t,"u64",left);
            if(left=="void")fail(t,"type_mismatch","Cannot compare void");
            emit(t.s,0,left,pos);
            if(op->second<=4)left="bool";
        }
        --depth;return left;
    }
    struct Loop {vector<size_t> breaks,continues;};
    vector<Loop> loops;
    set<size_t> readonly;
    int nesting=0;
    bool controls(){
        if(!at("if"))return false;
        if(f.result=="void")return true;
        int braces=0;
        for(size_t j=i+1;j+1<w.size();++j){
            if(w[j].s=="{")++braces;
            if(w[j].s=="return"||w[j].s=="break"||w[j].s=="continue")return true;
            if(w[j].s=="}"&&--braces==0)return w[j+1].s!="else";
        }
        return false;
    }
    bool nested(){
        take("{");auto outer=vars;
        auto done=block(false);take("}");vars=move(outer);return done;
    }
    void loop(bool range,const Token& site){
        auto outer=vars;
        size_t index=0,limit=0;
        Token var;
        if(range){
            var=id();take("in");
            if(vars.count(var.s))fail(var,"duplicate","Loop variable is already bound");
            expect(var,"u64",expression());if(!eat(".."))full(var);
            index=f.locals++;limit=f.locals++;
            emit("store",index);
            expect(var,"u64",expression());emit("store",limit);
            vars[var.s]={"u64",index};readonly.insert(index);
        }
        auto start=f.code.size();
        if(range){emit("load",index);emit("load",limit);emit("<");}
        else expect(site,"bool",expression());
        auto end=emit("jz");
        loops.emplace_back();nested();
        for(auto k:loops.back().continues)patch(k);
        if(range){emit("load",index);emit("const",1);emit("+");emit("store",index);}
        emit("jmp",start);patch(end);
        for(auto k:loops.back().breaks)patch(k);
        loops.pop_back();vars=move(outer);
    }
    bool block(bool top){
        if(++nesting>96)fail(cur(),"depth","Too many nested blocks");
        bool returned=false;
        while(!at("}")){
            if(eat(";"))continue;
            auto here=cur();
            if(returned)full(here);
            if(at("scope")||at("provide"))full(here);
            if(eat("for")||eat("while")){loop(here.s=="for",here);continue;}
            if(eat("break")||eat("continue")){
                if(loops.empty())fail(here,"loop","Only valid inside a loop");
                auto& l=loops.back();(here.s=="break"?l.breaks:l.continues).push_back(emit("jmp"));continue;
            }
            if(controls()){
                next();expect(here,"bool",expression());auto no=emit("jz");bool yesDone=nested();
                if(eat("else")){
                    if(at("if"))full(cur());
                    auto end=emit("jmp");patch(no);bool noDone=nested();patch(end);returned=yesDone&&noDone;
                }else patch(no);
                continue;
            }
            if(letter(here.s[0])&&i+1<w.size()&&w[i+1].s=="="){
                next();next();if(!vars.count(here.s))unknown(here,false);
                auto slot=vars.at(here.s);
                if(slot.second<f.args.size()||readonly.count(slot.second))fail(here,"readonly","Cannot assign a parameter or loop index");
                expect(here,slot.first,expression());emit("store",slot.second);continue;
            }
            if(eat("let")){
                auto name=id();if(vars.count(name.s))fail(name,"duplicate","Duplicate local "+name.s);
                string type=eat(":")?Reader::type():"";
                take("=");auto site=cur();auto actual=expression();
                if(actual=="void")fail(site,"type_mismatch","A variable needs a value");
                if(type!="")expect(site,type,actual);
                vars[name.s]={actual,f.locals++};emit("store",f.locals-1);
            }else if(eat("assert")){
                auto pos=i-1;expect(here,"bool",expression());emit("assert",0,"",pos);
            }else{
                bool explicitRet=eat("return");
                auto result=expression();if(at("="))full(cur());
                if(explicitRet||(top&&at("}")&&f.result!="void")){
                    if(result=="void")full(here);
                    expect(here,f.result,result);emit("ret");returned=true;
                }else if(result!="void")full(here);
            }
            eat(";");
        }
        --nesting;return returned;
    }
    void check(){
        if(!block(true)){
            if(f.result!="void")fail(cur(),"missing_return","Missing "+f.result+" result");
            emit("const");emit("ret");
        }
    }
};
}
