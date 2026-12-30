#pragma once
#include "reader.hpp"
namespace reader {
bool getName(Path& value,B len){
    if(len>131072||len%sizeof(Path::value_type))return false;
    value.resize(size_t(len/sizeof(Path::value_type)));
    return fread(value.data(),1,size_t(len),stdin)==len&&value.find(Path::value_type(0))==Path::npos;
}
constexpr U changed=0xffff0001,unsafePath=0xffff0003;
// `plain` remembers the folders already found to be plain local folders, to check each of them once.
U eligible(Path path,B lo,B hi,bool root,std::unordered_set<Path>* plain){
#ifdef _WIN32
    // Check all components of a local absolute path, including the selected source.
    if(!path.starts_with(L"\\\\?\\")||path.size()<7||path[5]!=':'||path[6]!=sep)return unsafePath;
    size_t start=7;
#else
    if(!path.starts_with('/'))return unsafePath;
    size_t start=1;
#endif
    while(start<path.size()){
        auto n=path.find(sep,start);
        auto part=path.substr(start,n-start);
        if(part.empty()||part==Path(1,'.')||part==Path(2,'.'))return unsafePath;
#ifdef _WIN32
        if(part.find_first_of(L":/")!=Path::npos)return unsafePath;
#endif
        auto folder=path.substr(0,n);
        if(!plain||!plain->contains(folder)){
#ifdef _WIN32
            DWORD attr=GetFileAttributesW(folder.c_str());
            if(attr==INVALID_FILE_ATTRIBUTES)return GetLastError();
            if((attr&(FILE_ATTRIBUTE_REPARSE_POINT|FILE_ATTRIBUTE_OFFLINE|0x40000|0x400000))||
                !(attr&FILE_ATTRIBUTE_DIRECTORY))return unsafePath;
#else
            struct stat st{};
            if(lstat(folder.c_str(),&st))return errno;
            if(!S_ISDIR(st.st_mode)||(st.st_flags&SF_DATALESS))return unsafePath;
#endif
            if(plain)plain->insert(std::move(folder));
        }
        if(n==Path::npos)break;
        start=n+1;
    }
    if(root)return 0;
#ifdef _WIN32
    HANDLE h=CreateFileW(path.c_str(),FILE_READ_ATTRIBUTES,FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,
        nullptr,OPEN_EXISTING,FILE_FLAG_OPEN_REPARSE_POINT|FILE_FLAG_BACKUP_SEMANTICS|FILE_FLAG_OPEN_NO_RECALL,nullptr);
    if(h==INVALID_HANDLE_VALUE)return GetLastError();
    FILE_ID_INFO actual{};bool ok=GetFileInformationByHandleEx(h,FileIdInfo,&actual,sizeof(actual));
    DWORD error=GetLastError();CloseHandle(h);
    if(!ok)return error?error:changed;
    B id[2];memcpy(id,actual.FileId.Identifier,16);
    if(id[0]!=lo||id[1]!=hi||!(lo|hi))return changed;
#else
    Identity current;
    if(!identify(path,current)||current.file!=lo||current.volume!=initial.volume||hi||!lo)return changed;
#endif
    return 0;
}
int retry(void (*report)(const Path&)=nullptr,bool limited=false){
#ifdef _WIN32
    _setmode(_fileno(stdin),_O_BINARY);_setmode(_fileno(stdout),_O_BINARY);
#endif
    B meta[5];
    if(fread(meta,1,sizeof(meta),stdin)!=sizeof(meta))return 3;
    const bool counters=(meta[3]>>63)!=0;
    meta[3]&=UINT64_MAX>>1;
    if(!meta[2]||meta[2]>=0x80000000||
        !meta[3]||meta[3]>=meta[2]||!getName(origin,meta[4])||origin.empty())return 3;
#ifdef _WIN32
    if(origin.size()<3||origin[1]!=':'||origin[2]!=sep||!iswalpha(origin[0]))return 11;
    auto type=GetDriveTypeW(origin.substr(0,3).c_str());
    if(type!=DRIVE_FIXED&&type!=DRIVE_REMOVABLE)return 11;
    origin=L"\\\\?\\"+origin;
#else
    volume=dev_t(meta[0]);
#endif
    if(eligible(origin,0,0,true))return 11;
    initial={meta[0],meta[1]};checkOrigin();
    if(counters){
        if(!report||origin.size()!=7)return 3;
        report(origin);
        checkOrigin();
    }
    Queue q;q.count=U(meta[2]-1);q.limited=limited;
#ifndef _WIN32
    q.wholeDisk=origin=="/";
#endif
    for(B i=0;i<meta[3];++i){
        B data[4];Path relative;
        if(fread(data,1,sizeof(data),stdin)!=sizeof(data)||data[0]>=meta[2]||!getName(relative,data[3]))return 3;
        auto target=origin;
        if(!relative.empty()){
            if(target.back()!=sep)target+=sep;
            target+=relative;
        }
        checkOrigin();
        U code=eligible(target,data[1],data[2],relative.empty());
        if(!code){
            U before=q.count;
            q.retryId=U(data[0]);q.rootError=0;q.outstanding=1;
            Job job{target,q.retryId,{},{}};
            q.normal.push_back(job);
            Batch b{q};b.loop();
            checkOrigin();
            code=q.rootError;
            if(code&&q.count!=before){
                b.emit(job,{},Failed,0,code);b.flush(job);code=0;
            }
        }
        q.workers=code;q.send(nullptr,0);
    }
    return 0;
}
#ifdef _WIN32
// Only the read-only worker requests a UAC prompt. Data stays in the existing
// anonymous pipes. Do not put user paths, reports or credentials on disk.
int requestAccess(const wchar_t* verb=L"runas"){
    auto in=GetStdHandle(STD_INPUT_HANDLE),out=GetStdHandle(STD_OUTPUT_HANDLE);
    if(GetFileType(in)!=FILE_TYPE_PIPE||GetFileType(out)!=FILE_TYPE_PIPE)return 3;
    wchar_t exe[32768]{},args[160]{};
    if(!GetModuleFileNameW(nullptr,exe,32768))return 3;
    swprintf_s(args,L"--access-worker %lu %llu %llu",GetCurrentProcessId(),
        (unsigned long long)in,(unsigned long long)out);
    CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);
    SHELLEXECUTEINFOW info{};info.cbSize=sizeof(info);
    info.lpVerb=verb;info.lpFile=exe;info.lpParameters=args;
    info.fMask=SEE_MASK_NOCLOSEPROCESS|SEE_MASK_NOASYNC|SEE_MASK_FLAG_NO_UI;
    info.nShow=SW_HIDE;
    if(!ShellExecuteExW(&info)||!info.hProcess)return GetLastError()==ERROR_CANCELLED?8:3;
    DWORD code=3;
    WaitForSingleObject(info.hProcess,INFINITE);
    GetExitCodeProcess(info.hProcess,&code);CloseHandle(info.hProcess);
    return int(code);
}
int accessWorker(wchar_t** argv,void (*report)(const Path&)=nullptr){
    auto pid=wcstoul(argv[2],nullptr,10);
    HANDLE broker=OpenProcess(SYNCHRONIZE|PROCESS_DUP_HANDLE|PROCESS_QUERY_LIMITED_INFORMATION,FALSE,pid);
    if(!broker)return 3;
    wchar_t peer[32768]{},exe[32768]{};DWORD n=32768;
    if(!QueryFullProcessImageNameW(broker,0,peer,&n)||!GetModuleFileNameW(nullptr,exe,32768)||
       wcscmp(peer,exe))return 3;
    for(int i=0;i<2;++i){
        HANDLE copy=nullptr;
        if(!DuplicateHandle(broker,(HANDLE)_wcstoui64(argv[i+3],nullptr,10),GetCurrentProcess(),&copy,
           0,FALSE,DUPLICATE_SAME_ACCESS)||GetFileType(copy)!=FILE_TYPE_PIPE)return 3;
        FILE* stream=i?stdout:stdin;
        FILE* tmp=nullptr;
        if(freopen_s(&tmp,"NUL",i?"wb":"rb",stream))return 3;
        auto fd=_open_osfhandle((intptr_t)copy,_O_BINARY|(i?_O_WRONLY:_O_RDONLY));
        if(fd<0||_dup2(fd,_fileno(stream)))return 3;
        _close(fd);
    }
    std::thread([broker]{WaitForSingleObject(broker,INFINITE);std::_Exit(3);}).detach();
    return retry(report);
}
#endif
}
