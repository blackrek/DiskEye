#pragma once
// Included inside namespace live, after actions.hpp.
// User settings: the model, a text file with atomic replacement, and a check
// that a remembered path still leads to the same disk and folder.
enum StartMode:U {ShowDisks,SystemDisk,LastSource,FixedSource};
enum Theme:U {SystemTheme,LightTheme,DarkTheme};
struct Binding {
    Path path;
    B volume=0,lo=0,hi=0;
    bool network=false,verified=false;
    bool empty()const{return path.empty();}
    bool operator==(const Binding&)const=default;
};
struct Placement {
    int x=0,y=0,w=0,h=0;
    bool zoomed=false;
    bool valid()const{return w>=200&&h>=150&&w<=20000&&h<=20000&&std::abs(x)<=100000&&std::abs(y)<=100000;}
    bool operator==(const Placement&)const=default;
};
struct Prefs {
    string language; // The code of a language, or nothing for the language of the system.
    U theme=SystemTheme;
    U start=ShowDisks;
    // `otherUnits`: sizes are counted not as the file manager of the system counts them.
    bool low=false,refresh=true,otherUnits=false,connect=false;
    bool exact=false; // Counts of files in full, without K and M.
    Binding source;
    bool listHidden=false;
    int listWidth=0; // 0 follows the window width
    Placement window;
    bool operator==(const Prefs&)const=default;
};

// Paths are stored losslessly or not at all.
inline bool encodePath(const Path& path,string& out){
#ifdef _WIN32
    int n=WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,path.data(),int(path.size()),nullptr,0,nullptr,nullptr);
    if(n<=0)return false;
    string raw(n,0);
    WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,path.data(),int(path.size()),raw.data(),n,nullptr,nullptr);
#else
    const string& raw=path;
    if(raw.empty())return false;
#endif
    out.clear();
    for(unsigned char c:raw){
        if(c<32||c==127||c=='%'){char hex[4];std::snprintf(hex,sizeof(hex),"%%%02X",c);out+=hex;}
        else out+=char(c);
    }
    return true;
}
inline bool decodePath(const string& text,Path& out){
    string raw;
    auto digit=[](char c){return c>='0'&&c<='9'?c-'0':c>='A'&&c<='F'?c-'A'+10:-1;};
    for(size_t i=0;i<text.size();++i){
        if(text[i]!='%'){raw+=text[i];continue;}
        if(i+2>=text.size())return false;
        int a=digit(text[i+1]),b=digit(text[i+2]);
        if(a<0||b<0||a+b==0)return false;
        raw+=char(a*16+b);i+=2;
    }
#ifdef _WIN32
    out=wide(raw);
    return out.size()>=3&&(out[1]==L':'||out.starts_with(L"\\\\"));
#else
    out=raw;
    return out.starts_with('/');
#endif
}

