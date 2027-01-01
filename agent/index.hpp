#pragma once
#include "front.hpp"

namespace yns {
// The index is separate from the evaluator. It never promotes editor buffers
// into a checked revision or treats a search hit as a type check.
struct SymbolIndex {
    struct Symbol {
        string name,signature,terms;
        set<string> calls;
        int line;
    };
    struct Unit {
        string source;
        vector<string> imports;
        vector<Symbol> symbols;
    };
    map<string,Unit> cache;
    static string lower(string text){
        for(char& c:text)c=char(tolower((unsigned char)c));
        return text;
    }
    static Unit parse(const string& path,string source){
        auto w=lex(path,source,true);
        Unit unit{move(source)};
        for(size_t i=0;i+1<w.size();){
            auto kind=w[i].s;
            if(kind=="use"){
                auto target=J::parse(w[i+1].s,nullptr,false);
                if(!target.is_string())fail(w[i],"import","Expected a quoted import path");
                unit.imports.push_back(target.get<string>());
                i+=2;continue;
            }
            if(kind!="fn"&&kind!="test"&&kind!="struct"&&kind!="enum"&&kind!="trait"&&kind!="refine"){
                ++i;continue;
            }
            auto name=w[i+1].s;
            Symbol sym{name,kind+" "+name,"",{},w[i].line};
            i+=2;
            if(kind=="refine"){
                for(int j=0;j<4&&i+1<w.size();++j)sym.signature+=" "+w[i++].s;
            }else{
                while(i+1<w.size()&&w[i].s!="{")sym.signature+=" "+w[i++].s;
                if(i+1>=w.size())fail(w.back(),"index","Missing body");
                if(i&&w[i-1].s=="needs"){
                    while(i+1<w.size()&&w[i].s!="}")sym.signature+=" "+w[i++].s;
                    sym.signature+=" }";++i;
                }
                if(i+1>=w.size()||w[i].s!="{")fail(w.back(),"index","Missing declaration body");
                int depth=1;
                for(++i;i+1<w.size()&&depth;){
                    auto& s=w[i].s;
                    if(s=="{")++depth;
                    if(s=="}")--depth;
                    if(!s.empty()&&letter(s[0])){
                        sym.terms+=" "+s;
                        if(w[i+1].s=="("&&s!="if"&&s!="while"&&s!="for")sym.calls.insert(s);
                    }
                    ++i;
                }
                if(depth)fail(w.back(),"index","Unclosed body");
            }
            sym.terms=lower(sym.signature+sym.terms);
            unit.symbols.push_back(move(sym));
        }
        return unit;
    }
    J search(const J& q){
        size_t budget=q.value("max_bytes",size_t(2048));
        if(budget<2||budget>1048576)throw runtime_error("max_bytes must be 2..1048576");
        string query=lower(q.value("query",""));
        if(query.size()>512)throw runtime_error("Query too long");
        vector<string> terms;
        for(size_t i=0;i<query.size();){
            if(!letter(query[i])&&!digit(query[i])){++i;continue;}
            auto start=i++;
            while(i<query.size()&&(letter(query[i])||digit(query[i])))++i;
            terms.push_back(query.substr(start,i-start));
        }
        auto base=fs::current_path();
        vector<fs::path> work;
        if(q.contains("catalogRoot")){
            base=fs::u8path(q.at("catalogRoot").get<string>());
            for(auto dir:{"lib","examples"})for(auto& f:fs::directory_iterator(base/dir))
                if(f.path().extension()==".yns")work.push_back(f.path());
        }else work.push_back(fs::u8path(q.at("file").get<string>()));
        set<string> seen,unresolved;
        size_t parsed=0,total=0;
        struct Hit {int score;const Symbol* sym;const string* file;};
        vector<Hit> hits;
        for(size_t i=0;i<work.size();++i){
            auto path=fs::absolute(work[i]).lexically_normal();
            auto key=path.u8string();
            if(!seen.insert(key).second)continue;
            if(seen.size()>4096)throw runtime_error("Too many imports");
            ifstream f(path,ios::binary);
            if(!f)throw runtime_error("Cannot index "+key);
            string text((istreambuf_iterator<char>(f)),{});
            auto it=cache.find(key);
            if(it==cache.end()||it->second.source!=text){
                it=cache.insert_or_assign(key,parse(key,move(text))).first;
                ++parsed;
            }
            for(auto& dep:it->second.imports){
                if(dep.empty()||dep.front()=='@'){unresolved.insert(dep);continue;}
                work.push_back(path.parent_path()/fs::u8path(dep));
            }
            for(auto& sym:it->second.symbols){
                ++total;
                auto name=lower(sym.name);
                int score=0;
                for(auto& term:terms){
                    if(name==term)score+=100;
                    else if(name.find(term)!=string::npos)score+=10;
                    else if(sym.terms.find(term)!=string::npos)score+=2;
                }
                if(score||terms.empty())hits.push_back({score,&sym,&it->first});
            }
        }
        for(auto it=cache.begin();it!=cache.end();)
            if(!seen.count(it->first))it=cache.erase(it);else ++it;
        sort(hits.begin(),hits.end(),[](const Hit& a,const Hit& b){
            if(a.score!=b.score)return a.score>b.score;
            if(a.sym->name!=b.sym->name)return a.sym->name<b.sym->name;
            return *a.file<*b.file;
        });
        J items=J::array();
        size_t bytes=2;
        for(auto& h:hits){
            if(bytes+40>budget)break;
            auto& s=*h.sym;
            auto path=fs::u8path(*h.file).lexically_relative(base);
            J row={{"file",path.empty()?*h.file:path.generic_u8string()},{"line",s.line},{"signature",s.signature}};
            if(!s.calls.empty())row["calls"]=s.calls;
            auto size=row.dump().size()+!items.empty();
            if(bytes+size>budget){
                row.erase("calls");size=row.dump().size()+!items.empty();
                if(bytes+size>budget)continue;
            }
            bytes+=size;items.push_back(move(row));
        }
        return {{"ok",true},{"symbols",total},{"files",seen.size()},{"indexed",parsed},
                {"matches",hits.size()},{"truncated",hits.size()!=items.size()},
                {"unresolved",unresolved},{"bytes",bytes},{"items",move(items)}};
    }
};
}
