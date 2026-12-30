#pragma once
// Separate read-only helper for conflicting directory entries. The pipe contains
// expected IDs and relative names. Only confirmed identities return a size.
namespace reader {
struct Answer {B bytes=0; U code=1,links=0;};
static_assert(sizeof(Answer)==16);
#ifdef _WIN32
struct FileHandle {
    HANDLE h;
    explicit FileHandle(const Path& p):h(CreateFileW(p.c_str(),FILE_READ_ATTRIBUTES,
        FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,nullptr,OPEN_EXISTING,
        FILE_FLAG_BACKUP_SEMANTICS|FILE_FLAG_OPEN_REPARSE_POINT|FILE_FLAG_OPEN_NO_RECALL,nullptr)){}
    ~FileHandle(){if(h!=INVALID_HANDLE_VALUE)CloseHandle(h);}
};
Answer inspectLink(const Path& path,B device,B lo,B hi){
    FileHandle f(path);
    if(f.h==INVALID_HANDLE_VALUE)return {0,GetLastError()==ERROR_ACCESS_DENIED?2u:1u};
    FILE_ID_INFO id{};FILE_STANDARD_INFO st{};FILE_ATTRIBUTE_TAG_INFO attr{};
    if(!GetFileInformationByHandleEx(f.h,FileAttributeTagInfo,&attr,sizeof(attr)))return {};
    if(attr.FileAttributes&(FILE_ATTRIBUTE_REPARSE_POINT|FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_OFFLINE|0x40000|0x400000))return {0,4};
    if(!GetFileInformationByHandleEx(f.h,FileIdInfo,&id,sizeof(id))||
       !GetFileInformationByHandleEx(f.h,FileStandardInfo,&st,sizeof(st)))return {};
    B actual[2];memcpy(actual,id.FileId.Identifier,sizeof(actual));
    if(id.VolumeSerialNumber!=device||actual[0]!=lo||actual[1]!=hi||st.DeletePending)return {0,3};
    if(st.AllocationSize.QuadPart<0||st.Directory||!st.NumberOfLinks)return {};
    return {B(st.AllocationSize.QuadPart),0,st.NumberOfLinks};
}
#else
Answer inspectLink(const Path& path,B device,B lo,B hi){
    struct stat st{};
    if(lstat(path.c_str(),&st))return {0,(errno==EACCES||errno==EPERM)?2u:1u};
    if(!S_ISREG(st.st_mode)||(st.st_flags&SF_DATALESS))return {0,4};
    if(B(st.st_dev)!=device||st.st_ino!=lo||hi||!st.st_nlink)return {0,3};
#pragma pack(push,4)
    struct Fields {U len;dev_t dev;B id;U links;off_t alloc;};
#pragma pack(pop)
    Fields r{};struct attrlist al{};al.bitmapcount=ATTR_BIT_MAP_COUNT;
    al.commonattr=ATTR_CMN_DEVID|ATTR_CMN_FILEID;
    al.fileattr=ATTR_FILE_LINKCOUNT|ATTR_FILE_ALLOCSIZE;
    if(getattrlist(path.c_str(),&al,&r,sizeof(r),FSOPT_NOFOLLOW)||r.len!=sizeof(r)||r.alloc<0)return {};
    if(r.id!=lo||B(r.dev)!=device||!r.links)return {0,3};
    return {B(r.alloc),0,r.links};
}
#endif
#include "detail.hpp"
int verify(Path root,bool detailed=false){
#ifdef _WIN32
    _setmode(_fileno(stdin),_O_BINARY);_setmode(_fileno(stdout),_O_BINARY);
    if(root.rfind(L"\\\\?\\",0)!=0)root=root.rfind(L"\\\\",0)==0?L"\\\\?\\UNC\\"+root.substr(2):L"\\\\?\\"+root;
    if(detailed&&(root.size()<7||root[5]!=L':'||GetDriveTypeW(root.substr(4,3).c_str())!=DRIVE_FIXED))return 2;
    FileHandle h(root);FILE_ID_INFO id{};
    if(h.h==INVALID_HANDLE_VALUE||!GetFileInformationByHandleEx(h.h,FileIdInfo,&id,sizeof(id)))return 2;
    B device=id.VolumeSerialNumber;
#else
    struct stat st{};
    if(lstat(root.c_str(),&st)||!S_ISDIR(st.st_mode))return 2;
    B device=B(st.st_dev);
#endif
    if(root.empty())return 2;
    if(root.back()!=sep)root.push_back(sep);
    B header[3];
    while(fread(header,1,sizeof(header),stdin)==sizeof(header)){
        auto n=header[2];
        if(!n||n>131072||n%sizeof(Path::value_type)||!(header[0]|header[1]))return 3;
        Path rel(size_t(n/sizeof(Path::value_type)),0);
        if(fread(rel.data(),1,n,stdin)!=n||rel.find(Path::value_type(0))!=Path::npos)return 3;
        for(size_t start=0;start<rel.size();){
            auto end=rel.find(sep,start);
            auto part=rel.substr(start,end-start);
            if(part.empty()||part==Path(1,'.')||part==Path(2,'.'))return 3;
#ifdef _WIN32
            if(part.find_first_of(L":/")!=Path::npos)return 3;
#endif
            if(end==Path::npos)break;
            start=end+1;
        }
        if(detailed){
            Path path=root+rel;
            auto parent=path.substr(0,path.rfind(sep)+1);
            Detail result=eligible(parent,0,0,true)?Detail{}:describe(path,device,header[0],header[1]);
            if(fwrite(&result,1,sizeof(result),stdout)!=sizeof(result)||fflush(stdout))return 4;
            continue;
        }
        auto result=inspectLink(root+rel,device,header[0],header[1]);
        if(fwrite(&result,1,sizeof(result),stdout)!=sizeof(result)||fflush(stdout))return 4;
    }
    return 0;
}
}