enum LoadResult {NoFile,LoadedFile,DamagedFile,NewerFile};
inline string writePrefs(const Prefs& p){
    char line[256];
    string out="diskeye 1\n";
    string path;
    bool bound=p.start>=LastSource&&!p.source.empty()&&encodePath(p.source.path,path);
    std::snprintf(line,sizeof(line),"theme %u\nstart %u\nlow %d\nrefresh %d\nunits %d\nexact %d\nconnect %d\nlist %d %d\n",
        p.theme,p.start,int(p.low),int(p.refresh),int(p.otherUnits),int(p.exact),int(bound&&p.connect),int(p.listHidden),p.listWidth);
    out+=line;
    if(tongueCode(p.language))out+="language "+p.language+"\n";
    if(p.window.valid()){
        std::snprintf(line,sizeof(line),"window %d %d %d %d %d\n",p.window.x,p.window.y,p.window.w,p.window.h,int(p.window.zoomed));
        out+=line;
    }
    if(bound){
        std::snprintf(line,sizeof(line),"source %llu %llu %llu %d %d ",(unsigned long long)p.source.volume,
            (unsigned long long)p.source.lo,(unsigned long long)p.source.hi,int(p.source.network),int(p.source.verified));
        out+=line+path+"\n";
    }
    return out+"end\n";
}
// A damaged source never starts a scan. Newer formats are left untouched on disk.
inline LoadResult readPrefs(const string& text,Prefs& result){
    result={};
    Prefs p;
    if(!text.starts_with("diskeye "))return DamagedFile;
    size_t at=0;
    bool first=true,ended=false,sourceDamaged=false;
    while(at<text.size()&&!ended){
        auto stop=text.find('\n',at);
        if(stop==string::npos)return DamagedFile;
        string line=text.substr(at,stop-at);at=stop+1;
        auto cut=line.find(' ');
        string key=line.substr(0,cut),value=cut==string::npos?"":line.substr(cut+1);
        if(first){
            first=false;
            if(value.empty()||value.find_first_not_of("0123456789")!=string::npos)return DamagedFile;
            if(value!="1")return NewerFile;
            continue;
        }
        if(key=="end"){ended=true;break;}
        if(key=="language"){if(tongueCode(value))p.language=value;continue;}
        int used=0;
        if(key=="source"){
            unsigned long long volume=0,lo=0,hi=0;int network=0,verified=0;
#ifdef _WIN32
            int got=sscanf_s(value.c_str(),"%llu %llu %llu %d %d%n",&volume,&lo,&hi,&network,&verified,&used);
#else
            int got=std::sscanf(value.c_str(),"%llu %llu %llu %d %d%n",&volume,&lo,&hi,&network,&verified,&used);
#endif
            Binding b{{},volume,lo,hi,network==1,verified==1};
            if(got!=5||used+1>=int(value.size())||value[used]!=' '||(network|verified)>>1||
               !decodePath(value.substr(used+1),b.path))sourceDamaged=true;
            else p.source=std::move(b);
            continue;
        }
        int v[5]{};
#ifdef _WIN32
        int got=sscanf_s(value.c_str(),"%d %d %d %d %d",v,v+1,v+2,v+3,v+4);
#else
        int got=std::sscanf(value.c_str(),"%d %d %d %d %d",v,v+1,v+2,v+3,v+4);
#endif
        auto flag=[&](bool& target){if(got!=1||v[0]<0||v[0]>1)return false;target=v[0]==1;return true;};
        bool ok=true;
        if(key=="start"){ok=got==1&&v[0]>=0&&v[0]<=FixedSource;if(ok)p.start=U(v[0]);}
        else if(key=="theme"){ok=got==1&&v[0]>=0&&v[0]<=DarkTheme;if(ok)p.theme=U(v[0]);}
        else if(key=="low")ok=flag(p.low);
        else if(key=="refresh")ok=flag(p.refresh);
        else if(key=="units")ok=flag(p.otherUnits);
        else if(key=="exact")ok=flag(p.exact);
        else if(key=="connect")ok=flag(p.connect);
        else if(key=="list"){
            ok=got==2&&v[0]>=0&&v[0]<=1&&v[1]>=0&&v[1]<=20000;
            if(ok){p.listHidden=v[0]==1;p.listWidth=v[1];}
        }else if(key=="window"){
            Placement w{v[0],v[1],v[2],v[3],v[4]==1};
            if(got==5&&w.valid())p.window=w; // A bad frame only loses the frame.
        }
        if(!ok)return DamagedFile;
    }
    if(!ended)return DamagedFile;
    if(sourceDamaged){p.start=ShowDisks;p.source={};}
    if(p.start<LastSource)p.source={};
    if(p.start!=FixedSource||!p.source.network)p.connect=false;
    result=std::move(p);
    return sourceDamaged?DamagedFile:LoadedFile;
}

