#pragma once
#include "front.hpp"
#include <variant>
namespace yns {
using Value=variant<U,string>;
struct Machine {
    const Program& p;
    string input,output;
    U budget=1000000;
    explicit Machine(const Program& program):p(program){}
    Value eval(const Function& f,const vector<Value>& args,int depth=0){
        if(depth>128)fail(f.name,"recursion_limit","Agent evaluation exceeded 128 calls");
        vector<Value> locals(f.locals),stack;
        copy(args.begin(),args.end(),locals.begin());
        auto pop=[&](){
            if(stack.empty())fail(f.name,"invalid_stack","Missing operand");
            auto v=move(stack.back());stack.pop_back();return v;
        };
        auto num=[&](){return get<U>(pop());};
        for(size_t pc=0;pc<f.code.size();){
            const auto& op=f.code[pc++];auto& k=op.kind;
            if(!budget--)fail(f.name,"step_limit","Agent evaluation exceeded its instruction budget");
            if(k=="const")stack.emplace_back(op.n);
            else if(k=="str")stack.emplace_back(op.text);
            else if(k=="load")stack.push_back(locals.at(op.n));
            else if(k=="store")locals.at(op.n)=pop();
            else if(k=="ret")return pop();
            else if(k=="jmp")pc=op.n;
            else if(k=="jz"){if(!num())pc=op.n;}
            else if(k=="!")stack.emplace_back(U(!num()));
            else if(k=="call"){
                auto& callee=p.at(op.text);
                if(op.n>stack.size())fail(f.name,"invalid_stack","Missing call arguments");
                vector<Value> callArgs(stack.end()-op.n,stack.end());stack.resize(stack.size()-op.n);
                auto x=eval(callee,callArgs,depth+1);
                if(callee.result!="void")stack.push_back(move(x));
            }else if(k=="assert"){
                if(!num())fail(f.body.at(op.pos),"assertion_failed","Assertion failed in "+f.name.s);
            }else if(k=="print"){
                if(op.text=="str")output+=get<string>(pop());
                else if(op.text=="bool")output+=num()?"true":"false";
                else output+=to_string(num());
                output+='\n';
                if(output.size()>1048576)fail(f.name,"output_limit","Exceeded 1 MiB output");
            }else if(k=="read_all"){
                if(input.size()>num())fail(f.body.at(op.pos),"input_limit","Input exceeds byte limit");
                stack.emplace_back(input);input.clear();
            }else if(k=="trim"){
                auto s=get<string>(pop());auto first=s.find_first_not_of(" \r\n\t");
                stack.emplace_back(first==string::npos?string():s.substr(first,s.find_last_not_of(" \r\n\t")-first+1));
            }else if(k=="parse_u64"){
                auto s=get<string>(pop());U x=0;auto end=s.data()+s.size();auto parsed=from_chars(s.data(),end,x);
                if(parsed.ec!=errc()||parsed.ptr!=end)fail(f.body.at(op.pos),"invalid_u64","Invalid unsigned decimal input");
                stack.emplace_back(x);
            }else {
                if(op.text=="str"){
                    auto b=get<string>(pop()),a=get<string>(pop());
                    stack.emplace_back(U(k=="=="?a==b:a!=b));continue;
                }
                U b=num(),a=num(),x=0;
                if(!b&&(k=="/"||k=="%"))fail(f.body.at(op.pos),"invalid_division","Division by zero");
                if(k=="+")x=a+b;else if(k=="-")x=a-b;else if(k=="*")x=a*b;else if(k=="/")x=a/b;else if(k=="%")x=a%b;
                else if(k=="==")x=a==b;else if(k=="!=")x=a!=b;else if(k=="<")x=a<b;else if(k==">")x=a>b;
                else if(k=="<=")x=a<=b;else if(k==">=")x=a>=b;else throw logic_error(k);
                stack.emplace_back(x);
            }
        }
        throw logic_error("missing return");
    }
};
set<string> impact(const Program& p,set<string> names){
    map<string,vector<string>> reverse;
    for(auto& [name,f]:p)for(auto& dep:f.calls)reverse[dep].push_back(name);
    vector<string> work(names.begin(),names.end());
    for(size_t i=0;i<work.size();++i)for(auto& n:reverse[work[i]])if(names.insert(n).second)work.push_back(n);
    return names;
}
struct Session {
    Program live;
    set<string> passed;
    U revision=0,state=0;
    string root;
    J sources=J::object();
    map<string,vector<string>> imports;
    map<string,set<string>> callers;
    // With identical imports, names and signatures, callers keep their type
    // proofs. Check changed bodies against the live signatures before commit.
    bool refresh(const J& overlays,J& report){
        Loader delta(overlays);
        delta.shallow=true;
        for(auto& [path,old]:sources.items()){
            string disk;
            if(overlays.contains(path)){
                if(old==overlays.at(path))continue;
                if(!overlays.at(path).is_string())return false;
                disk=overlays.at(path).get<string>();
            }else{
                ifstream in(fs::u8path(path),ios::binary);
                if(!in)return false;
                disk.assign(istreambuf_iterator<char>(in),{});
                if(old==disk)continue;
            }
            // Parse the exact bytes compared above, even if an editor writes
            // the same file again during the request.
            J buffer=J::object();
            buffer[path]=move(disk);
            Loader one(buffer);
            one.shallow=true;
            try {one.load(fs::u8path(path));}
            catch(const Issue&){return false;}
            if(one.imports[path]!=imports[path])return false;
            for(auto& [key,f]:one.p){
                auto prev=live.find(key);
                if(prev==live.end()||prev->second.name.file!=path||prev->second.signature!=f.signature)return false;
            }
            delta.p.merge(one.p);
            delta.sources[path]=move(buffer[path]);
        }
        if(!delta.sources.empty()){
            for(auto& [key,f]:live)
                if(delta.sources.contains(f.name.file)&&!delta.p.count(key))return false;
        }
        set<string> checked;
        for(auto& [key,f]:delta.p){
            auto& old=live.at(key);
            if(old.source==f.source){
                f.code=old.code;f.calls=old.calls;f.locals=old.locals;
            }else{
                Checker(f,live).check();
                checked.insert(key);
            }
        }
        for(auto& key:checked){
            for(auto& dep:live.at(key).calls)callers[dep].erase(key);
            for(auto& dep:delta.p.at(key).calls)callers[dep].insert(key);
        }
        set<string> affected=checked;
        vector<string> work(checked.begin(),checked.end());
        for(size_t i=0;i<work.size();++i){
            auto here=callers.find(work[i]);
            if(here!=callers.end())for(auto& key:here->second)
                if(affected.insert(key).second)work.push_back(key);
        }
        for(auto& key:affected)passed.erase(key);
        for(auto& [key,f]:delta.p)live.at(key)=move(f);
        for(auto& [path,text]:delta.sources.items())sources[path]=move(text);
        report={{"ok",true},{"checked",checked},{"affected",affected},{"reused",live.size()-checked.size()},
                {"revision",++revision},{"files",sources.size()}};
        return true;
    }
    J update(const J& q){
        auto file=fs::absolute(fs::u8path(q.at("file").get<string>())).lexically_normal();
        J overlays=J::object();
        if(q.contains("source"))overlays[file.u8string()]=q.at("source");
        if(q.contains("overlays"))for(auto& [path,text]:q.at("overlays").items())
            overlays[fs::absolute(fs::u8path(path)).lexically_normal().u8string()]=text;
        J fast;
        if(root==file.u8string()&&sources.size()>1&&refresh(overlays,fast))return fast;
        Loader loader(overlays);loader.load(file);
        Program& next=loader.p;
        set<string> changed,checked;
        bool reset=file.u8string()!=root;
        for(auto& [name,f]:next){
            auto prev=live.find(name);
            bool dirty=reset||prev==live.end()||prev->second.source!=f.source||prev->second.name.file!=f.name.file;
            if(dirty)changed.insert(name);
            if(!dirty){
                for(auto& call:prev->second.calls){
                    if(!next.count(call)||next.at(call).signature!=live.at(call).signature){dirty=true;break;}
                }
            }
            if(dirty){Checker(f,next).check();checked.insert(name);}
            else{
                f.code=prev->second.code;f.calls=prev->second.calls;f.locals=prev->second.locals;
            }
        }
        for(auto& [name,f]:live)if(!next.count(name))changed.insert(name);
        auto affected=impact(next,changed);
        if(reset){passed.clear();state=0;}
        for(auto& key:affected)passed.erase(key);
        imports.swap(loader.imports);
        callers.clear();
        for(auto& [name,f]:next)for(auto& callee:f.calls)callers[callee].insert(name);
        sources.swap(loader.sources);root=file.u8string();live.swap(next);++revision;
        return {{"ok",true},{"checked",checked},{"affected",affected},{"reused",live.size()-checked.size()},{"revision",revision},{"files",loader.done.size()}};
    }
    J tests(const J& q){
        J results=J::array();
        size_t skipped=0,failed=0,matched=0;
        string filter=q.value("filter","");
        bool replay=q.contains("seed"),onlyChanged=q.value("changed",false);
        if(replay&&!q.at("seed").is_number_unsigned())throw runtime_error("Expected unsigned seed");
        for(auto& [key,f]:live){
            if(!f.test)continue;
            auto name=key.substr(5);
            bool seeded=!f.args.empty();
            if(name.find(filter)==string::npos||(replay&&!seeded)){++skipped;continue;}
            ++matched;
            if(!replay&&onlyChanged&&passed.count(key)){++skipped;continue;}
            auto trial=[&](U n)->J{
                Machine machine(live);
                try{vector<Value> argv;if(seeded)argv.emplace_back(n);machine.eval(f,argv);return nullptr;}
                catch(const Issue& e){return e.data;}
            };
            J item={{"name",name},{"ok",true}};
            for(U i=0;i<(seeded&&!replay?256:1);++i){
                U original=replay?q.at("seed").get<U>():(i*149+101)%256;
                J problem=trial(original);
                if(problem.is_null())continue;
                ++failed;passed.erase(key);item["ok"]=false;
                if(seeded){
                    // Keep the same failure site. Exhaust the bounded domain,
                    // then clear bits for large explicit replay seeds.
                    U best=original;
                    auto same=[&](U n){
                        auto r=trial(n);
                        return !r.is_null()&&r["code"]==problem["code"]&&r["file"]==problem["file"]&&r["line"]==problem["line"]&&r["column"]==problem["column"];
                    };
                    for(U n=0;n<min<U>(256,best);++n)if(same(n)){best=n;break;}
                    if(best>=256)for(int bit=63;bit>=0;--bit){U smaller=best&~(U(1)<<bit);if(smaller<best&&same(smaller))best=smaller;}
                    item["original_seed"]=original;item["seed"]=best;
                    item["replay"]={{"op","test"},{"filter",name},{"seed",best}};
                }
                item["diagnostic"]=problem;break;
            }
            if(item["ok"]==true&&!replay)passed.insert(key);
            results.push_back(item);
        }
        if(!matched&&(replay||!filter.empty()))throw runtime_error("No matching tests");
        return {{"ok",failed==0},{"passed",results.size()-failed},{"failed",failed},{"skipped",skipped},{"results",results},{"revision",revision}};
    }
    J request(const J& q){
        auto op=q.value("op","check");
        static const set<string> valid={"check","reload","run","tick","test","impact","context","preview","apply","rename","record","reset"};
        if(!valid.count(op))throw runtime_error("Unknown operation "+op);
        if(q.contains("revision")&&q.at("revision")!=revision)throw runtime_error("Stale revision");
        if(op=="reset"){
            auto next=revision+1;
            *this=Session{};
            revision=next;
            return {{"ok",true},{"revision",revision}};
        }
        if(op=="record"){
            const auto name=q.at("name").get<string>();
            if(!live.count(name)||live.at(name).signature!="u64:u64"||live.at(name).test)
                throw runtime_error("Expected a u64 -> u64 function");
            if(!q.at("input").is_number_unsigned())throw runtime_error("Expected unsigned input");
            U input=q.at("input").get<U>();
            Machine m(live);
            U result=get<U>(m.eval(live.at(name),{input}));
            string test="test \"record "+name+" "+to_string(input)+"\" { assert "+name+"("+to_string(input)+") == "+to_string(result)+" }";
            return {{"ok",true},{"revision",revision},{"observed",result},{"test",test}};
        }
        if(op=="rename"){
            if(root.empty()||!q.contains("revision"))throw runtime_error("Load a revision before renaming");
            auto from=q.at("name").get<string>(),to=q.at("to").get<string>();
            if(from=="main"||to=="main"||!live.count(from)||live.at(from).test||live.count(to))
                throw runtime_error("Invalid function rename or conflict");
            auto proposed=lex("",to);
            if(proposed.size()!=2||Reader{proposed}.id().s!=to)throw runtime_error("Invalid new identifier");
            auto staged=sources;
            J edits=J::array();
            for(auto& [file,body]:staged.items()){
                auto& text=body.get_ref<string&>();
                auto tokens=lex(file,text);
                vector<size_t> lines{size_t(text.compare(0,3,"\xef\xbb\xbf")==0?3:0)};
                for(size_t i=0;i<text.size();++i)if(text[i]=='\n')lines.push_back(i+1);
                for(size_t i=tokens.size()-1;i>0;--i){
                    auto& t=tokens[i-1];
                    if(t.s==to)throw runtime_error("New identifier already in use");
                    if(t.s!=from||tokens[i].s!="(")continue;
                    auto pos=lines.at(t.line-1)+t.col-1;
                    if(text.compare(pos,from.size(),from))throw runtime_error("Invalid source location");
                    text.replace(pos,from.size(),to);
                    edits.push_back({{"file",file},{"line",t.line},{"column",t.col},{"expected",from},{"replacement",to}});
                }
            }
            Session candidate=*this;
            J result=candidate.update({{"file",root},{"overlays",staged}});
            result.update(candidate.tests(J::object()));
            bool accept=q.value("commit",false)&&result.at("ok")==true;
            if(accept){
                if(passed.empty()||result.at("passed")==0)throw runtime_error("Run baseline tests before committing a rename");
                *this=move(candidate);
            }
            result["applied"]=accept;
            result["revision"]=revision;
            result["edits"]=move(edits);
            return result;
        }
        if(q.contains("patch")){
            if(op!="preview"&&op!="reload"&&op!="apply")throw runtime_error("Patch requires preview, apply or reload");
            if(root.empty()||!q.contains("revision")||q.contains("source")||q.contains("overlays")||q.contains("file"))
                throw runtime_error("Patch requires a loaded revision and no source overrides");
            J patches=q.at("patch");
            if(patches.is_object())patches=J::array({patches});
            if(!patches.is_array()||patches.empty()||patches.size()>128)
                throw runtime_error("Expected 1..128 edits");
            J expanded=q;
            expanded.erase("patch");
            expanded["file"]=root;
            expanded["overlays"]=sources;
            for(const auto& patch:patches){
                auto path=fs::absolute(fs::u8path(patch.value("file",root))).lexically_normal().u8string();
                if(!sources.contains(path))throw runtime_error("Patch file outside loaded program");
                auto before=patch.at("from").get<string>();
                auto after=patch.at("to").get<string>();
                auto& text=expanded.at("overlays").at(path).get_ref<string&>();
                auto pos=text.find(before);
                if(before.empty()||pos==string::npos||text.find(before,pos+1)!=string::npos)
                    throw runtime_error("Patch must match exactly once");
                text.replace(pos,before.size(),after);
            }
            return request(expanded);
        }
        if(op=="apply"||op=="preview"){
            const bool apply=op=="apply";
            if(apply&&(root.empty()||!q.contains("revision")||q.contains("seed")||q.contains("filter")))
                throw runtime_error("Apply requires an unfiltered current revision");
            if(!q.contains("file"))throw runtime_error("Preview requires an entry file");
            // Keep edits, test results and invalidations private to this request.
            Session candidate=*this;
            J report;
            try { report=candidate.update(q); }
            catch(const Issue& issue){
                if(!q.value("repair",false)||!issue.data.contains("edit"))throw;
                // Repair one unambiguous spelling error in supplied text only.
                auto path=issue.data.at("file").get<string>();
                auto fix=issue.data.at("edit");
                J retry=q;
                J* input=nullptr;
                if(retry.contains("source")&&fs::absolute(fs::u8path(q.at("file").get<string>())).lexically_normal().u8string()==path)
                    input=&retry.at("source");
                if(retry.contains("overlays"))for(auto& [key,text]:retry.at("overlays").items())
                    if(fs::absolute(fs::u8path(key)).lexically_normal().u8string()==path)input=&text;
                if(!input)throw;
                auto& text=input->get_ref<string&>();
                size_t pos=0;
                for(int n=1;n<fix.at("line").get<int>();++n){
                    pos=text.find('\n',pos);
                    if(pos==string::npos)throw;
                    ++pos;
                }
                pos+=fix.at("column").get<size_t>()-1;
                auto expected=fix.at("expected").get<string>();
                if(pos>text.size()||text.compare(pos,expected.size(),expected)!=0)throw;
                text.replace(pos,expected.size(),fix.at("replacement").get<string>());
                report=candidate.update(retry);
                fix["file"]=path;
                report["repair"]=fix;
            }
            if(apply){
                if(candidate.root!=root)throw runtime_error("Apply cannot switch projects");
                if(passed.empty())throw runtime_error("Run baseline tests before apply");
                for(auto& [key,f]:live)if(f.test&&(!candidate.live.count(key)||candidate.live.at(key).source!=f.source))
                    throw runtime_error("Apply cannot remove or rewrite baseline tests");
            }
            J options={{"changed",!report.contains("repair")}};
            if(q.contains("seed")){
                options["seed"]=q.at("seed");
                options["filter"]=q.at("filter");
            }
            report.update(candidate.tests(options));
            // Return the replay options once per failure without echoing source.
            for(auto& item:report["results"])if(item.contains("replay")){
                auto& replay=item["replay"];
                replay["op"]="preview";
                replay["revision"]=revision;
            }
            if(apply){
                report["applied"]=false;
                if(report.at("ok")==true){
                    if(report.at("passed")==0)throw runtime_error("No affected tests passed");
                    *this=move(candidate);
                    report["applied"]=true;
                }
            }else report["preview"]=true;
            report["revision"]=revision;
            return report;
        }
        J result={{"ok",true},{"revision",revision}};
        if(q.contains("file"))result=update(q);
        else if(root.empty()||q.contains("source")||q.contains("overlays")||op=="check"||op=="reload")throw runtime_error("Provide an entry file");
        if(op=="check"||op=="reload")return result;
        if(op=="test"){result.update(tests(q));return result;}
        if(op=="context"){
            const auto name=q.at("name").get<string>();
            if(!live.count(name))throw runtime_error("Unknown declaration");
            const auto& f=live.at(name);
            J args=J::array();
            for(auto& [param,type]:f.args)args.push_back({{"name",param},{"type",type}});
            set<string> callers,tests;
            for(auto& [key,other]:live)if(other.calls.count(name))callers.insert(key);
            for(auto& key:impact(live,{name}))if(live.at(key).test)tests.insert(key.substr(5));
            result["symbol"]={{"name",name},{"file",f.name.file},{"line",f.name.line},
                {"column",f.name.col},{"params",args},{"result",f.result},{"calls",f.calls},
                {"callers",callers},{"tests",tests}};
            return result;
        }
        if(op=="impact"){
            auto name=q.at("name").get<string>();
            if(!live.count(name))throw runtime_error("Unknown declaration");
            result["affected"]=impact(live,{name});return result;
        }
        if(op=="run"){
            if(!live.count("main"))throw runtime_error("Missing main");
            Machine m(live);m.input=q.value("stdin","");m.eval(live.at("main"),{});
            result["stdout"]=m.output;return result;
        }
        if(op=="tick"){
            auto name=q.value("name","step");
            if(!live.count(name)||live.at(name).signature!="u64:u64")throw runtime_error("Expected fn step(state: u64) -> u64");
            Machine m(live);
            U previous=q.value("state",state);
            state=get<U>(m.eval(live.at(name),{previous}));
            result["state"]=state;result["stdout"]=m.output;return result;
        }
        throw runtime_error("Unknown operation "+op);
    }
};
}
