#include "vendor/httplib.h"
#include <atomic>
using Endpoint = Outcome<str>(*)(const str&,const str&,const str&);

// Limit accepted work even when several
// connections are already queued when the final request is dispatched.
static Outcome<u64> lib_http_serve_on(const str& address,u64 port,u64 limit,Endpoint handle) {
    if(address.empty() || address.find('\0')!=str::npos) return failure<u64>("Invalid bind address");
    if (!port || port>65535) return failure<u64>("Expected a port from 1 to 65535");
    std::atomic<u64> accepted{0};
    httplib::Server server;
    server.new_task_queue=[] { return new httplib::ThreadPool(4,64); };
    server.set_keep_alive_max_count(1);
    server.set_read_timeout(5,0);
    server.set_write_timeout(5,0);
    server.set_payload_max_length(1024*1024);
    auto route=[&](const httplib::Request& req,httplib::Response& res){
        const u64 number=accepted.fetch_add(1)+1;
        if(limit && number>limit) { res.status=503; return; }
        const auto answer=handle(req.method,req.path,req.body);
        res.status=answer.index()==0?200:400;
        res.set_content(answer.index()==0?std::get<0>(answer):std::get<1>(answer),"text/plain; charset=utf-8");
        if(limit && number==limit) server.stop();
    };
    server.Get("/.*",route);
    server.Post("/.*",route);
    server.Put("/.*",route);
    server.Patch("/.*",route);
    server.Delete("/.*",route);
    if(!server.listen(address,int(port))) return failure<u64>("Cannot bind or listen on "+address);
    const u64 total=accepted.load();
    return success(limit && total>limit?limit:total);
}
static Outcome<u64> lib_http_serve(u64 port,u64 limit,Endpoint handle) {
    return lib_http_serve_on("127.0.0.1",port,limit,handle);
}