inline Path settingsFile(){
#ifdef _WIN32
    wchar_t custom[32768]{};
    if(auto n=GetEnvironmentVariableW(L"DISK_STUDY_SETTINGS",custom,32768);n&&n<32768)return custom;
    PWSTR base=nullptr;Path file;
    if(SUCCEEDED(SHGetKnownFolderPath(FOLDERID_LocalAppData,0,nullptr,&base)))file=Path(base)+L"\\DiskEye\\settings.txt";
    CoTaskMemFree(base);
    return file;
#else
    if(auto custom=std::getenv("DISK_STUDY_SETTINGS"))return custom;
    auto home=NSHomeDirectory().fileSystemRepresentation;
    return home?Path(home)+"/Library/Application Support/DiskEye/settings.txt":Path();
#endif
}
inline LoadResult readText(const Path& file,string& text){
    constexpr size_t limit=256*1024;
    text.clear();
    if(file.empty())return NoFile;
#ifdef _WIN32
    HANDLE h=CreateFileW(file.c_str(),GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,nullptr,OPEN_EXISTING,0,nullptr);
    if(h==INVALID_HANDLE_VALUE)return GetLastError()==ERROR_FILE_NOT_FOUND||GetLastError()==ERROR_PATH_NOT_FOUND?NoFile:DamagedFile;
    LARGE_INTEGER size{};DWORD got=0;
    bool ok=GetFileSizeEx(h,&size)&&size.QuadPart<=LONGLONG(limit);
    if(ok){text.resize(size_t(size.QuadPart));ok=ReadFile(h,text.data(),DWORD(text.size()),&got,nullptr)&&got==text.size();}
    CloseHandle(h);
#else
    int fd=open(file.c_str(),O_RDONLY|O_CLOEXEC);
    if(fd<0)return errno==ENOENT?NoFile:DamagedFile;
    struct stat st{};
    bool ok=!fstat(fd,&st)&&S_ISREG(st.st_mode)&&st.st_size<=off_t(limit);
    if(ok){text.resize(size_t(st.st_size));ok=::read(fd,text.data(),text.size())==ssize_t(text.size());}
    ::close(fd);
#endif
    return ok?LoadedFile:DamagedFile;
}
inline LoadResult loadFile(const Path& file,Prefs& p){
    string text;
    p={};
    auto result=readText(file,text);
    return result==LoadedFile?readPrefs(text,p):result;
}
// The languages of the folder `lang` beside the settings. The name of a file is the code of its language.
inline std::vector<Words> readTongues(const Path& settings){
    std::vector<Words> found;
    auto cut=settings.rfind(reader::sep);
    if(cut==Path::npos)return found;
    std::vector<string> names;
#ifdef _WIN32
    const Path folder=settings.substr(0,cut)+L"\\lang\\";
    WIN32_FIND_DATAW entry{};
    HANDLE h=FindFirstFileW((folder+L"*.txt").c_str(),&entry);
    if(h==INVALID_HANDLE_VALUE)return found;
    do{
        string name;
        for(auto p=entry.cFileName;*p;++p)name+=*p<128?char(*p):'?';
        names.push_back(std::move(name));
    }while(FindNextFileW(h,&entry));
    FindClose(h);
#else
    const Path folder=settings.substr(0,cut)+"/lang/";
    auto dir=opendir(folder.c_str());
    if(!dir)return found;
    while(auto entry=readdir(dir))names.push_back(entry->d_name);
    closedir(dir);
#endif
    std::sort(names.begin(),names.end());
    for(auto& name:names){
        if(found.size()==64)break;
        if(!name.ends_with(".txt"))continue;
        string code=name.substr(0,name.size()-4),text;
        if(tongueCode(code)&&readText(folder+Path(name.begin(),name.end()),text)==LoadedFile)found.push_back({code,packed(text)});
    }
    return found;
}
// The previous file stays whole until the new one is completely on disk.
inline bool replaceFile(const Path& file,const string& text){
    auto cut=file.rfind(reader::sep);
    if(cut==Path::npos||!cut)return false;
#ifdef _WIN32
    CreateDirectoryW(file.substr(0,cut).c_str(),nullptr);
    auto next=file+L"."+std::to_wstring(GetCurrentProcessId());
    HANDLE h=CreateFileW(next.c_str(),GENERIC_WRITE,0,nullptr,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,nullptr);
    if(h==INVALID_HANDLE_VALUE)return false;
    DWORD put=0;
    bool ok=WriteFile(h,text.data(),DWORD(text.size()),&put,nullptr)&&put==text.size()&&FlushFileBuffers(h);
    CloseHandle(h);
    ok=ok&&MoveFileExW(next.c_str(),file.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH);
    if(!ok)DeleteFileW(next.c_str());
#else
    mkdir(file.substr(0,cut).c_str(),0700);
    auto next=file+"."+std::to_string(getpid());
    int fd=open(next.c_str(),O_WRONLY|O_CREAT|O_TRUNC|O_NOFOLLOW|O_CLOEXEC,0600);
    if(fd<0)return false;
    bool ok=::write(fd,text.data(),text.size())==ssize_t(text.size())&&!fsync(fd);
    ok=!::close(fd)&&ok;
    ok=ok&&!rename(next.c_str(),file.c_str());
    if(!ok)unlink(next.c_str());
#endif
    return ok;
}

