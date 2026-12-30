// Included by verify.hpp inside namespace reader. Query metadata only.
struct Detail {B allocated=0,extra=0,length=0;U code=1,count=0;};
static_assert(sizeof(Detail)==32);
#ifdef _WIN32
static Detail describe(const Path& path,B device,B lo,B hi,U* links=nullptr){
    FileHandle f(path);
    if(f.h==INVALID_HANDLE_VALUE)return {};
    FileKey id;FILE_STANDARD_INFO st{};FILE_ATTRIBUTE_TAG_INFO attr{};
    if(!GetFileInformationByHandleEx(f.h,FileAttributeTagInfo,&attr,sizeof(attr))||
       attr.FileAttributes&(FILE_ATTRIBUTE_REPARSE_POINT|FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_OFFLINE|0x40000|0x400000)||
       !keyOf(f.h,id)||
       !GetFileInformationByHandleEx(f.h,FileStandardInfo,&st,sizeof(st)))return {};
    if(id.volume!=device||id.lo!=lo||id.hi!=hi||st.DeletePending||st.Directory||
       !st.NumberOfLinks||st.EndOfFile.QuadPart<0||st.AllocationSize.QuadPart<0)return {};
    // A small resident stream need not occupy a whole cluster.
    static thread_local std::vector<B> buf(512);
    while(!GetFileInformationByHandleEx(f.h,FileStreamInfo,buf.data(),DWORD(buf.size()*8))){
        auto err=GetLastError();
        // FAT32 and exFAT have no streams besides the content itself.
        if(unknownQuestion(err)){
            if(links)*links=st.NumberOfLinks;
            return {B(st.AllocationSize.QuadPart),0,B(st.EndOfFile.QuadPart),0,0};
        }
        if((err!=ERROR_MORE_DATA&&err!=ERROR_INSUFFICIENT_BUFFER&&err!=ERROR_BAD_LENGTH)||buf.size()>=131072)return {};
        buf.resize(buf.size()*2);
    }
    size_t at=0,left=buf.size()*8;
    constexpr size_t base=offsetof(FILE_STREAM_INFO,StreamName);
    B named=0;U count=0;bool found=false;
    for(;;){
        if(left<base)return {};
        auto& v=*reinterpret_cast<const FILE_STREAM_INFO*>(reinterpret_cast<const char*>(buf.data())+at);
        auto n=v.StreamNameLength;
        if(!n||n%2||n>left-base||v.StreamAllocationSize.QuadPart<0||v.StreamSize.QuadPart<0)return {};
        std::wstring_view name(v.StreamName,n/2);
        if(name==L"::$DATA"){
            if(found||v.StreamSize.QuadPart!=st.EndOfFile.QuadPart)return {};
            found=true;
        }else if(name.starts_with(L":")&&name.ends_with(L":$DATA")){
            B size=B(v.StreamAllocationSize.QuadPart);
            if(size>UINT64_MAX-named)return {};
            named+=size;++count;
        }else return {};
        auto step=v.NextEntryOffset;
        if(!step)break;
        if(step%8||step<base+n||step>left)return {};
        at+=step;left-=step;
    }
    B main=B(st.AllocationSize.QuadPart);
    if(!found||main>UINT64_MAX-named)return {};
    if(links)*links=st.NumberOfLinks;
    return {main+named,named,B(st.EndOfFile.QuadPart),0,count};
}
#else
static Detail describe(const Path& path,B device,B lo,B hi){
    struct stat st{};
    if(lstat(path.c_str(),&st)||!S_ISREG(st.st_mode)||(st.st_flags&SF_DATALESS))return {};
#pragma pack(push,4)
    struct Fields{U len;attribute_set_t returned;dev_t dev;B id;off_t logical,allocated,exclusive;};
#pragma pack(pop)
    Fields v{};attrlist al{};al.bitmapcount=ATTR_BIT_MAP_COUNT;
    al.commonattr=ATTR_CMN_RETURNED_ATTRS|ATTR_CMN_DEVID|ATTR_CMN_FILEID;
    al.fileattr=ATTR_FILE_TOTALSIZE|ATTR_FILE_ALLOCSIZE;
    al.forkattr=ATTR_CMNEXT_PRIVATESIZE;
    if(getattrlist(path.c_str(),&al,&v,sizeof(v),FSOPT_NOFOLLOW|FSOPT_ATTR_CMN_EXTENDED)||
       v.len!=sizeof(v)||(v.returned.commonattr&al.commonattr)!=al.commonattr||
       (v.returned.fileattr&al.fileattr)!=al.fileattr||!(v.returned.forkattr&ATTR_CMNEXT_PRIVATESIZE)||
       v.id!=lo||hi||B(v.dev)!=device||v.exclusive<0||v.allocated<0||v.logical<0)return {};
    return {B(v.allocated),B(v.exclusive),B(v.logical),0,0};
}
#endif
