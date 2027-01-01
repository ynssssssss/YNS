#ifdef _WIN32
#include <winsock2.h>
#include <windows.h>
#include <winsqlite/winsqlite3.h>
#pragma comment(lib,"winsqlite3.lib")
#else
#include <sqlite3.h>
#endif
#include <memory>
using Rows=std::vector<std::vector<str>>;
static Outcome<Rows> lib_sqlite_query(const str& file,const str& sql,const std::vector<str>& params){
    sqlite3* db=nullptr;
    int rc=sqlite3_open(file.c_str(),&db);
    std::unique_ptr<sqlite3,decltype(&sqlite3_close)> connection(db,sqlite3_close);
    if(rc!=SQLITE_OK) return failure<Rows>(db?sqlite3_errmsg(db):"Open failed");
    sqlite3_stmt* query=nullptr;
    rc=sqlite3_prepare_v2(db,sql.c_str(),-1,&query,nullptr);
    std::unique_ptr<sqlite3_stmt,decltype(&sqlite3_finalize)> statement(query,sqlite3_finalize);
    if(rc!=SQLITE_OK||!query) return failure<Rows>(sqlite3_errmsg(db));
    if(params.size()!=size_t(sqlite3_bind_parameter_count(query))) return failure<Rows>("Incorrect SQL parameter count");
    for(size_t i=0;i<params.size();i++){
        if(sqlite3_bind_text(query,int(i+1),params[i].data(),int(params[i].size()),SQLITE_TRANSIENT)!=SQLITE_OK)
            return failure<Rows>(sqlite3_errmsg(db));
    }
    Rows rows;
    while((rc=sqlite3_step(query))==SQLITE_ROW){
        std::vector<str> row;
        for(int i=0;i<sqlite3_column_count(query);i++){
            auto text=sqlite3_column_text(query,i);
            row.emplace_back(text?reinterpret_cast<const char*>(text):"",sqlite3_column_bytes(query,i));
        }
        rows.push_back(std::move(row));
    }
    if(rc!=SQLITE_DONE) return failure<Rows>(sqlite3_errmsg(db));
    return success(std::move(rows));
}