// File access runs on its own thread. A stuck profile folder never holds the window.
class Store {
    struct State {
        std::mutex gate;
        std::condition_variable wake;
        Path file;
        Prefs loaded;
        std::vector<Words> languages;
        LoadResult result=NoFile;
        bool ready=false,busy=false,failed=false,closing=false;
        std::optional<string> next;
        U startOnDisk=ShowDisks,nextStart=ShowDisks;
    };
    std::shared_ptr<State> state=std::make_shared<State>();
    bool taken=false;
public:
    explicit Store(Path file){
        state->file=std::move(file);
        std::thread([s=state]{
            Prefs p;auto result=loadFile(s->file,p);auto languages=readTongues(s->file);
            std::unique_lock lock(s->gate);
            s->loaded=std::move(p);s->languages=std::move(languages);s->result=result;s->startOnDisk=s->loaded.start;s->ready=true;
            s->wake.notify_all();
            for(;;){
                s->wake.wait(lock,[&]{return s->next||s->closing;});
                if(!s->next)return;
                auto text=std::move(*s->next);s->next.reset();
                auto start=s->nextStart;
                s->busy=true;lock.unlock();
                bool ok=!s->file.empty()&&replaceFile(s->file,text);
                lock.lock();
                s->busy=false;s->failed=!ok;
                if(ok)s->startOnDisk=start;
                s->wake.notify_all();
            }
        }).detach();
    }
    ~Store(){std::lock_guard lock(state->gate);state->closing=true;state->wake.notify_all();}
    // Returns the loaded settings once, waiting up to the given time.
    std::optional<Prefs> take(int ms){
        std::unique_lock lock(state->gate);
        if(taken||!state->wake.wait_for(lock,std::chrono::milliseconds(ms),[&]{return state->ready;}))return {};
        taken=true;return state->loaded;
    }
    // The languages found beside the settings, once they have been read.
    std::vector<Words> languages(){std::lock_guard lock(state->gate);return std::move(state->languages);}
    bool loading()const{return !taken;}
    bool newer()const{std::lock_guard lock(state->gate);return state->ready&&state->result==NewerFile;}
    bool failed()const{std::lock_guard lock(state->gate);return state->failed;}
    U startOnDisk()const{std::lock_guard lock(state->gate);return state->startOnDisk;}
    void save(const Prefs& p){
        auto text=writePrefs(p);
        std::lock_guard lock(state->gate);
        if(!state->ready||state->result==NewerFile)return;
        state->next=std::move(text);state->nextStart=p.start;state->wake.notify_all();
    }
    bool flush(int ms){
        std::unique_lock lock(state->gate);
        return state->wake.wait_for(lock,std::chrono::milliseconds(ms),[&]{return !state->next&&!state->busy;})&&!state->failed;
    }
};

