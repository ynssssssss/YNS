#ifdef _WIN32
#include "win64.hpp"
#endif
#include "session.hpp"
#include "index.hpp"
#include "workspace.hpp"
using namespace yns;
// Only record successful complete suites. Match exact source tokens instead
// of mtimes so an edit followed by a failed run cannot mask a stale result.
J changedTests(Session& session,const fs::path& file,const char* exe){
    auto dir=fs::absolute(file).parent_path()/"build"/file.stem();
    auto path=dir/"agent-passed.json";
    auto stamp=fs::last_write_time(fs::u8path(exe)).time_since_epoch().count();
    ifstream reader(path,ios::binary);
    auto old=reader?J::parse(reader,nullptr,false):J(nullptr);
    reader.close();
    if(!old.is_object()||old.value("engine",int64_t(0))!=stamp||!old.contains("sources")||!old["sources"].is_object())old={{"sources",J::object()}};
    J sources=J::object();set<string> changed;
    for(auto& [key,f]:session.live){
        sources[key]=J::array({f.name.file,f.source});
        if(!old["sources"].contains(key)||old["sources"][key]!=sources[key])changed.insert(key);
    }
    auto affected=impact(session.live,changed);
    for(auto& [key,f]:session.live)if(f.test&&!affected.count(key))session.passed.insert(key);
    auto result=session.tests({{"changed",true}});
    if(result.at("ok")==true){
        fs::create_directories(dir);
        ofstream out(path,ios::binary|ios::trunc);
        out<<J({{"engine",stamp},{"sources",sources}}).dump();
        out.close();if(!out)throw runtime_error("Cannot save test results");
    }
    result["affected"]=affected;
    return result;
}
int main(int argc,char** argv){
    ios::sync_with_stdio(false);cin.tie(nullptr);
    Session session;
    SymbolIndex index;
    Workspace workspace;
    bool catalog=argc>=2&&string(argv[1])=="catalog";
    bool search=argc>=2&&string(argv[1])=="search";
    bool server=argc==2&&string(argv[1])=="serve";
    bool changed=argc>=2&&string(argv[1])=="test";
    if(changed&&(argc<4||string(argv[3])!="--changed"||argc>5||(argc==5&&string(argv[4])!="--json")))return 42;
    bool fallback=changed||(argc>=2&&string(argv[1])=="check");
    if(!server&&!catalog&&argc<3)return 42;
    string line;
    do{
        if(server&&!getline(cin,line))break;
        auto begin=chrono::steady_clock::now();
        J request,result;
        try{
            if(server)request=J::parse(line);
            else if(search||catalog){
                request={{"op","search"}};
                if(catalog)request["catalogRoot"]=fs::absolute(fs::u8path(argv[0])).parent_path().parent_path().parent_path().u8string();
                else request["file"]=argv[2];
                int start=catalog?2:3;
                if(argc>start)request["query"]=argv[start];
                if(argc>start+1)request["max_bytes"]=stoull(argv[start+1]);
            }
            else{
                request={{"file",argv[2]},{"op",fallback?"check":argv[1]}};
                if(fallback){
                    if(fs::u8path(argv[2]).extension()!=".yns"||(!changed&&(argc>4||(argc==4&&string(argv[3])!="--json"))))return 42;
                    auto dir=fs::absolute(fs::u8path(argv[2])).parent_path();
                    while(true){
                        if(fs::exists(dir/"yns.json"))return 42;
                        if(dir==dir.parent_path())break;
                        dir=dir.parent_path();
                    }
                }
            }
            if(request.value("op","")=="search"){
                if(server&&request.contains("catalogRoot"))throw runtime_error("Use the catalog command");
                result=index.search(request);
            }else if(changed){
                session.update(request);
                result=changedTests(session,fs::u8path(argv[2]),argv[0]);
            }else if(!server&&string(argv[1])=="direct"){
                session.update(request);
#ifdef _WIN32
                result=direct(session.live,fs::u8path(argv[2]));
#else
                throw runtime_error("Direct backend requires Windows x64");
#endif
            }else{
                result=workspace.dispatch(session,request);
                if(request.value("op","")=="reset")index.cache.clear();
            }
        }catch(const Issue& e){
            if(fallback&&e.data.at("code")=="full_check_required")return 42;
            result={{"ok",false},{"diagnostic",e.data},{"revision",session.revision}};
        }catch(const exception& e){
            result={{"ok",false},{"diagnostic",{{"code","request"},{"message",e.what()}}},{"revision",session.revision}};
        }
        if(request.contains("id"))result["id"]=request["id"];
        result["engine"]="agent";
        result["elapsed_us"]=chrono::duration_cast<chrono::microseconds>(chrono::steady_clock::now()-begin).count();
        if(server&&request.is_object()&&request.contains("compact")&&request.at("compact")==true){
            result.erase("engine");
            result.erase("elapsed_us");
            if(result.contains("checked")){
                result["checked_count"]=result.at("checked").size();
                result.erase("checked");
                if(request.value("op",J("check"))!="impact"){
                    result["affected_count"]=result.at("affected").size();
                    result.erase("affected");
                }
            }
            if(result.contains("results")){
                auto& items=result.at("results");
                auto end=remove_if(items.begin(),items.end(),[](const J& item){return item.at("ok")==true;});
                items.erase(end,items.end());
                if(items.empty())result.erase("results");
            }
        }
        bool ok=result.at("ok").get<bool>();
        if(fallback&&argc==3){
            if(ok)cout<<"OK\n";else cerr<<result.at("diagnostic").dump()<<'\n';
        }else cout<<result.dump(-1,' ',false,J::error_handler_t::replace)<<'\n'<<flush;
        if(!server)return ok?0:1;
    }while(server);
}
