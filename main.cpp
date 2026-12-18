#include "httplib.h"
#include "json.hpp"
#include "sqlite3.h"
#include "matcher.hpp"
#include <iostream>
using Json=nlohmann::json;
using namespace std;
const Matcher baseline({"加群","刷单","返利","福利"});
const Matcher candidate({"加群","刷单","返利","高额返利","免费领取","兼职日结"});
Json classify(const string& text, const Matcher& m){
    Json hits=Json::array();
    for(auto h:m.scan(text))
        hits.push_back({{"rule",m.words[h.rule]},{"byte",h.start}});
    return {{"state",hits.empty()?"approved":"pending"},{"hits",hits}};
}
struct Statement {
    sqlite3_stmt* stmt=nullptr;
    Statement(sqlite3* db,const char* sql,const string& id){
        if(sqlite3_prepare_v2(db,sql,-1,&stmt,nullptr)!=SQLITE_OK) throw runtime_error("prepare");
        sqlite3_bind_text(stmt,1,id.c_str(),-1,SQLITE_TRANSIENT);
    }
    ~Statement(){sqlite3_finalize(stmt);}
    Statement(const Statement&)=delete;
};
class History {
    sqlite3* db=nullptr;
    mutex lock;
public:
    explicit History(const char* path){
        if(sqlite3_open(path,&db) || sqlite3_exec(db,
            "CREATE TABLE IF NOT EXISTS events(id TEXT,rev INTEGER,data TEXT,PRIMARY KEY(id,rev))",
            nullptr,nullptr,nullptr)) throw runtime_error("database unavailable");
    }
    ~History(){sqlite3_close(db);}
    Json list(const string& id){
        Statement s(db,"SELECT data FROM events WHERE id=? ORDER BY rev",id);
        Json rows=Json::array();
        int rc;
        while((rc=sqlite3_step(s.stmt))==SQLITE_ROW)
            rows.push_back(Json::parse((const char*)sqlite3_column_text(s.stmt,0)));
        if(rc!=SQLITE_DONE) throw runtime_error("read");
        return rows;
    }
    // Append-only log: (id, rev) is unique even with multiple writers.
    pair<int,Json> handle(const string& id,const string& action,int rev,const string& body){
        lock_guard<mutex> guard(lock);
        if(action=="history") return {200,list(id)};
        Statement last(db,"SELECT data FROM events WHERE id=? ORDER BY rev DESC LIMIT 1",id);
        int rc=sqlite3_step(last.stmt);
        if(rc!=SQLITE_ROW && rc!=SQLITE_DONE) throw runtime_error("read");
        Json item=rc==SQLITE_ROW?Json::parse((const char*)sqlite3_column_text(last.stmt,0)):
            Json{{"revision",0},{"state","new"}};
        if(rev!=item["revision"]) return {409,{{"error","stale revision"}}};
        if(action=="submit"){
            if(body.empty()) return {400,{{"error","empty text"}}};
            item=classify(body,candidate);
            item["text"]=body;
        } else if(action=="appeal" && item["state"]=="rejected" && !body.empty()){
            item["state"]="pending";
        } else if((action=="approve"||action=="reject") && item["state"]=="pending"){
            item["state"]=action=="approve"?"approved":"rejected";
        } else return {409,{{"error","invalid transition"}}};
        item["revision"]=rev+1;
        item["action"]=action;
        item["reason"]=action=="submit"?"":body;
        Statement insert(db,"INSERT INTO events VALUES(?,?,?)",id);
        sqlite3_bind_int(insert.stmt,2,rev+1);
        auto data=item.dump();
        sqlite3_bind_text(insert.stmt,3,data.c_str(),-1,SQLITE_TRANSIENT);
        rc=sqlite3_step(insert.stmt);
        if(rc==SQLITE_CONSTRAINT) return {409,{{"error","duplicate revision"}}};
        if(rc!=SQLITE_DONE) throw runtime_error("write");
        return {201,item};
    }
};
void reply(httplib::Response& res,int status,const Json& json){
    res.status=status;
    res.set_content(json.dump(),"application/json; charset=utf-8");
}
int main(int argc,char** argv){
    History log(argc>1?argv[1]:"guard.db");
    httplib::Server api;
    // Idle HTTP/1.1 connections occupy blocking workers. Reserve space for
    // a 16-request review burst and release idle workers promptly.
    api.new_task_queue = [] { return new httplib::ThreadPool(24); };
    api.set_keep_alive_timeout(1);
    api.set_payload_max_length(8192);
    api.Get("/health",[](auto&,auto& res){reply(res,200,{{"ok",true}});});
    api.Post("/scan/(v1|v2)",[](auto& req,auto& res){
        if(req.body.empty()) return reply(res,400,{{"error","empty text"}});
        Json result=classify(req.body,req.matches[1]=="v1"?baseline:candidate);
        res.set_header("X-State",result["state"].get<string>());
        reply(res,200,result);
    });
    api.Post("/notes/([A-Za-z0-9_-]{1,64})/([0-9]{1,8})/(submit|approve|reject|appeal)",
        [&](auto& req,auto& res){
            auto [code,data]=log.handle(req.matches[1],req.matches[3],stoi(req.matches[2]),req.body);
            reply(res,code,data);
        });
    api.Get("/notes/([A-Za-z0-9_-]{1,64})/history",[&](auto& req,auto& res){
        reply(res,200,log.handle(req.matches[1],"history",0,"").second);
    });
    cout<<"ContentGuard http://127.0.0.1:18781"<<endl;
    return api.listen("127.0.0.1",18781)?0:1;
}
