#include "internal.h"
#include <atomic>
#include <mutex>
#include <condition_variable>
#include <thread>
#include <chrono>
#include <vector>
#include <string>
#include <algorithm>
#include <cstring>
#include <fstream>
#include <filesystem>
#include <new>
using namespace std::chrono_literals;
namespace {
struct Channel { unsigned char buf[65536]; size_t head=0,used=0; };
struct File { std::string name; std::vector<unsigned char> owned; const unsigned char *ref=nullptr; size_t size=0; };
struct Runtime {
 std::mutex lock; std::condition_variable cv; Channel command,response; std::thread worker;
 std::atomic<bool> cancelled{false},poisoned{false},claimed{false}; bool done=false,failed=false;
 std::vector<File> files;
};
// Intentionally process-lifetime: a timed-out native worker must never see freed transport memory.
Runtime &rt(){static Runtime *p=new Runtime;return *p;}
thread_local bool core_thread=false;
std::string normal(const char *p){std::string s=p?p:"";for(auto &c:s){if(c=='\\')c='/';if(c>='A'&&c<='Z')c=(char)(c+32);}return s;}
#ifdef _MSC_VER
int guarded_core(){__try{return ue_core_run();}__except(EXCEPTION_EXECUTE_HANDLER){ue_poison();return -1;}}
#else
int guarded_core(){return ue_core_run();}
#endif
void run(){core_thread=true;int rc=guarded_core();if(!rt().poisoned.load())ue_core_cleanup();{std::lock_guard<std::mutex> l(rt().lock);rt().done=true;rt().failed=rc!=0&&!rt().cancelled.load();}rt().cv.notify_all();}
ssize_t transfer(void *v,void *p,size_t n,bool write){auto &r=rt();auto *c=static_cast<Channel*>(v);if(!c||n>sizeof c->buf)return -1;std::unique_lock<std::mutex> l(r.lock);auto pred=[&]{return r.cancelled.load()||r.done||(write?sizeof c->buf-c->used>=n:c->used>=n);};if(core_thread)r.cv.wait(l,pred);else if(!r.cv.wait_for(l,10s,pred)){r.cancelled=true;l.unlock();r.cv.notify_all();return -1;}if(r.cancelled.load()||r.done)return -1;size_t at=write?(c->head+c->used)%sizeof c->buf:c->head;size_t first=std::min(n,sizeof c->buf-at);auto *b=static_cast<unsigned char*>(p);if(write){memcpy(c->buf+at,b,first);memcpy(c->buf,b+first,n-first);c->used+=n;}else{memcpy(b,c->buf+at,first);memcpy(b+first,c->buf,n-first);c->head=(c->head+n)%sizeof c->buf;c->used-=n;}l.unlock();r.cv.notify_all();return (ssize_t)n;}
}
extern "C" int ue_claim(){auto &r=rt();bool expected=false;return !r.poisoned.load()&&r.claimed.compare_exchange_strong(expected,true);}
extern "C" void ue_release(){rt().claimed=false;}
extern "C" int ue_poisoned(){return rt().poisoned.load();}
extern "C" void ue_poison(){rt().poisoned=true;}
extern "C" int ue_start_worker(){auto &r=rt();try{std::lock_guard<std::mutex> l(r.lock);if(r.poisoned||r.worker.joinable())return -1;r.command=Channel{};r.response=Channel{};r.done=r.failed=false;r.cancelled=false;r.worker=std::thread(run);return 0;}catch(...){return -1;}}
extern "C" void ue_fail_session(){rt().cancelled=true;rt().cv.notify_all();}
extern "C" void ue_close_worker(){auto &r=rt();ue_fail_session();if(!r.worker.joinable())return;{std::unique_lock<std::mutex> l(r.lock);if(!r.cv.wait_for(l,10s,[&]{return r.done;})){r.poisoned=true;r.worker.detach();return;}}r.worker.join();}
extern "C" int ue_worker_failed(){std::lock_guard<std::mutex> l(rt().lock);return rt().done||rt().cancelled.load();}
extern "C" int ue_cancelled(){return rt().cancelled.load();}
extern "C" void *uade_ipc_set_input(const char *s){return !strcmp(s,"command")?&rt().command:!strcmp(s,"response")?&rt().response:nullptr;}
extern "C" void *uade_ipc_set_output(const char *s){return uade_ipc_set_input(s);}
extern "C" ssize_t uade_ipc_read(void *f,const void *b,size_t n){return transfer(f,const_cast<void*>(b),n,false);}
extern "C" ssize_t uade_ipc_write(void *f,const void *b,size_t n){return transfer(f,const_cast<void*>(b),n,true);}
extern "C" int ue_add_file(const char *name,const void *data,size_t n,int copy){try{auto &r=rt();std::lock_guard<std::mutex> l(r.lock);File f;f.name=normal(name);f.size=n;if(copy){auto p=static_cast<const unsigned char*>(data);f.owned.assign(p,p+n);}else f.ref=static_cast<const unsigned char*>(data);for(auto &x:r.files)if(x.name==f.name){x=std::move(f);return 0;}r.files.push_back(std::move(f));return 0;}catch(...){return -1;}}
extern "C" void ue_clear_files(){if(rt().poisoned)return;std::lock_guard<std::mutex> l(rt().lock);rt().files.clear();}
extern "C" const unsigned char *ue_find_file(const char *name,size_t *n){try{std::string k=normal(name);std::lock_guard<std::mutex> l(rt().lock);for(auto &f:rt().files)if(f.name==k){*n=f.size;return f.ref?f.ref:f.owned.data();}return nullptr;}catch(...){return nullptr;}}
extern "C" int ue_read_disk(const wchar_t *name,unsigned char **data,size_t *size){try{std::ifstream in(std::filesystem::path(name),std::ios::binary|std::ios::ate);if(!in)return -1;auto n=in.tellg();if(n<=0||n>64*1024*1024)return -1;*size=(size_t)n;*data=(unsigned char*)malloc(*size);if(!*data)return -1;in.seekg(0);if(!in.read((char*)*data,n)){free(*data);*data=nullptr;return -1;}return 0;}catch(...){return -1;}}
