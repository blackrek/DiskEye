#pragma once
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <deque>
#include <memory>
#include <mutex>
#include <thread>
#include <unordered_set>
#ifdef _WIN32
#include <io.h>
#include <winioctl.h>
#include <fcntl.h>
#else
#include <sys/attr.h>
#include <sys/snapshot.h>
#include <sys/mount.h>
#include <sys/stat.h>
#include <sys/vnode.h>
#include <fcntl.h>
#include <unistd.h>
#include <dirent.h>
#include <IOKit/IOKitLib.h>
#include <IOKit/IOBSD.h>
#include <IOKit/storage/IOStorageDeviceCharacteristics.h>
#include <IOKit/ps/IOPowerSources.h>
#include <IOKit/ps/IOPSKeys.h>
#ifdef __OBJC__
#import <Foundation/Foundation.h>
#endif
#endif
namespace reader {
using U=uint32_t;using B=uint64_t;
#ifdef _WIN32
using Path=std::wstring;
constexpr wchar_t sep=L'\\';
#else
using Path=std::string;
constexpr char sep='/';
static dev_t volume;
// macOS shows the system volume and its data volume as one disk. The folders of the data
// volume stand inside the system volume in their usual places, such as /Users, and both
// volumes answer with one device number. The data volume is also mounted at this path.
constexpr char dataVolume[]="/System/Volumes/Data";
#endif
enum Kind:uint16_t {File,Folder,Link,Denied,Cloud,Mount,Failed,Other};
// Marks beside the kind of a file: a description of its clone follows, or the file cannot have a second name.
constexpr uint16_t withFork=256,oneName=512;
// Re-check only in the reader process, without retaining an open root handle.
struct Identity {
    B volume=0,file=0;
    bool operator==(const Identity&)const=default;
};
static Path origin;
U eligible(Path,B,B,bool,std::unordered_set<Path>* =nullptr);
static Identity initial;
static bool identify(const Path& path,Identity& result){
#ifdef _WIN32
    HANDLE h=CreateFileW(path.c_str(),FILE_READ_ATTRIBUTES,FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,
        nullptr,OPEN_EXISTING,FILE_FLAG_BACKUP_SEMANTICS|FILE_FLAG_OPEN_REPARSE_POINT|FILE_FLAG_OPEN_NO_RECALL,nullptr);
    if(h==INVALID_HANDLE_VALUE)return false;
    BY_HANDLE_FILE_INFORMATION i{};
    bool ok=GetFileInformationByHandle(h,&i)!=0;
    CloseHandle(h);
    if(!ok)return false;
    result={i.dwVolumeSerialNumber,(B(i.nFileIndexHigh)<<32)|i.nFileIndexLow};
#else
    struct stat st{};
    if(lstat(path.c_str(),&st)||!S_ISDIR(st.st_mode))return false;
    result={B(st.st_dev),B(st.st_ino)};
#endif
    return true;
}
#ifdef _WIN32
// The numbers by which Windows knows a volume and a file on it. FAT32 and exFAT have only the older, shorter ones.
struct FileKey{B volume=0,lo=0,hi=0;};
static bool keyOf(HANDLE h,FileKey& key){
    FILE_ID_INFO id{};
    if(GetFileInformationByHandleEx(h,FileIdInfo,&id,sizeof(id))){
        B part[2];memcpy(part,id.FileId.Identifier,16);
        key={id.VolumeSerialNumber,part[0],part[1]};return true;
    }
    BY_HANDLE_FILE_INFORMATION old{};
    if(!GetFileInformationByHandle(h,&old))return false;
    key={old.dwVolumeSerialNumber,(B(old.nFileIndexHigh)<<32)|old.nFileIndexLow,0};return true;
}
// The question was not understood: the file system is too simple for it, or the server too old.
static bool unknownQuestion(DWORD code){
    return code==ERROR_INVALID_PARAMETER||code==ERROR_NOT_SUPPORTED||code==ERROR_INVALID_LEVEL||code==ERROR_INVALID_FUNCTION;
}
// The attributes of an open file or folder, and what kind of link it is. FAT32 and exFAT have no links
// and do not know the question about them.
static bool tagOf(HANDLE h,FILE_ATTRIBUTE_TAG_INFO& tag){
    if(GetFileInformationByHandleEx(h,FileAttributeTagInfo,&tag,sizeof(tag)))return true;
    BY_HANDLE_FILE_INFORMATION old{};
    if(!unknownQuestion(GetLastError())||!GetFileInformationByHandle(h,&old))return false;
    tag={old.dwFileAttributes,0};
    return !(tag.FileAttributes&FILE_ATTRIBUTE_REPARSE_POINT);
}
// Three ways to list a folder, from the newest to the oldest. NTFS answers the first one, FAT32 and exFAT the second,
// a simple network server may know only the last one, without numbers of files. The entries begin alike.
struct Listing{FILE_INFO_BY_HANDLE_CLASS first,next;size_t name,tag,id,length;};
constexpr Listing listings[]={
    {FileIdExtdDirectoryRestartInfo,FileIdExtdDirectoryInfo,offsetof(FILE_ID_EXTD_DIR_INFO,FileName),
        offsetof(FILE_ID_EXTD_DIR_INFO,ReparsePointTag),offsetof(FILE_ID_EXTD_DIR_INFO,FileId),16},
    {FileIdBothDirectoryRestartInfo,FileIdBothDirectoryInfo,offsetof(FILE_ID_BOTH_DIR_INFO,FileName),
        offsetof(FILE_ID_BOTH_DIR_INFO,EaSize),offsetof(FILE_ID_BOTH_DIR_INFO,FileId),8},
    {FileFullDirectoryRestartInfo,FileFullDirectoryInfo,offsetof(FILE_FULL_DIR_INFO,FileName),
        offsetof(FILE_FULL_DIR_INFO,EaSize),0,0}};
struct FolderEntry{std::wstring_view name;DWORD attributes,tag;B allocated,length,lo,hi;};
// Gives the entries of an open folder to `each` until it returns false. Returns an error of Windows, or zero.
// `way` is the listing to begin with, and then the one the disk understood.
template<class Each>static DWORD listFolder(HANDLE h,std::vector<B>& block,U& way,Each each){
    const size_t room=block.size()*sizeof(B);
    auto buf=reinterpret_cast<const char*>(block.data());
    for(bool start=true;;){
        const Listing& l=listings[way];
        if(!GetFileInformationByHandleEx(h,start?l.first:l.next,block.data(),DWORD(room))){
            DWORD code=GetLastError();
            if(code==ERROR_NO_MORE_FILES||code==ERROR_FILE_NOT_FOUND)return 0;
            if(!start||way+1==std::size(listings)||!unknownQuestion(code))return code;
            ++way;continue;
        }
        start=false;
        for(size_t at=0;;){
            if(at+l.name>room)return ERROR_BAD_LENGTH;
            auto& x=*reinterpret_cast<const FILE_FULL_DIR_INFO*>(buf+at);
            if(at+l.name+x.FileNameLength>room||x.FileNameLength%2)return ERROR_BAD_LENGTH;
            FolderEntry e{{reinterpret_cast<const wchar_t*>(buf+at+l.name),x.FileNameLength/2},x.FileAttributes,0,
                B(x.AllocationSize.QuadPart),B(x.EndOfFile.QuadPart),0,0};
            if(e.name!=L"."&&e.name!=L".."){
                // Without a reparse point the older listings keep another number in the place of the tag.
                if(!way||e.attributes&FILE_ATTRIBUTE_REPARSE_POINT)memcpy(&e.tag,buf+at+l.tag,sizeof(e.tag));
                B id[2]{};memcpy(id,buf+at+l.id,l.length);e.lo=id[0];e.hi=id[1];
                if(!each(e))return 0;
            }
            if(!x.NextEntryOffset)break;
            if(x.NextEntryOffset<l.name||x.NextEntryOffset%8)return ERROR_BAD_LENGTH;
            at+=x.NextEntryOffset;
        }
    }
}
// Whether a file on this disk can have several names. A server is trusted to number its files.
static bool severalNames(HANDLE h){
    FILE_REMOTE_PROTOCOL_INFO remote{};DWORD flags=0;
    return GetFileInformationByHandleEx(h,FileRemoteProtocolInfo,&remote,sizeof(remote))||
        !GetVolumeInformationByHandleW(h,nullptr,0,nullptr,nullptr,&flags,nullptr,0)||flags&FILE_SUPPORTS_HARD_LINKS;
}
#endif
static void checkOrigin(){
    Identity now;
    if(!identify(origin,now)||now!=initial)std::_Exit(7);
}
struct Fork {B clone,data;U refs,flags;};
static_assert(sizeof(Fork)==24);
struct Record{B bytes,logical,lo,hi;U parent;uint16_t kind,len;};
static_assert(sizeof(Record)==40);
struct Job {
    Path path; U id;
    std::shared_ptr<const Path> prefix;
    struct Line {U id;std::shared_ptr<Line> up;};
    std::shared_ptr<Line> line;
    bool under(U k)const {for(auto l=line.get();l;l=l->up.get())if(l->id==k)return true;return false;}
};
#ifndef _WIN32
// Compare metadata already returned for a directory entry. Never probe a
// protected child just to find out whether opening it would trigger a prompt.
constexpr U skippedPrivate=0xffff0010;
inline bool privateFolder(std::string_view parent,std::string_view name){
    constexpr std::string_view data="/System/Volumes/Data";
    if(parent.starts_with("/System/Volumes/Data/"))parent.remove_prefix(data.size());
    if(name==".Trashes"||name==".Trash")return true;
    if(parent=="/Library")return name=="Application Support"||name=="Containers";
    if(!parent.starts_with("/Users/"))return false;
    parent.remove_prefix(7);
    auto slash=parent.find('/');
    if(slash==std::string_view::npos)
        return name=="Desktop"||name=="Documents"||name=="Downloads"||name=="Music"||
               name=="Pictures"||name=="Movies"||name=="Applications"||name=="Public";
    if(parent.substr(slash)!="/Library")return false;
    return name!="Caches"&&name!="Logs"&&name!="Developer"&&name!="Fonts";
}
#endif
struct Queue {
    bool limited=false;
    std::mutex gate,output;
    std::condition_variable ready;
    std::deque<Job> normal,fast;
    U outstanding=1,count=0,sequence=0,focus=0,workers=0;
    U retryId=~0u,rootError=0;
    std::vector<char>* shallow=nullptr;
    B expectedLo=0,expectedHi=0,shallowVolume=0;
    // The map starts at `/` of a Mac and covers the system volume together with its data volume.
    bool wholeDisk=false;
    void set(U k){
        std::lock_guard lock(gate);if(k==focus)return;
        focus=k;
        while(!fast.empty()){normal.push_front(std::move(fast.back()));fast.pop_back();}
        if(k)for(size_t i=normal.size();i;--i){
            auto j=std::move(normal.front());normal.pop_front();
            (j.under(k)?fast:normal).push_back(std::move(j));
        }
    }
    void send(const char* data,U len){
        U h[4]={0x31445347u,sequence++,len,workers};
        if(fwrite(h,1,16,stdout)!=16||(len&&fwrite(data,1,len,stdout)!=len)||fflush(stdout))std::_Exit(3);
    }
};
struct Batch{
    Queue& q;
    char data[65536];U used=0,items=0;
    struct Pending {U index;Path name;};
    std::vector<Pending> pending;
    double last=stamp();
    bool first=true;
    // The listing this disk understands, and whether a file on it has one name only: not known yet, no, yes.
    U way=0;int single=-1;
    void flush(const Job& j){
        if(!used)return;
        if(q.shallow){
            if(q.shallow->size()+used>8*1024*1024)q.rootError=0xffff0004;
            if(!q.rootError)q.shallow->insert(q.shallow->end(),data,data+used);
            used=items=0;last=stamp();return;
        }
        std::lock_guard writing(q.output);
        q.send(data,used);
        if(!pending.empty()){
            auto prefix=std::make_shared<Path>(j.path+(j.path.back()==sep?Path():Path(1,sep)));
            std::lock_guard lock(q.gate);
            for(auto& e:pending){
                U id=q.count+e.index;
                Job child{std::move(e.name),id,prefix,
                    std::make_shared<Job::Line>(Job::Line{id,j.line})};
                auto& queue=q.focus&&child.under(q.focus)?q.fast:q.normal;
                if(q.count>1000)queue.push_front(std::move(child));else queue.push_back(std::move(child));
                ++q.outstanding;
            }
            q.ready.notify_all();pending.clear();
        }
        q.count+=items;used=items=0;last=stamp();
    }
    void emit(const Job& j,const Path& name,Kind kind,B bytes=0,B logical=0,B lo=0,B hi=0,const Fork* fork=nullptr){
        auto n=name.size()*sizeof(Path::value_type);
        if(n>4096){if(q.shallow){q.rootError=0xffff0004;return;}std::_Exit(4);}
        auto extra=fork?sizeof(Fork):0;
        if(used+sizeof(Record)+n+extra>sizeof(data))flush(j);
        Record r{bytes,logical,lo,hi,j.id,uint16_t(fork?withFork:kind==File&&single>0?oneName:kind),uint16_t(n+extra)};
        memcpy(data+used,&r,sizeof(r));if(fork)memcpy(data+used+sizeof(r),fork,sizeof(Fork));
        memcpy(data+used+sizeof(r)+extra,name.data(),n);
        used+=U(sizeof(r)+n+extra);++items;
        if(kind==Folder&&!q.shallow)pending.push_back({items,name});
        if((first&&kind==File&&bytes)||((items&63)==0&&stamp()-last>=10)){
            first=false;flush(j);
        }
    }
    void error(const Job& j,int err,const Path& name={}){
#ifdef _WIN32
        bool denied=err==ERROR_ACCESS_DENIED;
#else
        bool denied=err==EACCES||err==EPERM;
#endif
        if(!denied&&!q.shallow)checkOrigin();
        if(j.id==q.retryId&&name.empty()){q.rootError=U(err);return;}
        emit(j,name,denied?Denied:Failed,0,err);
    }
    void read(const Job& j){
#ifdef _WIN32
        HANDLE h=CreateFileW(j.path.c_str(),FILE_LIST_DIRECTORY,FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,
            nullptr,OPEN_EXISTING,FILE_FLAG_BACKUP_SEMANTICS|FILE_FLAG_OPEN_REPARSE_POINT|FILE_FLAG_OPEN_NO_RECALL,nullptr);
        if(h==INVALID_HANDLE_VALUE){error(j,GetLastError());return;}
        if(q.retryId!=~0u){
            FILE_ATTRIBUTE_TAG_INFO attr{};BY_HANDLE_FILE_INFORMATION info{};
            if(!tagOf(h,attr)||
               (attr.FileAttributes&(FILE_ATTRIBUTE_REPARSE_POINT|FILE_ATTRIBUTE_OFFLINE|0x40000|0x400000))||
               !GetFileInformationByHandle(h,&info)||info.dwVolumeSerialNumber!=(q.shallow?q.shallowVolume:initial.volume)){
                CloseHandle(h);error(j,ERROR_CANT_ACCESS_FILE);return;
            }
        }
        if(q.shallow){
            FileKey key;
            if(!keyOf(h,key)||key.lo!=q.expectedLo||key.hi!=q.expectedHi){CloseHandle(h);q.rootError=1;return;}
        }
        // On the heap: a thread-local array of this size would be stored in the program file and given to every thread.
        static thread_local std::vector<B> block(8192);
        DWORD code=listFolder(h,block,way,[&](const FolderEntry& e){
            if(q.shallow&&q.rootError)return false;
            const DWORD attr=e.attributes;
            bool cloud=(attr&(FILE_ATTRIBUTE_OFFLINE|0x40000|0x400000))||(e.tag&0xffff0fff)==0x9000001a;
            Kind k=cloud?Cloud:attr&FILE_ATTRIBUTE_REPARSE_POINT?Link:attr&FILE_ATTRIBUTE_DIRECTORY?Folder:File;
            // The older numbers of files are not promised to be unique. It matters only where a file can have two names.
            if(way&&single<0)single=!severalNames(h);
            emit(j,Path(e.name),k,k==File?e.allocated:0,k==File?e.length:0,e.lo,e.hi);
            return true;
        });
        if(code)error(j,code);
        CloseHandle(h);
#else
        int flags=O_RDONLY|O_CLOEXEC|O_DIRECTORY|O_NOFOLLOW;
#ifdef O_NOFOLLOW_ANY
        if(q.shallow&&j.path.starts_with("/System/Volumes/Data/"))flags=(flags&~O_NOFOLLOW)|O_NOFOLLOW_ANY;
#endif
        int fd=open(j.path.c_str(),flags);
        if(fd<0){error(j,errno);return;}
        struct stat st{};
        if(fstat(fd,&st)){error(j,errno);close(fd);return;}
        if(q.shallow&&B(st.st_dev)!=q.expectedHi){q.rootError=0xffff0005;close(fd);return;}
        if(!q.shallow&&st.st_dev!=volume){emit(j,{},Mount);close(fd);return;}
        // EPERM is 1 on macOS. Keep identity failures and data-less folders distinct.
        if(q.shallow&&B(st.st_ino)!=q.expectedLo){q.rootError=0xffff0001;close(fd);return;}
        if(q.shallow&&(st.st_flags&SF_DATALESS)){q.rootError=0xffff0003;close(fd);return;}
#pragma pack(push,4)
        // In the row of a folder `links` holds its mount status, and the file fields are absent.
        struct Row{U length;attribute_set_t attrs;attrreference_t name;dev_t device;U type,flags;B ino;U links;off_t logical,allocated,mainData,resource;B clone,ext;U refs;};
#pragma pack(pop)
        attrlist al{};al.bitmapcount=ATTR_BIT_MAP_COUNT;
        al.commonattr=ATTR_CMN_RETURNED_ATTRS|ATTR_CMN_NAME|ATTR_CMN_DEVID|ATTR_CMN_OBJTYPE|ATTR_CMN_FLAGS|ATTR_CMN_FILEID;
        al.dirattr=ATTR_DIR_MOUNTSTATUS;
        constexpr auto baseAttrs=ATTR_FILE_LINKCOUNT|ATTR_FILE_TOTALSIZE|ATTR_FILE_ALLOCSIZE;
        al.fileattr=baseAttrs|ATTR_FILE_DATAALLOCSIZE|ATTR_FILE_RSRCALLOCSIZE;
        al.forkattr=ATTR_CMNEXT_CLONEID|ATTR_CMNEXT_EXT_FLAGS;
        // Earlier systems tell the clone number of a file, but not how many clones it has.
        if(__builtin_available(macOS 14.0,*))al.forkattr|=ATTR_CMNEXT_CLONE_REFCNT;
        bool firstRead=true;
        alignas(8) static thread_local char buf[65536];
        for(;;){
            if(q.shallow&&q.rootError)break;
            int n=getattrlistbulk(fd,&al,buf,sizeof(buf),FSOPT_PACK_INVAL_ATTRS|(al.forkattr?FSOPT_ATTR_CMN_EXTENDED:0));
            // A kernel answers a request it does not know with any of these three errors.
            if(n<0&&firstRead&&al.forkattr&&(errno==ENOTSUP||errno==EINVAL||errno==ERANGE)){
                al.fileattr=baseAttrs;al.forkattr=0;al.dirattr=0;continue;
            }
            firstRead=false;
            if(n<=0){if(n<0)error(j,errno);break;}
            size_t off=0;
            for(int i=0;i<n;++i){
                if(off+offsetof(Row,links)>sizeof(buf)){error(j,EIO);close(fd);return;}
                auto& x=*reinterpret_cast<Row*>(buf+off);
                int64_t pos=int64_t(offsetof(Row,name))+x.name.attr_dataoffset;
                if(x.length<offsetof(Row,links)||off+x.length>sizeof(buf)||pos<0||!x.name.attr_length||
                    pos+x.name.attr_length>x.length||buf[off+pos+x.name.attr_length-1]!=0){error(j,EIO);close(fd);return;}
                Path name(buf+off+pos,x.name.attr_length-1);off+=x.length;
                if(name.empty()||name=="."||name==".."||name.find('/')!=Path::npos)continue;
                if((x.attrs.commonattr&(al.commonattr&~ATTR_CMN_RETURNED_ATTRS))!=(al.commonattr&~ATTR_CMN_RETURNED_ATTRS)){error(j,ENOTSUP,name);continue;}
                // A volume mounted on a folder is seen in its row. Opening such a folder may ask
                // the user for access to a removable or network disk.
                bool mounted=x.type==VDIR&&(x.attrs.dirattr&ATTR_DIR_MOUNTSTATUS)&&x.length>=offsetof(Row,logical)&&x.links;
                // The data volume is already on the map through the folders of the system volume.
                if(mounted&&q.wholeDisk&&name=="Data"&&j.path=="/System/Volumes")continue;
                B id=x.ino;
                bool outside=mounted||x.device!=st.st_dev;
                if(!outside&&(x.flags&SF_FIRMLINK)){
                    // A folder of the data volume inside the system volume. The row describes
                    // its placeholder, the number of the folder comes from the folder itself.
                    struct stat real{};
                    outside=fstatat(fd,name.c_str(),&real,AT_SYMLINK_NOFOLLOW)||!S_ISDIR(real.st_mode)||real.st_dev!=st.st_dev;
                    id=real.st_ino;
                }
                Kind k=outside?Mount:(x.flags&SF_DATALESS)?Cloud:
                       x.type==VLNK?Link:x.type==VDIR?Folder:x.type==VREG?File:Other;
                if(k==Folder&&(name=="CloudStorage"||name=="Mobile Documents")&&j.path.ends_with("/Library"))k=Cloud;
                if(k==Folder&&q.limited&&privateFolder(j.path,name)){
                    emit(j,name,Other,0,skippedPrivate);continue;
                }
                if(k==File&&(x.length<offsetof(Row,mainData)||(x.attrs.fileattr&baseAttrs)!=baseAttrs||
                            x.allocated<0||x.logical<0)){error(j,ENOTSUP,name);continue;}
                // FAT32 answers zero here and leaves out the space of the content. The number of blocks it knows.
                if(k==File&&!x.allocated&&x.logical&&!(x.attrs.fileattr&ATTR_FILE_DATAALLOCSIZE)){
                    struct stat own{};
                    if(!fstatat(fd,name.c_str(),&own,AT_SYMLINK_NOFOLLOW)&&own.st_ino==x.ino)x.allocated=own.st_blocks*512;
                }
                Fork f{};bool extra=false;
                // A file system that leaves out the space of the content has no clones either.
                if(k==File&&x.allocated>0&&(!al.forkattr||x.attrs.fileattr&ATTR_FILE_DATAALLOCSIZE)){
                    bool counted=al.forkattr&ATTR_CMNEXT_CLONE_REFCNT;
                    bool valid=al.forkattr&&x.length>=(counted?sizeof(Row):offsetof(Row,refs))&&(x.attrs.fileattr&al.fileattr)==al.fileattr&&
                        (x.attrs.forkattr&al.forkattr)==al.forkattr&&x.mainData>=0&&x.mainData<=x.allocated&&
                        x.resource==x.allocated-x.mainData;
                    if(!valid){f.flags=2;extra=true;}
                    else if((counted&&x.refs>1)||(x.ext&EF_MAY_SHARE_BLOCKS)){
                        // An unknown count sets no limit on the files found with this clone number.
                        f={x.clone,B(x.mainData),counted?x.refs:~0u,1};extra=true;
                    }
                }
                emit(j,name,k,k==File?B(x.allocated):0,k==File?B(x.logical):0,id,0,extra?&f:nullptr);
            }
        }
        close(fd);
#endif
    }
    void loop(){
        for(;;){
            Job j;
            {
                std::unique_lock lock(q.gate);
                q.ready.wait(lock,[&]{return !q.outstanding||!q.normal.empty()||!q.fast.empty();});
                if(!q.outstanding){lock.unlock();flush(j);return;}
                auto& jobs=q.fast.empty()?q.normal:q.fast;
                j=std::move(jobs.front());jobs.pop_front();
            }
            if(j.prefix){j.path=*j.prefix+j.path;j.prefix.reset();}
#ifdef DISK_STUDY_FAULTS
            if(j.id)pauseForTest();
#endif
            read(j);
            if(!pending.empty()||used>=48000||stamp()-last>=10)flush(j);
            {
                std::lock_guard lock(q.gate);
                if(!--q.outstanding)q.ready.notify_all();
            }

        }
    }
};
static void space(const Path& root,B* stats){
#ifdef _WIN32
    if((root.size()==7||root.size()==3)&&root[root.size()-2]==L':'&&root.back()==sep){
        // Separate occupied, available and reserved bytes. Query the newer API dynamically.
        struct Space {B total,available,pool,caller,callerFree,callerPool,used,reserve,volumeReserve,committed,poolFree;U sectors,sector;};
        using Query=HRESULT (WINAPI*)(LPCWSTR,Space*);
        static const auto query=reinterpret_cast<Query>(GetProcAddress(GetModuleHandleW(L"kernel32.dll"),"GetDiskSpaceInformationW"));
        Space s{};
        if(query&&SUCCEEDED(query(root.c_str(),&s))){
            B unit=B(s.sectors)*s.sector;
            if(unit&&s.total&&s.total<=UINT64_MAX/unit&&s.used<=s.total&&s.available<=s.total-s.used){
                stats[2]=s.used*unit;stats[3]=s.available*unit;
                if(s.reserve<=s.total-s.used-s.available)stats[4]=s.reserve*unit;
                return;
            }
        }
        ULARGE_INTEGER capacity{},available{},callerFree{};
        if(GetDiskFreeSpaceExW(root.c_str(),&callerFree,&capacity,&available)&&callerFree.QuadPart==available.QuadPart&&capacity.QuadPart>=available.QuadPart){
            stats[2]=capacity.QuadPart-available.QuadPart;stats[3]=available.QuadPart;
        }
    }
#else
    struct statfs fs{};
    if(!statfs(root.c_str(),&fs)&&(root==fs.f_mntonname||root==dataVolume)&&fs.f_blocks>=fs.f_bfree){
        B free=B(fs.f_bfree)*fs.f_bsize;
        if(strcmp(fs.f_fstypename,"apfs")==0){
#pragma pack(push,4)
            struct Volume {U length;off_t used;};
#pragma pack(pop)
            attrlist al{};al.bitmapcount=ATTR_BIT_MAP_COUNT;
            al.volattr=ATTR_VOL_INFO|ATTR_VOL_SPACEUSED;
            B used=0;
            auto add=[&](const char* path){
                Volume v{};
                if(getattrlist(path,&al,&v,sizeof(v),0)||v.length!=sizeof(v)||v.used<0||B(v.used)>UINT64_MAX-free-used)return false;
                used+=B(v.used);return true;
            };
            if(!add(root.c_str()))return;
            if(root=="/"){
                // Occupied space of the disk is the sum over its two volumes.
                struct stat system{},data{};struct statfs mounted{};
                if(lstat("/",&system)||lstat(dataVolume,&data)||system.st_dev!=data.st_dev||
                   statfs(dataVolume,&mounted)||strcmp(mounted.f_mntonname,dataVolume)||!add(dataVolume))return;
            }
            stats[2]=used;stats[3]=free;
        }else{stats[2]=B(fs.f_blocks-fs.f_bfree)*fs.f_bsize;stats[3]=free;}
    }
#endif
}
// Reduced load, chosen in the settings: one reading thread on any disk.
static bool reducedLoad(){
#ifdef _WIN32
    wchar_t value[4]{};
    return GetEnvironmentVariableW(L"DISKEYE_LOW",value,4)==1&&value[0]==L'1';
#else
    auto value=getenv("DISKEYE_LOW");
    return value&&value[0]=='1'&&!value[1];
#endif
}
#ifndef _WIN32
// Several reading threads help on a solid-state drive and in a network folder. A hard disk
// and a disk that does not tell its kind are read by one thread.
static bool solidState(const Path& root){
    struct statfs fs{};
    if(statfs(root.c_str(),&fs)||!(fs.f_flags&MNT_LOCAL)||strncmp(fs.f_mntfromname,"/dev/",5))return false;
    // A null port is the default one. Its named constant exists only since macOS 12.
    auto media=IOServiceGetMatchingService(MACH_PORT_NULL,IOBSDNameMatching(MACH_PORT_NULL,0,fs.f_mntfromname+5));
    if(!media)return false;
    bool solid=false;
    if(auto found=IORegistryEntrySearchCFProperty(media,kIOServicePlane,CFSTR(kIOPropertyDeviceCharacteristicsKey),
        kCFAllocatorDefault,kIORegistryIterateRecursively|kIORegistryIterateParents)){
        if(CFGetTypeID(found)==CFDictionaryGetTypeID()){
            auto kind=CFDictionaryGetValue(CFDictionaryRef(found),CFSTR(kIOPropertyMediumTypeKey));
            solid=kind&&CFGetTypeID(kind)==CFStringGetTypeID()&&CFEqual(kind,CFSTR(kIOPropertyMediumTypeSolidStateKey));
        }
        CFRelease(found);
    }
    IOObjectRelease(media);
    return solid;
}
static bool savingPower(){
    bool battery=false;
    if(auto sources=IOPSCopyPowerSourcesInfo()){
        auto kind=IOPSGetProvidingPowerSourceType(sources);
        battery=kind&&CFEqual(kind,CFSTR(kIOPMBatteryPowerKey));
        CFRelease(sources);
    }
#ifdef __OBJC__
    if(@available(macOS 12.0,*))if(NSProcessInfo.processInfo.lowPowerModeEnabled)return true;
#endif
    return battery;
}
#endif
// A network folder is read by waiting for the answers of the server, so four threads are three times faster
// than one. Eight add little and load the server. They only wait, so a battery does not lower their number.
constexpr unsigned networkThreads=4;
static bool onServer(const Path& root){
#ifdef _WIN32
    return root.starts_with(L"\\\\?\\UNC\\")||(root.size()>6&&root[5]==L':'&&GetDriveTypeW((root.substr(4,2)+L"\\").c_str())==DRIVE_REMOTE);
#else
    struct statfs fs{};
    return !statfs(root.c_str(),&fs)&&!(fs.f_flags&MNT_LOCAL);
#endif
}
int run(Path root,bool limited=false){
#ifdef _WIN32
    _setmode(_fileno(stdout),_O_BINARY);_setmode(_fileno(stdin),_O_BINARY);
    if(root.size()<3)return 5;
    if(root.rfind(L"\\\\?\\",0)!=0)
        root=root.rfind(L"\\\\",0)==0?L"\\\\?\\UNC\\"+root.substr(2):L"\\\\?\\"+root;
#else
    struct stat st{};if(lstat(root.c_str(),&st)||!S_ISDIR(st.st_mode))return 5;
    volume=st.st_dev;
#endif
#ifdef DISK_STUDY_FAULTS
    if(testMode()=="early")pauseForTest();
#endif
    origin=root;
    if(!identify(origin,initial))return 5;
#ifdef _WIN32
    unsigned n=1;
    if(root.size()>6&&root[5]==L':'){
        Path device=L"\\\\.\\"+root.substr(4,2);
        HANDLE disk=CreateFileW(device.c_str(),0,FILE_SHARE_READ|FILE_SHARE_WRITE,nullptr,OPEN_EXISTING,0,nullptr);
        if(disk!=INVALID_HANDLE_VALUE){
            STORAGE_PROPERTY_QUERY query{};query.PropertyId=StorageDeviceSeekPenaltyProperty;
            DEVICE_SEEK_PENALTY_DESCRIPTOR desc{};DWORD received=0;
            if(DeviceIoControl(disk,IOCTL_STORAGE_QUERY_PROPERTY,&query,sizeof(query),&desc,sizeof(desc),&received,nullptr)
                &&received>=sizeof(desc)&&!desc.IncursSeekPenalty)
                n=std::clamp(std::thread::hardware_concurrency(),2u,16u);
            CloseHandle(disk);
        }
    }
    SYSTEM_POWER_STATUS power{};
    if(GetSystemPowerStatus(&power)&&(!power.ACLineStatus||power.SystemStatusFlag))n=std::min(n,2u);
#else
    // More than four threads wait for each other in the kernel. On an M1 Pro five take 30% more time than four
    // and 60% more processor time, in folders of any size.
    auto n=std::clamp(std::thread::hardware_concurrency()/2,1u,4u);
    if(!solidState(root))n=1;
    if(savingPower())n=std::min(n,2u);
#endif
    if(onServer(root))n=networkThreads;
    if(reducedLoad())n=1;
    auto* q=new Queue;q->workers=n;q->limited=limited;
#ifndef _WIN32
    q->wholeDisk=root=="/";
#endif
    B stats[6]={initial.volume,initial.file,0,0,0,0};
    space(root,stats);
#ifndef _WIN32
    // One bounded query in the reader, never on the UI thread or per FSEvent.
    struct statfs fs{};
    if((stats[2]||stats[3])&&!statfs(root.c_str(),&fs)&&!strcmp(fs.f_fstypename,"apfs")){
        stats[5]=3; // unknown, including denial
        // Snapshots that hold space on the whole disk belong to its data volume.
        int fd=open(q->wholeDisk?dataVolume:root.c_str(),O_RDONLY|O_DIRECTORY|O_NOFOLLOW|O_CLOEXEC);
        if(fd>=0){
            attrlist al{};al.bitmapcount=ATTR_BIT_MAP_COUNT;al.commonattr=ATTR_CMN_RETURNED_ATTRS|ATTR_CMN_NAME;
            alignas(8) char buf[4096];
            int count=fs_snapshot_list(fd,&al,buf,sizeof(buf),0);
            if(count>=0)stats[5]=count?2:1;
            close(fd);
        }
    }
#endif
    if(fwrite(stats,1,sizeof(stats),stdout)!=sizeof(stats))return 3;
    q->normal.push_back({std::move(root),0,{},{}});
    std::thread([q]{U id;while(fread(&id,1,4,stdin)==4)q->set(id);std::_Exit(0);}).detach();
    std::vector<std::thread> threads;
    for(U i=0;i<n;++i)threads.emplace_back([q]{Batch b{*q};b.loop();});
    for(auto& t:threads)t.join();
    checkOrigin();
    q->send(nullptr,0);
    std::_Exit(0);
}
}
