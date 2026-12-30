#pragma once
// Included after Item and the platform headers. Only the ordinary window creates a task.
enum MenuCommand {Inspect=1,ShowInFolder,CopyName,Trash,Erase};
struct Target {
    Item item;
    Path root;
    B device,source;
    bool writable=false;
};
// `modified` is the time of the last write. The time of the last change of attributes is of no use here:
// the system and antivirus programs move it on their own, without touching the content.
struct Stamp{
    B modified=0,links=0,logical=0;
    B files=0,folders=0,redirects=0;
    B allocation=0,reclaim=0,external=0;
    bool known=true;
    bool operator==(const Stamp&) const=default;
};
// Why a check or an operation was refused. Shown to the user as one short line.
enum Refusal {NoReason,Gone,Protected,NoRights,CloudInside,VolumeInside,Locked,BadName,InUse};
enum ActionState {Checking,Confirm,Working,Finished,Stale,Failed,Unavailable,Updating};
struct FileAction {
    Target target;
    bool permanent=false;
    Stamp before{};
    string destination;
    B occupied=0,available=0;
    std::atomic<bool> cancelled{false};
    std::atomic<int> state{Checking};
    // Written by the worker before it publishes the state.
    mutable Refusal reason=NoReason;
    mutable std::atomic<U> seen{0};
    explicit FileAction(Target t,bool erase):target(std::move(t)),permanent(erase){}
    string explanation()const{
        string s=target.item.label+"\n\n";
        if(target.item.kind==2)s+=T.link_only;
        else if(target.item.kind==1&&!permanent){
            return s+T.whole_folder+" · "+bytes(target.item.size)+"\n\n"+say(T.frees_now,{{"size",bytes(0)}})+"\n"+T.space_later;
        }
        else if(target.item.kind==1){
            s+=say(T.folder_counts,{{"files",num(before.files)},{"folders",num(before.folders)}});
            if(before.redirects)s+="\n"+say(T.links_inside,{{"n",num(before.redirects)}});
        }
        else if(before.links>1)s+=say(T.one_file_names,{{"n",num(U(before.links))}});
        else if(target.item.kind==0&&target.item.extra==1)s+=T.clone_note;
        else s+=string(T.file)+" · "+bytes(before.known?before.allocation:target.item.size);
        if(target.item.kind==1&&before.external)
            s+="\n"+say(T.names_outside,{{"n",num(before.external)}});
        if(before.links>1&&(target.item.kind==0||target.item.kind==8))
            s+="\n"+say(T.file_stays,{{"size",bytes(0)}});
        else if(target.item.kind!=2){
            if(!permanent)s+="\n\n"+say(T.frees_now,{{"size",bytes(0)}});
            if(!before.known||(target.item.kind==1&&before.reclaim<before.allocation))
                s+=string("\n")+(permanent?T.frees_unknown:T.later_unknown);
            else if(before.reclaim)
                s+="\n"+say(permanent?T.frees_about:T.later_about,{{"size",bytes(before.reclaim)}});
            else if(before.allocation)s+=string("\n")+T.shared_stays;
            else if(permanent)s+="\n"+say(T.frees,{{"size",bytes(0)}});
        }
        if(permanent)s+=string("\n\n")+T.no_undo;
        return s;
    }
    string refusal()const{
        switch(reason){
        case Protected:return T.refuse_protected;
        case NoRights:return T.refuse_rights;
        case CloudInside:return T.refuse_cloud;
        case VolumeInside:return T.refuse_volume;
        case Locked:return T.refuse_locked;
        case BadName:return T.refuse_name;
        case InUse:return T.refuse_busy;
        case Gone:return T.refuse_gone;
        default:return T.refuse_other;
        }
    }
};
inline bool concrete(U kind){return kind==0||kind==1||kind==2||kind==8;}
inline bool validPathText(const string& s){
    return !s.empty()&&s.find("\xef\xbf\xbd")==string::npos&&s.find_first_of("\r\n\t")==string::npos;
}
inline bool verifyContents(const FileAction&,Stamp&);
inline bool unchanged(const FileAction&,Stamp&);
#ifdef _WIN32
inline Path wide(const string& s){
    int n=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,s.data(),int(s.size()),nullptr,0);
    Path p(n,0);if(n)MultiByteToWideChar(CP_UTF8,0,s.data(),int(s.size()),p.data(),n);return p;
}
inline bool localJunction(HANDLE h){
    alignas(8) BYTE data[MAXIMUM_REPARSE_DATA_BUFFER_SIZE]{};
    DWORD used=0;
    if(!DeviceIoControl(h,FSCTL_GET_REPARSE_POINT,nullptr,0,data,sizeof(data),&used,nullptr)||used<16)return false;
    WORD offset=0,len=0;
    memcpy(&offset,data+8,2);memcpy(&len,data+10,2);
    if(16u+offset+len>used||len%2||offset%2)return false;
    Path dest(reinterpret_cast<const wchar_t*>(data+16+offset),len/2);
    return dest.size()>7&&dest.starts_with(L"\\??\\")&&dest[5]==L':'&&dest[6]==reader::sep;
}
// Symbolic links and local junctions are removed as entries. A mounted volume is not.
inline bool removableLink(const Path& path,DWORD tag){
    if(tag==IO_REPARSE_TAG_SYMLINK)return true;
    if(tag!=IO_REPARSE_TAG_MOUNT_POINT)return false;
    reader::FileHandle f(path);
    return f.h!=INVALID_HANDLE_VALUE&&localJunction(f.h);
}
inline bool inspect(const Target& t,Stamp& stamp){
    auto p=wide(t.item.label);
    if(p.size()<4||p[1]!=':'||p[2]!=reader::sep||p.find_first_of(L":/",2)!=Path::npos||
       p.back()==L'.'||p.back()==L' '||p.find(L".\\")!=Path::npos||p.find(L" \\")!=Path::npos||!t.writable)return false;
    auto drive=GetDriveTypeW(p.substr(0,3).c_str());
    if(drive!=DRIVE_FIXED&&drive!=DRIVE_REMOVABLE)return false;
    reader::Identity src;
    if(!reader::identify(t.root,src)||src.volume!=t.device||src.file!=t.source)return false;
    auto full=L"\\\\?\\"+p;
    auto parent=full.substr(0,full.find_last_of(L'\\')+1);
    if(reader::eligible(parent,0,0,true))return false;
    reader::FileHandle f(full);
    FILE_ID_INFO key{};FILE_BASIC_INFO attrs{};FILE_STANDARD_INFO st{};BY_HANDLE_FILE_INFORMATION data{};
    if(f.h==INVALID_HANDLE_VALUE||!GetFileInformationByHandle(f.h,&data)||data.dwVolumeSerialNumber!=t.device||
       !GetFileInformationByHandleEx(f.h,FileIdInfo,&key,sizeof(key))||
       !GetFileInformationByHandleEx(f.h,FileBasicInfo,&attrs,sizeof(attrs))||
       !GetFileInformationByHandleEx(f.h,FileStandardInfo,&st,sizeof(st))||st.DeletePending)return false;
    B id[2];memcpy(id,key.FileId.Identifier,16);
    if(t.item.lo!=id[0]||t.item.hi!=id[1])return false;
    DWORD flags=attrs.FileAttributes;
    if(flags&(FILE_ATTRIBUTE_SYSTEM|FILE_ATTRIBUTE_OFFLINE|0x40000|0x400000))return false;
    if(t.item.kind==2){
        FILE_ATTRIBUTE_TAG_INFO tag{};
        if(!GetFileInformationByHandleEx(f.h,FileAttributeTagInfo,&tag,sizeof(tag))||
           (tag.ReparseTag!=IO_REPARSE_TAG_SYMLINK&&
             !(tag.ReparseTag==IO_REPARSE_TAG_MOUNT_POINT&&localJunction(f.h))))return false;
    }else if((flags&FILE_ATTRIBUTE_REPARSE_POINT)||bool(st.Directory)!=(t.item.kind==1))return false;
    stamp={B(attrs.LastWriteTime.QuadPart),st.NumberOfLinks,B(st.EndOfFile.QuadPart)};
    return true;
}
struct DeleteGuard final : Microsoft::WRL::RuntimeClass<Microsoft::WRL::RuntimeClassFlags<Microsoft::WRL::ClassicCom>,IFileOperationProgressSink>{
    const FileAction* job=nullptr;
    bool completed=false,failed=false;
    HRESULT error=S_OK;
    ComPtr<IShellItem> recycled;
    HRESULT STDMETHODCALLTYPE PreDeleteItem(DWORD flags,IShellItem* item)override{
        if(!job||!item||bool(flags&TSF_DELETE_RECYCLE_IF_POSSIBLE)==job->permanent)return E_ABORT;
        PWSTR path=nullptr;
        if(FAILED(item->GetDisplayName(SIGDN_FILESYSPATH,&path)))return E_ABORT;
        Path actual(path);CoTaskMemFree(path);
        // The shell reports every nested entry of a permanent deletion and does not follow links.
        const auto chosen=wide(job->target.item.label);
        if(chosen!=actual)
            return job->permanent&&job->target.item.kind==1&&actual.starts_with(chosen+reader::sep)?S_OK:E_ABORT;
        Stamp now;
        return unchanged(*job,now)?S_OK:E_ABORT;
    }
    HRESULT STDMETHODCALLTYPE PostDeleteItem(DWORD,IShellItem*,HRESULT hr,IShellItem* bin)override{
        if(SUCCEEDED(hr)&&bin)recycled=bin;
        if(FAILED(hr)){failed=true;error=hr;}
        completed=!failed&&(job->permanent||bin!=nullptr);return S_OK;
    }
#define OK(name,params) HRESULT STDMETHODCALLTYPE name params override {return S_OK;}
    OK(StartOperations,()) OK(FinishOperations,(HRESULT))
    OK(PreRenameItem,(DWORD,IShellItem*,LPCWSTR))
    OK(PostRenameItem,(DWORD,IShellItem*,LPCWSTR,HRESULT,IShellItem*))
    OK(PreMoveItem,(DWORD,IShellItem*,IShellItem*,LPCWSTR))
    OK(PostMoveItem,(DWORD,IShellItem*,IShellItem*,LPCWSTR,HRESULT,IShellItem*))
    OK(PreCopyItem,(DWORD,IShellItem*,IShellItem*,LPCWSTR))
    OK(PostCopyItem,(DWORD,IShellItem*,IShellItem*,LPCWSTR,HRESULT,IShellItem*))
    OK(PreNewItem,(DWORD,IShellItem*,LPCWSTR))
    OK(PostNewItem,(DWORD,IShellItem*,LPCWSTR,LPCWSTR,DWORD,HRESULT,IShellItem*))
    OK(UpdateProgress,(UINT,UINT)) OK(ResetTimer,()) OK(PauseTimer,()) OK(ResumeTimer,())
#undef OK
};
inline int attempt(const FileAction& task,ComPtr<IShellItem>* destination,Path* recycledPath){
    auto p=wide(task.target.item.label);
    if(FAILED(CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED)))return Failed;
    struct Cleanup{~Cleanup(){CoUninitialize();}} cleanup;
    ComPtr<IFileOperation> op;ComPtr<IShellItem> item;
    if(FAILED(CoCreateInstance(CLSID_FileOperation,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&op)))||
       FAILED(SHCreateItemFromParsingName(p.c_str(),nullptr,IID_PPV_ARGS(&item))))return Failed;
    DWORD flags=FOF_SILENT|FOF_NOERRORUI|FOFX_EARLYFAILURE|FOF_NOCONFIRMATION;
    if(!task.permanent)flags|=FOFX_RECYCLEONDELETE|FOF_ALLOWUNDO|FOF_WANTNUKEWARNING;
    auto guard=Microsoft::WRL::Make<DeleteGuard>();
    if(!guard)return Failed;
    guard->job=&task;
    if(FAILED(op->SetOperationFlags(flags))||FAILED(op->DeleteItem(item.Get(),guard.Get())))return Failed;
    Stamp now;
    if(!unchanged(task,now)){task.reason=Gone;return Stale;}
    BOOL aborted=TRUE;
    if(FAILED(op->PerformOperations())||FAILED(op->GetAnyOperationsAborted(&aborted))||aborted||!guard->completed){
        auto e=guard->error;
        if(e==COPYENGINE_E_SHARING_VIOLATION_SRC||e==COPYENGINE_E_SHARING_VIOLATION_DEST)task.reason=InUse;
        else if(e==COPYENGINE_E_ACCESS_DENIED_SRC||e==COPYENGINE_E_ACCESS_DENIED_DEST||e==E_ACCESSDENIED)task.reason=NoRights;
        return Failed;
    }
    if(destination)*destination=guard->recycled;
    if(recycledPath&&!task.permanent){
        PWSTR saved=nullptr;
        if(!guard->recycled||FAILED(guard->recycled->GetDisplayName(SIGDN_FILESYSPATH,&saved)))return Failed;
        *recycledPath=saved;CoTaskMemFree(saved);
        reader::FileHandle moved(*recycledPath);
        FILE_ID_INFO id{};
        if(!GetFileInformationByHandleEx(moved.h,FileIdInfo,&id,sizeof(id)))return Failed;
        B key[2];memcpy(key,id.FileId.Identifier,16);
        if(key[0]!=task.target.item.lo||key[1]!=task.target.item.hi)return Failed;
    }
    return GetFileAttributesW(p.c_str())==INVALID_FILE_ATTRIBUTES&&GetLastError()==ERROR_FILE_NOT_FOUND?Finished:Failed;
}
// Windows Server 2025 refuses to move a folder with a read-only file inside to the bin and accepts
// the same request a moment later. An antivirus may also hold a new file for a short time.
// Moving to the bin is a single step that checks the entry again, so it is safe to repeat.
inline int perform(const FileAction& task,ComPtr<IShellItem>* destination=nullptr,Path* recycledPath=nullptr){
    int state=attempt(task,destination,recycledPath);
    if(state==Failed&&!task.permanent&&(task.reason==NoRights||task.reason==InUse)){
        Sleep(500);
        task.reason=NoReason;
        state=attempt(task,destination,recycledPath);
    }
    return state;
}
#else
inline bool inspect(const Target& t,Stamp& stamp){
    const auto& p=t.item.label;
    if(!t.writable||p.size()<2||p.front()!='/'||p.find("/Library/CloudStorage/")!=string::npos||
       p.find("/Library/Mobile Documents/")!=string::npos)return false;
    reader::Identity src;
    if(!reader::identify(t.root,src)||src.volume!=t.device||src.file!=t.source)return false;
    if(reader::eligible(p.substr(0,p.rfind('/')+1),0,0,true))return false;
    struct stat st{};struct statfs fs{};
    if(lstat(p.c_str(),&st)||B(st.st_dev)!=t.device||st.st_ino!=t.item.lo||t.item.hi||
       (st.st_flags&(SF_DATALESS|SF_FIRMLINK|SF_IMMUTABLE|UF_IMMUTABLE))||
       statfs(p.substr(0,p.rfind('/')+1).c_str(),&fs)||!(fs.f_flags&MNT_LOCAL)||
       (fs.f_flags&MNT_RDONLY))return false;
    if(t.item.kind==2?!S_ISLNK(st.st_mode):t.item.kind==1?!S_ISDIR(st.st_mode):!S_ISREG(st.st_mode))return false;
    stamp={B(st.st_mtimespec.tv_sec)*1000000000+st.st_mtimespec.tv_nsec,st.st_nlink,B(st.st_size)};
    return true;
}
inline int perform(const FileAction& task,Path* destination=nullptr){
    @autoreleasepool{
        auto& e=task.target.item;
        NSURL* url=[NSURL fileURLWithFileSystemRepresentation:e.label.c_str() isDirectory:e.kind==1 relativeToURL:nil];
        Stamp now;
        if(!url||!unchanged(task,now)){task.reason=Gone;return Stale;}
        NSFileManager* manager=NSFileManager.defaultManager;
        NSError* error=nil;
        NSURL* moved=nil;
        BOOL ok=task.permanent?[manager removeItemAtURL:url error:&error]:
            [manager trashItemAtURL:url resultingItemURL:&moved error:&error];
        struct stat check{};
        if(!ok&&(error.code==NSFileWriteNoPermissionError||error.code==NSFileReadNoPermissionError))task.reason=NoRights;
        if(!ok||!lstat(e.label.c_str(),&check)||errno!=ENOENT)return Failed;
        if(!task.permanent&&(!moved||lstat(moved.fileSystemRepresentation,&check)||
           check.st_ino!=e.lo||B(check.st_dev)!=task.target.device))return Failed;
        if(destination&&moved)*destination=moved.fileSystemRepresentation;
        return Finished;
    }
}
#endif
// Restrict extra metadata queries to the selection being confirmed.
// Retain only multiply linked IDs, including links outside the selection.
struct ReleaseEstimate {
    Stamp& out;
    B volume;
    struct Key{B lo,hi;bool operator==(const Key&)const=default;};
    struct Hash{size_t operator()(Key k)const{return size_t(k.lo^(k.hi*0x9e3779b9));}};
    struct Share{B links,seen,allocated,value;};
    std::unordered_map<Key,Share,Hash> names;
    explicit ReleaseEstimate(Stamp& s,B v):out(s),volume(v){}
    void add(const Path& p,B lo,B hi,B links,B length){
        if(!out.known)return;
#ifdef _WIN32
        (void)length;
        U actual=0;
        auto d=reader::describe(p,volume,lo,hi,&actual);
        if(!actual||(links&&actual!=links)){out.known=false;return;}
        links=actual;
        B value=d.allocated;
#else
        auto d=reader::describe(p,volume,lo,hi);
        B value=d.extra;
        // The private-size attribute describes the data fork only.
        if(length!=d.length||value>d.allocated){out.known=false;return;}
#endif
        if(d.code||!links){out.known=false;return;}
        if(links>1){
            if(names.size()>=65536){out.known=false;return;}
            auto [it,fresh]=names.try_emplace(Key{lo,hi},Share{links,0,d.allocated,value});
            auto& n=it->second;
            if(n.links!=links||n.allocated!=d.allocated||n.value!=value||++n.seen>links){out.known=false;return;}
            if(fresh)++out.external;
            if(n.seen<links)return;
            --out.external;
        }
        if(out.allocation>UINT64_MAX-d.allocated){out.known=false;return;}
        out.allocation+=d.allocated;out.reclaim+=value;
    }
};
// The entry is still the one the user confirmed. A folder may keep changing inside:
// the confirmation covers all of its content, so only its identity matters.
inline bool unchanged(const FileAction& task,Stamp& now){
    if(!inspect(task.target,now))return false;
    if(task.target.item.kind==1)return true;
    auto& was=task.before;
    return now.modified==was.modified&&now.links==was.links&&now.logical==was.logical;
}
// Folders the system or the profile cannot work without, together with every folder above them.
// Compared by identity, so another spelling of the same path is recognised too.
inline bool protectedFolder(const Target& t){
    std::vector<Path> keep;
#ifdef _WIN32
    const GUID* ids[]={&FOLDERID_Windows,&FOLDERID_ProgramFiles,&FOLDERID_ProgramFilesX86,&FOLDERID_ProgramData,
        &FOLDERID_Public,&FOLDERID_LocalAppData,&FOLDERID_LocalAppDataLow,&FOLDERID_RoamingAppData,&FOLDERID_Desktop,
        &FOLDERID_Documents,&FOLDERID_Downloads,&FOLDERID_Pictures,&FOLDERID_Music,&FOLDERID_Videos,&FOLDERID_SkyDrive};
    for(auto id:ids){
        PWSTR p=nullptr;
        if(SUCCEEDED(SHGetKnownFolderPath(*id,KF_FLAG_DONT_VERIFY,nullptr,&p))&&p[0]&&p[1]==L':')keep.push_back(L"\\\\?\\"+Path(p));
        CoTaskMemFree(p);
    }
    constexpr size_t top=7;
    const auto chosen=L"\\\\?\\"+wide(t.item.label);
#else
    keep={"/Applications","/Library","/System/Library","/usr/local","/private/var","/private/etc","/opt"};
    Path home=NSHomeDirectory().fileSystemRepresentation;
    for(auto name:{"Library/Application Support","Library/Containers","Library/Group Containers","Library/Preferences",
                   "Library/Caches","Library/Keychains","Library/CloudStorage","Library/Mobile Documents",
                   "Desktop","Documents","Downloads","Pictures","Music","Movies"})keep.push_back(home+"/"+name);
    constexpr size_t top=1;
    const auto& chosen=t.item.label;
#endif
    reader::Identity own;
    if(!reader::identify(chosen,own))return false;
    for(auto p:keep){
        while(p.size()>top){
            reader::Identity id;
            if(reader::identify(p,id)&&id==own)return true;
            auto cut=p.rfind(reader::sep);
            if(cut==Path::npos||cut<top)break;
            p.resize(cut);
        }
    }
#ifdef _WIN32
    // Nothing below the Windows folder is offered for deletion either.
    wchar_t windows[MAX_PATH]{};
    reader::Identity system;
    if(!GetSystemWindowsDirectoryW(windows,MAX_PATH)||!reader::identify(L"\\\\?\\"+Path(windows),system))return false;
    for(auto p=chosen;p.size()>top;){
        reader::Identity id;
        if(reader::identify(p,id)&&id==system)return true;
        auto cut=p.rfind(reader::sep);
        if(cut==Path::npos||cut<top)break;
        p.resize(cut);
    }
#endif
    return false;
}
// Runs once, before the confirmation. Moving a folder to the bin renames one entry and can be undone,
// so its content is not read. A permanent deletion reads all metadata to report what will be lost.
// Links are counted and never followed.
inline bool verifyContents(const FileAction& task,Stamp& result){
    const Target& t=task.target;
    auto refuse=[&](Refusal why){task.reason=why;return false;};
    if(t.item.kind==1&&protectedFolder(t))return refuse(Protected);
    if(!inspect(t,result)){
#ifdef _WIN32
        const DWORD flags=GetFileAttributesW((L"\\\\?\\"+wide(t.item.label)).c_str());
        if(flags!=INVALID_FILE_ATTRIBUTES){
            if(flags&(FILE_ATTRIBUTE_OFFLINE|0x40000|0x400000))return refuse(CloudInside);
            if(flags&FILE_ATTRIBUTE_SYSTEM)return refuse(Protected);
        }
#else
        struct stat st{};
        if(!lstat(t.item.label.c_str(),&st)){
            if(st.st_flags&SF_DATALESS)return refuse(CloudInside);
            if(st.st_flags&(SF_IMMUTABLE|UF_IMMUTABLE))return refuse(Locked);
        }
#endif
        return refuse(Gone);
    }
    if(t.item.kind==2)return true;
    if(t.item.kind==1&&!task.permanent)return true;
    ReleaseEstimate estimate(result,t.device);
#ifdef _WIN32
    reader::FileHandle root(t.root);
    FILE_ID_INFO volumeId{};
    if(root.h==INVALID_HANDLE_VALUE||!GetFileInformationByHandleEx(root.h,FileIdInfo,&volumeId,sizeof(volumeId)))result.known=false;
    else estimate.volume=volumeId.VolumeSerialNumber;
    Path selectedPath=L"\\\\?\\"+wide(t.item.label);
#else
    auto& selectedPath=t.item.label;
#endif
    if(t.item.kind!=1){
        estimate.add(selectedPath,t.item.lo,t.item.hi,result.links,result.logical);
        return true;
    }
    std::vector<Path> pending{selectedPath};
#ifdef _WIN32
    std::vector<B> buffer(8192);
#endif
    while(!pending.empty()){
        if(task.cancelled)return false;
        Path path=std::move(pending.back());pending.pop_back();
#ifdef _WIN32
        struct Dir{HANDLE h;~Dir(){if(h!=INVALID_HANDLE_VALUE)CloseHandle(h);}} dir{CreateFileW(path.c_str(),FILE_LIST_DIRECTORY,
            FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,nullptr,OPEN_EXISTING,
            FILE_FLAG_BACKUP_SEMANTICS|FILE_FLAG_OPEN_REPARSE_POINT|FILE_FLAG_OPEN_NO_RECALL,nullptr)};
        if(dir.h==INVALID_HANDLE_VALUE)return refuse(GetLastError()==ERROR_ACCESS_DENIED?NoRights:Gone);
        FILE_ATTRIBUTE_TAG_INFO own{};
        if(!GetFileInformationByHandleEx(dir.h,FileAttributeTagInfo,&own,sizeof(own))||
           (own.FileAttributes&FILE_ATTRIBUTE_REPARSE_POINT))return refuse(Gone);
        const DWORD size=DWORD(buffer.size()*8);
        for(bool first=true;;first=false){
            if(task.cancelled)return false;
            if(!GetFileInformationByHandleEx(dir.h,first?FileIdExtdDirectoryRestartInfo:FileIdExtdDirectoryInfo,buffer.data(),size)){
                auto code=GetLastError();
                if(code==ERROR_NO_MORE_FILES||code==ERROR_FILE_NOT_FOUND)break;
                return refuse(code==ERROR_ACCESS_DENIED?NoRights:Gone);
            }
            for(size_t at=0;;){
                constexpr size_t base=offsetof(FILE_ID_EXTD_DIR_INFO,FileName);
                if(at+base>size)return refuse(Gone);
                auto& e=*reinterpret_cast<const FILE_ID_EXTD_DIR_INFO*>(reinterpret_cast<const char*>(buffer.data())+at);
                if(at+base+e.FileNameLength>size)return refuse(Gone);
                Path name(e.FileName,e.FileNameLength/2);
                if(name!=L"."&&name!=L".."){
                    if(name.empty()||name.back()==L' '||name.back()==L'.')return refuse(BadName);
                    const DWORD flags=e.FileAttributes;
                    if(flags&(FILE_ATTRIBUTE_OFFLINE|0x40000|0x400000))return refuse(CloudInside);
                    Path child=path+reader::sep+name;
                    if(flags&FILE_ATTRIBUTE_REPARSE_POINT){
                        if((e.ReparsePointTag&0xffff0fff)==0x9000001a)return refuse(CloudInside);
                        if(!removableLink(child,e.ReparsePointTag))return refuse(VolumeInside);
                        ++result.redirects;
                    }else if(flags&FILE_ATTRIBUTE_DIRECTORY){++result.folders;pending.push_back(std::move(child));}
                    else{
                        B id[2];memcpy(id,e.FileId.Identifier,16);
                        ++result.files;++task.seen;
                        estimate.add(child,id[0],id[1],0,0);
                    }
                }
                if(!e.NextEntryOffset)break;
                at+=e.NextEntryOffset;
            }
        }
#else
        int fd=open(path.c_str(),O_RDONLY|O_CLOEXEC|O_DIRECTORY|O_NOFOLLOW);
        if(fd<0)return refuse(errno==EACCES||errno==EPERM?NoRights:Gone);
        DIR* dir=fdopendir(fd);
        if(!dir){close(fd);return refuse(Gone);}
        struct CloseDir{DIR* d;~CloseDir(){closedir(d);}} closer{dir};
        struct stat st{};
        if(fstat(fd,&st)||B(st.st_dev)!=t.device)return refuse(VolumeInside);
        for(;;){
            if(task.cancelled)return false;
            errno=0;
            auto entry=readdir(dir);
            if(!entry){if(errno)return refuse(Gone);break;}
            Path name=entry->d_name;
            if(name=="."||name=="..")continue;
            if(fstatat(fd,name.c_str(),&st,AT_SYMLINK_NOFOLLOW)){
                if(errno==ENOENT)continue;
                return refuse(NoRights);
            }
            if(B(st.st_dev)!=t.device||(st.st_flags&SF_FIRMLINK))return refuse(VolumeInside);
            if(st.st_flags&SF_DATALESS)return refuse(CloudInside);
            if(st.st_flags&(SF_IMMUTABLE|UF_IMMUTABLE))return refuse(Locked);
            if(S_ISDIR(st.st_mode)){
                if(path.ends_with("/Library")&&(name=="CloudStorage"||name=="Mobile Documents"))return refuse(CloudInside);
                ++result.folders;pending.push_back(path+reader::sep+name);
            }else if(S_ISREG(st.st_mode)){
                ++result.files;++task.seen;
                estimate.add(path+reader::sep+name,st.st_ino,0,st.st_nlink,B(st.st_size));
            }else if(S_ISLNK(st.st_mode))++result.redirects;
            // Sockets and pipes take no space and are removed like any other name.
            else ++result.files;
        }
#endif
    }
    Stamp current;
    return !task.cancelled&&(inspect(t,current)||refuse(Gone));
}
#ifdef _WIN32
inline int executeAction(FileAction& job,ComPtr<IShellItem>* moved=nullptr){
    Path destination;
    int status=perform(job,moved,&destination);
    if(status!=Finished)return status;
    int n=WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,destination.data(),int(destination.size()),nullptr,0,nullptr,nullptr);
    job.destination.resize(n);
    if(n)WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,destination.data(),int(destination.size()),job.destination.data(),n,nullptr,nullptr);
#else
inline int executeAction(FileAction& job){
    Path destination;
    int status=perform(job,&destination);
    if(status!=Finished)return status;
    job.destination=std::move(destination);
#endif
    reader::Identity now{};
    auto& t=job.target;
    if(!reader::identify(t.root,now)||now.volume!=t.device||now.file!=t.source)return Failed;
    B stats[5]{};
    reader::space(t.root,stats);
    job.occupied=stats[2];job.available=stats[3];
    return Finished;
}
inline void startCheck(const std::shared_ptr<FileAction>& job){
    std::thread([job]{
        auto& t=job->target;
        bool valid=t.writable&&concrete(t.item.kind)&&(t.item.lo||t.item.hi)&&validPathText(t.item.label);
        if(!valid)job->reason=BadName;
        job->state=valid&&verifyContents(*job,job->before)?Confirm:Unavailable;
    }).detach();
}
