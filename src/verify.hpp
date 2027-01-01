#pragma once
#include <queue>

// Exhaustively enumerate a bounded transition system in breadth-first order.
// Stop without issuing a success verdict when the work limit is reached.
template<class Step,class Invariant>
static Outcome<u64> lib_explore(u64 initial,u64 actions,u64 limit,Step step,Invariant invariant){
    if(!limit || limit>1000000 || !actions || actions>4096)
        return failure<u64>("invalid exploration bound");
    std::map<u64,std::pair<u64,u64>> parents;
    std::queue<u64> pending;
    parents[initial]={initial,0};
    pending.push(initial);
    u64 transitions=0;
    while(!pending.empty()){
        auto state=pending.front();
        pending.pop();
        if(!invariant(state)){
            std::vector<str> path;
            auto cursor=state;
            while(cursor!=initial){
                auto [prev,action]=parents.at(cursor);
                path.push_back(show(action));
                cursor=prev;
            }
            std::reverse(path.begin(),path.end());
            return failure<u64>("violation state="+show(state)+" actions="+join_text(path,","));
        }
        for(u64 action=0;action<actions;++action){
            if(++transitions>10000000)return failure<u64>("incomplete: transition limit");
            u64 next=step(state,action);
            if(parents.count(next))continue;
            if(parents.size()>=limit)return failure<u64>("incomplete: state limit");
            parents[next]={state,action};
            pending.push(next);
        }
    }
    return success(u64(parents.size()));
}