enum Found:int {Looking,Same,NoDisk,NoFolder,OtherDisk,Replaced,NoAccess,Unsure,AskNetwork,NoTarget};
#ifndef _WIN32
inline std::vector<struct statfs> mounts(){
    // Cached by the kernel, so an unreachable server cannot delay the answer.
    int n=getfsstat(nullptr,0,MNT_NOWAIT);
    std::vector<struct statfs> all(size_t(std::max(0,n)+4));
    n=getfsstat(all.data(),int(all.size()*sizeof(struct statfs)),MNT_NOWAIT);
    all.resize(size_t(std::max(0,n)));return all;
}
#endif
// Uses local knowledge only. Never contacts a server.
inline bool remoteSource(const Path& path){
#ifdef _WIN32
    if(path.starts_with(L"\\\\"))return !path.starts_with(L"\\\\?\\")||path.starts_with(L"\\\\?\\UNC\\");
    return path.size()>=3&&GetDriveTypeW(path.substr(0,3).c_str())==DRIVE_REMOTE;
#else
    size_t best=0;bool remote=false;
    for(auto& fs:mounts()){
        Path root=fs.f_mntonname;
        bool inside=path==root||root=="/"||path.starts_with(root+"/");
        if(inside&&root.size()>=best){best=root.size();remote=!(fs.f_flags&MNT_LOCAL);}
    }
    return remote;
#endif
}
inline Path systemSource(){
#ifdef _WIN32
    wchar_t dir[MAX_PATH]{};
    auto n=GetSystemWindowsDirectoryW(dir,MAX_PATH);
    return n>=3&&n<MAX_PATH&&dir[1]==L':'?Path(dir,3):Path();
#else
    return "/";
#endif
}
// Reads the identity of a folder without following a link in its last component.
inline Found describeSource(const Path& path,Binding& out){
    out={};out.path=path;out.network=remoteSource(path);
#ifdef _WIN32
    DWORD mode=0;SetThreadErrorMode(SEM_FAILCRITICALERRORS,&mode);
    Path full=path.starts_with(L"\\\\")?path:L"\\\\?\\"+path;
    reader::FileHandle file(full);
    if(file.h==INVALID_HANDLE_VALUE){
        auto code=GetLastError();
        return code==ERROR_ACCESS_DENIED?NoAccess:code==ERROR_FILE_NOT_FOUND||(code==ERROR_PATH_NOT_FOUND&&path.size()>3)?NoFolder:NoDisk;
    }
    FILE_ATTRIBUTE_TAG_INFO tag{};
    if(!GetFileInformationByHandleEx(file.h,FileAttributeTagInfo,&tag,sizeof(tag)))tag.FileAttributes=GetFileAttributesW(full.c_str());
    if(tag.FileAttributes==INVALID_FILE_ATTRIBUTES)return NoDisk;
    if(!(tag.FileAttributes&FILE_ATTRIBUTE_DIRECTORY)||
       ((tag.FileAttributes&FILE_ATTRIBUTE_REPARSE_POINT)&&IsReparseTagNameSurrogate(tag.ReparseTag)))return Replaced;
    FILE_ID_INFO id{};BY_HANDLE_FILE_INFORMATION old{};
    if(GetFileInformationByHandleEx(file.h,FileIdInfo,&id,sizeof(id))){
        B key[2];memcpy(key,id.FileId.Identifier,16);
        out.volume=id.VolumeSerialNumber;out.lo=key[0];out.hi=key[1];
    }else if(GetFileInformationByHandle(file.h,&old)){
        out.volume=old.dwVolumeSerialNumber;out.lo=B(old.nFileIndexHigh)<<32|old.nFileIndexLow;
    }
    out.verified=out.volume&&(out.lo||out.hi||path.size()==3);
#else
    struct stat st{};struct statfs fs{};
    if(lstat(path.c_str(),&st)||(!S_ISLNK(st.st_mode)&&statfs(path.c_str(),&fs)))
        return errno==EACCES||errno==EPERM?NoAccess:errno==ENOENT||errno==ENOTDIR?NoFolder:NoDisk;
    if(!S_ISDIR(st.st_mode))return Replaced;
#pragma pack(push,4)
    struct Id {U length;unsigned char uuid[16];} id{};
#pragma pack(pop)
    attrlist want{};want.bitmapcount=ATTR_BIT_MAP_COUNT;want.volattr=ATTR_VOL_INFO|ATTR_VOL_UUID;
    if(!getattrlist(fs.f_mntonname,&want,&id,sizeof(id),0)&&id.length==sizeof(id)){
        B part[2];memcpy(part,id.uuid,16);
        out.volume=part[0]^(part[1]<<1|part[1]>>63);
    }
    out.lo=st.st_ino;out.verified=out.volume&&out.lo;
#endif
    return Same;
}
inline bool sameSource(const Binding& a,const Binding& b){
    if(!a.verified||!b.verified||a.volume!=b.volume)return false;
#ifdef _WIN32
    if(a.path.size()==3&&b.path.size()==3)return true;
#endif
    return a.lo==b.lo&&a.hi==b.hi;
}
// The part of the path below its disk, together with the places to look for that disk.
inline std::vector<Path> otherPlaces(const Path& path){
    std::vector<Path> out;
#ifdef _WIN32
    if(path.size()<3||path[1]!=L':')return out;
    auto mask=GetLogicalDrives();
    for(int i=0;i<26;++i){
        Path p=path;p[0]=wchar_t('A'+i);
        if(!(mask&(1u<<i))||towupper(path[0])==p[0])continue;
        auto type=GetDriveTypeW(p.substr(0,3).c_str());
        if(type==DRIVE_FIXED||type==DRIVE_REMOVABLE)out.push_back(p);
    }
#else
    if(!path.starts_with("/Volumes/"))return out;
    auto cut=path.find('/',9);
    Path rest=cut==Path::npos?"":path.substr(cut);
    for(auto& fs:mounts()){
        Path root=fs.f_mntonname;
        if((fs.f_flags&MNT_LOCAL)&&root.starts_with("/Volumes/")&&root+rest!=path)out.push_back(root+rest);
    }
#endif
    return out;
}
inline Found findSource(const Binding& expected,Binding& out){
    // A drive letter that became a network mapping is not the remembered disk.
    if(!expected.network&&remoteSource(expected.path)){out=expected;return OtherDisk;}
    auto found=describeSource(expected.path,out);
    if(found==Same&&!expected.verified)return Unsure;
    if(found==Same&&sameSource(expected,out))return Same;
    if(expected.verified&&!expected.network)for(auto& place:otherPlaces(expected.path)){
        Binding other;
        if(describeSource(place,other)==Same&&sameSource(expected,other)){out=other;return Same;}
    }
    if(found==Same)return out.volume==expected.volume?Replaced:OtherDisk;
    if(found==NoFolder){
        // Tell a removed folder from a removed disk.
#ifdef _WIN32
        Path root=expected.path.substr(0,3);
#else
        Path root="/";
        if(expected.path.starts_with("/Volumes/"))root=expected.path.substr(0,expected.path.find('/',9));
#endif
        Binding disk;
        if(root==expected.path||describeSource(root,disk)!=Same)return NoDisk;
#ifndef _WIN32
        if(root=="/")return NoFolder;
#endif
        if(expected.verified&&disk.volume!=expected.volume)return OtherDisk;
    }
    return found;
}
struct Lookup {
    Binding expected,result;
    std::atomic<int> state{Looking};
};
// The result is ignored when the owner drops its pointer.
inline std::shared_ptr<Lookup> look(Binding source,bool compare){
    auto job=std::make_shared<Lookup>();
    job->expected=std::move(source);
    std::thread([job,compare]{
        auto found=compare?findSource(job->expected,job->result):describeSource(job->expected.path,job->result);
        job->state.store(found);
    }).detach();
    return job;
}
