#pragma once
#include "verify.hpp"
#ifndef _WIN32
#include <CoreServices/CoreServices.h>
#endif

namespace reader {
extern "C" void live_dirty(const void*,const void*,U,U);
static Path watchPath(const void* data,U n){
    Path s(n/sizeof(Path::value_type),0);
    if(!s.empty())memcpy(s.data(),data,s.size()*sizeof(Path::value_type));
    while(s.size()>1&&s.back()==sep
#ifdef _WIN32
        &&s.size()!=3
#endif
    )s.pop_back();
#ifdef _WIN32
    if(s.size()>=3&&s[1]==L':'&&s[2]==sep)s=L"\\\\?\\"+s;
#endif
    return s;
}

struct Subscription {
    const void* session;
    Path root;
    Subscription(const void* s,Path p):session(s),root(std::move(p)){}
    // Notifications ended. The map stays as it is until a manual refresh.
    void failed(){live_dirty(session,nullptr,0,3);}
    // Some notifications were dropped, so anything may have changed.
    void everything(){live_dirty(session,nullptr,0,1);}
    void changed(const Path& name){
        auto cut=name.rfind(sep);
        U n=cut==Path::npos?0:U(cut*sizeof(Path::value_type));
        live_dirty(session,name.data(),n,0);
    }
#ifdef _WIN32
    HANDLE dir=INVALID_HANDLE_VALUE,ready=nullptr,stop=nullptr;
    std::thread worker;
    OVERLAPPED op{};
    // The system keeps a buffer of the same size while a portion is handled here.
    alignas(8) char buf[262144];
    DWORD streamFlags=0x0200|0x0400|0x0800; // named stream create, size and write
    bool arm(){
        ResetEvent(ready);op={};op.hEvent=ready;
        return ReadDirectoryChangesW(dir,buf,sizeof(buf),TRUE,FILE_NOTIFY_CHANGE_FILE_NAME|
            FILE_NOTIFY_CHANGE_DIR_NAME|FILE_NOTIFY_CHANGE_SIZE|FILE_NOTIFY_CHANGE_LAST_WRITE|
            FILE_NOTIFY_CHANGE_ATTRIBUTES|FILE_NOTIFY_CHANGE_SECURITY|streamFlags,nullptr,&op,nullptr)!=0;
    }
    // Normal priority: the thread only copies names, and a late pickup overflows
    // the system buffer, which costs a read of the whole source.
    void run(){
        HANDLE signals[]={stop,ready};
        while(WaitForMultipleObjects(2,signals,FALSE,INFINITE)==WAIT_OBJECT_0+1){
            DWORD len=0;
            if(!GetOverlappedResult(dir,&op,&len,FALSE)){
                if(GetLastError()!=ERROR_NOTIFY_ENUM_DIR){failed();return;}
                len=0;
            }
            // An empty or damaged portion means the buffer overflowed.
            bool whole=len&&len<=sizeof(buf);
            for(DWORD offset=0;whole;){
                constexpr size_t base=offsetof(FILE_NOTIFY_INFORMATION,FileName);
                if(offset+base>len){whole=false;break;}
                auto& e=*reinterpret_cast<const FILE_NOTIFY_INFORMATION*>(buf+offset);
                if(e.FileNameLength%2||offset+base+e.FileNameLength>len){whole=false;break;}
                changed(Path(e.FileName,e.FileNameLength/2));
                if(!e.NextEntryOffset)break;
                if(e.NextEntryOffset<base||e.NextEntryOffset>len-offset){whole=false;break;}
                offset+=e.NextEntryOffset;
            }
            if(!whole)everything();
            if(!arm()){failed();return;}
        }
        CancelIoEx(dir,&op);DWORD ignored;
        GetOverlappedResult(dir,&op,&ignored,TRUE);
    }
    bool start(){
        if(root.size()<7||root[5]!=L':'||GetDriveTypeW(root.substr(4,3).c_str())!=DRIVE_FIXED||
           eligible(root,0,0,true))return false;
        dir=CreateFileW(root.c_str(),FILE_LIST_DIRECTORY,FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,
            nullptr,OPEN_EXISTING,FILE_FLAG_OVERLAPPED|FILE_FLAG_BACKUP_SEMANTICS|
            FILE_FLAG_OPEN_REPARSE_POINT|FILE_FLAG_OPEN_NO_RECALL,nullptr);
        if(dir==INVALID_HANDLE_VALUE)return false;
        ready=CreateEventW(nullptr,TRUE,FALSE,nullptr);
        stop=CreateEventW(nullptr,TRUE,FALSE,nullptr);
        if(!ready||!stop)return false;
        if(!arm()){streamFlags=0;if(!arm())return false;}
        worker=std::thread([this]{run();});return true;
    }
    ~Subscription(){
        if(worker.joinable()){SetEvent(stop);worker.join();}
        if(dir!=INVALID_HANDLE_VALUE)CloseHandle(dir);
        if(ready)CloseHandle(ready);
        if(stop)CloseHandle(stop);
    }
#else
    FSEventStreamRef stream=nullptr;
    dispatch_queue_t queue=nullptr;
    static void events(ConstFSEventStreamRef,void* context,size_t count,void* raw,
                       const FSEventStreamEventFlags flags[],const FSEventStreamEventId[]){
        auto& self=*static_cast<Subscription*>(context);
        auto names=static_cast<char**>(raw);
        auto prefix=self.root=="/"?self.root:self.root+"/";
        for(size_t i=0;i<count;++i){
            if(flags[i]&kFSEventStreamEventFlagRootChanged){self.failed();return;}
            Path name(names[i]);
            while(name.size()>1&&name.back()=='/')name.pop_back();
            if(self.root==dataVolume&&name!=self.root&&!name.starts_with(prefix))name=self.root+name;
            // A disk attached or removed inside the source changes the folder it stands in.
            // Removal of the disk that holds the source ends the notifications.
            if(flags[i]&(kFSEventStreamEventFlagMount|kFSEventStreamEventFlagUnmount)){
                if(name.starts_with(prefix))self.changed(name.substr(prefix.size()));
                else if(flags[i]&kFSEventStreamEventFlagUnmount){self.failed();return;}
                continue;
            }
            // Dropped notifications name the folder to read again together with everything below it.
            if(flags[i]&(kFSEventStreamEventFlagMustScanSubDirs|kFSEventStreamEventFlagUserDropped|
               kFSEventStreamEventFlagKernelDropped|kFSEventStreamEventFlagEventIdsWrapped)){
                if((flags[i]&kFSEventStreamEventFlagEventIdsWrapped)||!name.starts_with(prefix))self.everything();
                else live_dirty(self.session,name.data()+prefix.size(),U(name.size()-prefix.size()),2);
                continue;
            }
            if(name==self.root)continue;
            if(name.starts_with(prefix))self.changed(name.substr(prefix.size()));
        }
    }
    bool start(){
        struct statfs fs{};
        if(root.starts_with("/Volumes/")||root.find("/Library/CloudStorage")!=Path::npos||
           root.find("/Library/Mobile Documents")!=Path::npos||eligible(root,0,0,true)||
           statfs(root.c_str(),&fs)||!(fs.f_flags&MNT_LOCAL))return false;
        @autoreleasepool{
            NSString* path=[NSFileManager.defaultManager stringWithFileSystemRepresentation:root.data() length:root.size()];
            if(!path)return false;
            FSEventStreamContext context{0,this,nullptr,nullptr,nullptr};
            stream=FSEventStreamCreate(nullptr,events,&context,(__bridge CFArrayRef)@[path],
                kFSEventStreamEventIdSinceNow,0.10,kFSEventStreamCreateFlagFileEvents|
                kFSEventStreamCreateFlagWatchRoot|kFSEventStreamCreateFlagNoDefer);
            if(!stream)return false;
            queue=dispatch_queue_create("diskeye.watch",dispatch_queue_attr_make_with_qos_class(
                DISPATCH_QUEUE_SERIAL,QOS_CLASS_UTILITY,0));
            FSEventStreamSetDispatchQueue(stream,queue);
            if(!FSEventStreamStart(stream)){
                FSEventStreamInvalidate(stream);FSEventStreamRelease(stream);stream=nullptr;return false;
            }
            return true;
        }
    }
    ~Subscription(){
        if(stream){
            FSEventStreamStop(stream);FSEventStreamInvalidate(stream);
            dispatch_sync(queue,^{});FSEventStreamRelease(stream);
        }
    }
#endif
};
extern "C" void* watch_begin(const void* session,const void* path,U n){
    auto w=std::make_unique<Subscription>(session,watchPath(path,n));
    return w->start()?w.release():nullptr;
}
extern "C" void watch_end(void* w){delete static_cast<Subscription*>(w);}

#ifdef _WIN32
// Recheck only previously discovered streams in a directory that changed.
extern "C" B watch_named(const void* data,U n,const void* rel,U m,B lo,B hi){
    auto root=watchPath(data,n);
    if(root.back()!=sep)root+=sep;
    Path suffix(m/sizeof(wchar_t),0);memcpy(suffix.data(),rel,m);
    if(suffix.find_first_of(L":/")!=Path::npos)return UINT64_MAX;
    auto path=root+suffix;
    if(eligible(path.substr(0,path.rfind(sep)+1),0,0,true))return UINT64_MAX;
    FileHandle h(root);FILE_ID_INFO info{};
    if(h.h==INVALID_HANDLE_VALUE||!GetFileInformationByHandleEx(h.h,FileIdInfo,&info,sizeof(info)))return UINT64_MAX;
    auto result=describe(path,info.VolumeSerialNumber,lo,hi);
    return result.code?UINT64_MAX:result.extra;
}
#endif

// Called on a single background worker. Read only the entries of this directory.
extern "C" U watch_list(const void* data,U n,const void* rel,U m,const B* key,B* stats,
                        void* context,void(*receive)(void*,const void*,U)){
#ifdef _WIN32
    SetThreadPriority(GetCurrentThread(),THREAD_PRIORITY_BELOW_NORMAL);
#else
    pthread_set_qos_class_self_np(QOS_CLASS_UTILITY,0);
#endif
    auto root=watchPath(data,n);
    Path path=root,above=root;
    if(m){
        Path suffix(m/sizeof(Path::value_type),0);memcpy(suffix.data(),rel,m);
        if(path.back()!=sep)path+=sep;
        path+=suffix;
        auto cut=path.rfind(sep);
        if(cut>=root.size())above=path.substr(0,cut);
    }
    // A portion reads many folders of one source within a fraction of a second. What was
    // checked for one of them holds for the next: the source is still the same folder, and
    // the folders on the way down are plain local folders. The folder itself is checked
    // through its open handle on every read.
    using Clock=std::chrono::steady_clock;
    static thread_local struct{Path root;Identity source{};Clock::time_point at{};std::unordered_set<Path> plain;} known;
    Identity source{key[0],key[1]};
    if(known.root!=root||known.source!=source||Clock::now()-known.at>=std::chrono::milliseconds(200)){
        Identity now{};
        if(!identify(root,now)||now!=source)return 2;
        known.root=root;known.source=source;known.at=Clock::now();known.plain.clear();
    }
    if(eligible(above,0,0,true,&known.plain))return 1;
    Queue q;std::vector<char> records;
    q.shallow=&records;q.retryId=0;q.shallowVolume=source.volume;
    q.expectedLo=key[2];
#ifdef _WIN32
    q.expectedHi=key[3];
#else
    q.expectedHi=source.volume;
    q.limited=key[4]!=0;
    q.wholeDisk=root=="/";
#endif
    Batch batch{q};
    Job j{path,0,{},{}};batch.read(j);batch.flush(j);
    if(q.rootError)return 1;
    if(!stats[0]){stats[0]=1;space(root,stats);}
    if(!records.empty())receive(context,records.data(),U(records.size()));
    return 0;
}
}
