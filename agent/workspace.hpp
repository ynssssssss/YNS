#pragma once
#include "session.hpp"

namespace yns {
// Plans keep only touched baseline files. All mutations still go through the
// normal revision check, type checker, test guard and atomic session swap.
struct Workspace {
    struct Plan { string root; J files,patch; };
    map<string,Plan> pending;

    J dispatch(Session& s,const J& q){
        auto op=q.value("op","");
        if(op=="reset"){
            auto result=s.request(q);
            pending.clear();
            return result;
        }
        if(op=="checkpoint"){
            if(s.root.empty()||q.at("revision")!=s.revision)throw runtime_error("Expected current revision");
            return {{"ok",true},{"revision",s.revision},{"snapshot",{
                {"format",1},{"file",s.root},{"overlays",s.sources},{"state",s.state}}}};
        }
        if(op=="restore"){
            if(!s.root.empty())throw runtime_error("Restore requires an empty session");
            const auto& snap=q.at("snapshot");
            if(snap.at("format")!=1||!snap.at("state").is_number_unsigned()||
               !snap.at("overlays").is_object()||!snap.at("overlays").contains(snap.at("file").get<string>()))
                throw runtime_error("Invalid checkpoint");
            Session copy;
            copy.revision=s.revision;
            J result=copy.update({{"file",snap.at("file")},{"overlays",snap.at("overlays")}});
            if(copy.sources!=snap.at("overlays"))throw runtime_error("Checkpoint source set changed");
            result.update(copy.tests(J::object()));
            if(result.at("ok")==true){
                copy.state=snap.at("state").get<U>();
                s=move(copy);
            }else result["revision"]=s.revision;
            return result;
        }
        if(op!="plan"&&op!="merge"&&op!="discard")return s.request(q);
        if(s.root.empty()||q.at("revision")!=s.revision)throw runtime_error("Expected current revision");
        const auto key=q.at("plan").get<string>();
        if(key.empty()||key.size()>128)throw runtime_error("Expected plan name of 1..128 bytes");
        if(op=="plan"){
            if(pending.count(key)||pending.size()>=16)throw runtime_error("Plan exists or plan limit reached");
            Plan entry{s.root,J::object(),q.at("patch")};
            auto reply=s.request({{"op","preview"},{"patch",entry.patch},{"revision",s.revision}});
            if(reply.at("ok")==true){
                if(reply.at("passed")==0)throw runtime_error("No affected tests passed");
                auto capture=[&](const J& edit){
                    auto file=fs::absolute(fs::u8path(edit.value("file",s.root))).lexically_normal().u8string();
                    entry.files[file]=s.sources.at(file);
                };
                if(entry.patch.is_array())for(auto& edit:entry.patch)capture(edit);
                else capture(entry.patch);
                pending.emplace(key,move(entry));
                reply["plan"]=key;
            }
            return reply;
        }
        auto it=pending.find(key);
        if(it==pending.end())throw runtime_error("Unknown plan");
        if(op=="discard"){
            pending.erase(it);
            return {{"ok",true},{"revision",s.revision}};
        }
        if(it->second.root!=s.root)throw runtime_error("Different project");
        for(auto& [file,text]:it->second.files.items())
            if(!s.sources.contains(file)||s.sources.at(file)!=text)throw runtime_error("Plan conflict: "+file);
        auto reply=s.request({{"op","apply"},{"patch",it->second.patch},{"revision",s.revision}});
        if(reply.value("applied",false))pending.erase(it);
        return reply;
    }
};
}
