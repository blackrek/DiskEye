
// Standalone test. Only names in a new, private temporary directory are modified.
#include <filesystem>
#include <fstream>
#include <cassert>
#ifdef _WIN32
#include "win.cpp"
#else
#import <AppKit/AppKit.h>
#define main app_entry
#include "mac.mm"
#undef main
#endif
namespace fs=std::filesystem;
static string utf8(const fs::path& p){
    auto s=p.u8string();return string(s.begin(),s.end());
}
static bool existsEntry(const fs::path& p){
    return fs::symlink_status(p).type()!=fs::file_type::not_found;
}
static Target object(const fs::path& folder,const fs::path& file,U kind){
    Target t{};
    t.root=folder.native();t.writable=true;t.item.kind=kind;
    t.item.label=utf8(file);
    reader::Identity identity{};
    assert(reader::identify(t.root,identity));
    t.device=identity.volume;t.source=identity.file;
#ifdef _WIN32
    reader::FileHandle f(file.native());
    reader::FileKey key;
    assert(reader::keyOf(f.h,key));
    t.item.lo=key.lo;t.item.hi=key.hi;
#else
    struct stat st{};assert(!lstat(file.c_str(),&st));t.item.lo=st.st_ino;
#endif
    return t;
}
static void writeSample(const fs::path& file){
    assert(!existsEntry(file));
    std::ofstream out(file,std::ios::binary);
    out<<string(4096,'q');out.close();assert(out);
}
static void intact(const fs::path& file){
    std::ifstream in(file,std::ios::binary);
    string content{std::istreambuf_iterator<char>(in),{}};
    assert(content==string(4096,'q'));
}
static void waitReady(UI& ui,U limit=15000);
static void cycle(const fs::path& folder,const fs::path& file,U kind,const fs::path& survivor={}){
    printf("trial %s\n",utf8(file.filename()).c_str());
    Target t=object(folder,file,kind);
    FileAction job(t,false);
    assert(verifyContents(job,job.before));
    if(kind==1){
        assert(!job.before.files);
        FileAction full(t,true);
        assert(verifyContents(full,full.before)&&full.before.files==2&&full.before.folders==1&&full.seen==2);
    }
    for(bool erase:{false,true}){
        FileAction other(t,erase);
        assert(verifyContents(other,other.before));
        if(kind==1)other.target.item.lo^=1;else ++other.before.links;
        assert(perform(other)==Stale&&other.reason==Gone);
        assert(existsEntry(file));
    }
    UI ui;ui.start(folder.native());waitReady(ui);
    auto initial=ui.session;
    auto row=std::find_if(ui.list.begin(),ui.list.end(),[&](auto& e){return e.label==utf8(file.filename());});
    assert(row!=ui.list.end());
    auto entry=ui.context({Open,row->id});
    assert(entry&&entry->writable&&entry->item.label==t.item.label&&entry->item.lo==t.item.lo&&entry->item.hi==t.item.hi);
    live_hold(ui.session,1);
    auto trash=std::make_shared<FileAction>(*entry,false);
    assert(verifyContents(*trash,trash->before));
#ifdef _WIN32
    {
        ComPtr<IShellItem> moved,parent;
        int result=executeAction(*trash,&moved);
        printf("trash result %d\n",result);
        assert(result==Finished&&moved&&!existsEntry(file));
        if(!survivor.empty())intact(survivor);
        PWSTR location=nullptr;
        assert(SUCCEEDED(moved->GetDisplayName(SIGDN_FILESYSPATH,&location)));
        auto saved=object(folder,location,kind);CoTaskMemFree(location);
        assert(saved.item.lo==t.item.lo&&saved.item.hi==t.item.hi);
        assert(SUCCEEDED(SHCreateItemFromParsingName(file.parent_path().c_str(),nullptr,IID_PPV_ARGS(&parent))));
        ComPtr<IFileOperation> op;
        assert(SUCCEEDED(CoCreateInstance(CLSID_FileOperation,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&op))));
        assert(SUCCEEDED(op->SetOperationFlags(FOF_SILENT|FOF_NOERRORUI|FOFX_EARLYFAILURE|FOF_RENAMEONCOLLISION)));
        assert(SUCCEEDED(op->MoveItem(moved.Get(),parent.Get(),file.filename().c_str(),nullptr)));
        assert(SUCCEEDED(op->PerformOperations()));
    }
#else
    int result=executeAction(*trash);
    Path moved=trash->destination;
    printf("trash result %d\n",result);
    assert(result==Finished&&!moved.empty()&&!existsEntry(file));
    if(!survivor.empty())intact(survivor);
    assert(!renamex_np(moved.c_str(),file.c_str(),RENAME_EXCL));
#endif
    // The fixture was restored by the harness only. Deliver the completed trash
    // operation to this snapshot. An unrelated filesystem edit must not trigger a rescan.
    trash->state=Finished;ui.operation=trash;waitReady(ui);
    assert(ui.session==initial&&ui.notice=="In the bin"&&ui.info.version==1&&ui.info.files==1&&ui.info.links==0);
    assert(ui.info.count==1&&ui.list.front().label=="keep"&&ui.info.errors==0&&ui.info.logical==4096);
    ui.close();
    assert(verifyContents(job,job.before));
    if(kind==1){intact(file/"sub"/"nested");intact(file/"direct");}
    if(!survivor.empty())intact(survivor);
    puts("trash map + restore OK");
    job.permanent=true;
    assert(verifyContents(job,job.before));
    int result2=perform(job);
    printf("erase result %d\n",result2);
    assert(result2==Finished&&!existsEntry(file));
    if(!survivor.empty())intact(survivor);
}
static bool makeLink(const fs::path& target,const fs::path& link,bool directory){
#ifdef _WIN32
    DWORD flags=directory?SYMBOLIC_LINK_FLAG_DIRECTORY:0;
    if(CreateSymbolicLinkW(link.c_str(),target.c_str(),flags|SYMBOLIC_LINK_FLAG_ALLOW_UNPRIVILEGED_CREATE))return true;
    if(CreateSymbolicLinkW(link.c_str(),target.c_str(),flags))return true;
    printf("symlink unavailable, code=%lu\n",GetLastError());return false;
#else
    return !symlink(target.c_str(),link.c_str());
#endif
}
static void waitReady(UI& ui,U limit){
    auto until=stamp()+limit;
    do{
        ui.tick();
        if(ui.ready&&ui.info.state==1&&!ui.waiting&&!ui.operation)return;
        std::this_thread::sleep_for(std::chrono::milliseconds(2));
    }while(stamp()<until);
    printf("not ready in %u ms: ready %d, state %d, waiting %d, operation %d, notice %s\n",limit,int(ui.ready),int(ui.info.state),
        int(bool(ui.waiting)),int(bool(ui.operation)),ui.notice.c_str());
    std::abort();
}
static void mapTrial(const fs::path& folder,const fs::path& control){
    auto branch=folder/"remove-tree";
    assert(fs::create_directories(branch/"child"));
    fs::create_hard_link(control,branch/"shared");
    writeSample(branch/"child"/"nested");
    auto last=folder/"last";
    writeSample(last);
    UI ui;
    ui.start(folder.native());waitReady(ui);
    auto initial=ui.session;
    assert(ui.info.files==4&&ui.info.folders==3&&ui.info.links==1&&ui.info.version==0);
    auto firstTotal=ui.info.total;
    auto byName=[&](string name){
        for(auto& row:ui.list)if(row.label==name)return row;
        std::abort();
    };
    auto keep=byName("keep").id;
    auto marker=control.parent_path()/"outside-change";
    auto erase=[&](const Item& e,const fs::path& path){
        auto target=ui.context({Open,e.id});
        assert(target&&target->writable&&target->item.label==utf8(path));
        ui.confirm=[&](const FileAction& action){
            return action.permanent&&action.target.item.label==utf8(path)&&action.target.root==folder.native();
        };
        auto old=ui.info.version;
        ui.invoke(Erase,*target);waitReady(ui);
        assert(ui.session==initial&&ui.notice=="Deleted"&&ui.info.version==old+1&&ui.info.pid==0);
        assert(!existsEntry(path));
        intact(control);
    };
    erase(byName("remove-tree"),branch);
    assert(ui.info.files==2&&ui.info.folders==1&&!ui.info.links&&!ui.info.repeats);
    assert(byName("keep").id==keep);
    assert(ui.info.total==byName("keep").size+byName("last").size);
    assert(ui.info.total<firstTotal);
    ui.activate({Open,byName("last").id});waitReady(ui);
    assert(ui.title.kind==11);
    erase(ui.list.front(),last);
    assert(ui.info.root==0&&ui.info.files==1&&ui.info.count==1&&ui.info.logical==4096);
    ui.activate({Open,keep});waitReady(ui);
    assert(ui.info.count==1&&ui.list.front().label=="control");
    assert(ui.info.size==ui.info.total&&ui.info.size>0);
    // Changes by the shell may arrive after the local command was already applied.
    writeSample(marker);
    auto until=stamp()+2800;
    do{
        ui.tick();
        if(ui.info.files==2&&ui.info.count==2&&ui.info.logical==8192)break;
        std::this_thread::sleep_for(std::chrono::milliseconds(20));
    }while(stamp()<until);
    assert(ui.session==initial&&ui.info.watch==1&&ui.info.version==2&&ui.info.files==2&&ui.info.count==2&&ui.info.logical==8192);
    intact(control);intact(marker);
    puts("map OK: one session, two deletions, external addition counted once");
    ui.close();assert(fs::remove(marker));
}
static void nestedLink(const fs::path& target,const fs::path& link){
#ifdef _WIN32
    // Junctions need no extra rights, unlike symbolic links.
    auto command=L"mklink /J \""+link.native()+L"\" \""+target.native()+L"\" >nul";
    assert(!_wsystem(command.c_str()));
#else
    assert(!symlink(target.c_str(),link.c_str()));
#endif
}
static Item rowNamed(UI& ui,const string& name){
    for(auto& row:ui.list)if(row.label==name)return row;
    printf("no row %s; state %d, files %u, rows %zu:",name.c_str(),int(ui.info.state),unsigned(ui.info.files),ui.list.size());
    for(auto& row:ui.list)printf(" %s",row.label.c_str());
    puts("");
    std::abort();
}
static void command(UI& ui,int what,const string& name){
    auto target=ui.context({Open,rowNamed(ui,name).id});
    assert(target&&target->writable);
    ui.confirm=[](const FileAction&){return true;};
    ui.invoke(what,*target);waitReady(ui);
}
// A link, a system file and a read-only file inside do not prevent deletion. The link's target survives.
static void mixedTrial(const fs::path& folder,const fs::path& survivor){
    auto stem=folder.filename().string()+"-mixed";
    auto make=[&]{
        auto dir=folder/stem;
        assert(fs::create_directories(dir/"sub"));
        writeSample(dir/"sub"/"file");writeSample(dir/"desktop.ini");writeSample(dir/"readonly");
        nestedLink(survivor.parent_path(),dir/"sub"/"jump");
        fs::permissions(dir/"readonly",fs::perms::owner_read);
#ifdef _WIN32
        assert(SetFileAttributesW((dir/"desktop.ini").c_str(),FILE_ATTRIBUTE_HIDDEN|FILE_ATTRIBUTE_SYSTEM));
#endif
        return dir;
    };
    auto dir=make();
    FileAction look(object(folder,dir,1),true);
    assert(verifyContents(look,look.before)&&look.before.files==3&&look.before.folders==1&&look.before.redirects==1);
    UI ui;ui.start(folder.native());waitReady(ui);
    assert(ui.info.errors==1);
    command(ui,Erase,stem);
    assert(ui.notice=="Deleted"&&!existsEntry(dir)&&ui.info.errors==0&&ui.info.files==1);
    intact(survivor);ui.close();
    dir=make();
    FileAction bin(object(folder,dir,1),false);
    const bool checked=verifyContents(bin,bin.before);
    const int state=checked?executeAction(bin):int(Checking);
    printf("mixed folder to the bin: state %d, reason %d, left %d\n",state,int(bin.reason),existsEntry(dir));
    assert(state==Finished&&!existsEntry(dir));
    intact(survivor);
    // Take the fixture back out of the bin and remove it.
    fs::path moved=fs::u8path(bin.destination);
    assert(existsEntry(moved));
    std::error_code ignored;
#ifdef _WIN32
    SetFileAttributesW((moved/"readonly").c_str(),FILE_ATTRIBUTE_NORMAL);
#endif
    fs::remove_all(moved,ignored);
#ifdef _WIN32
    // The bin keeps a separate record for each entry.
    auto record=moved.filename().native();
    assert(record.starts_with(L"$R"));record[1]=L'I';
    fs::remove(moved.parent_path()/record,ignored);
#endif
    intact(survivor);
    puts("mixed folder OK: link removed, target kept");
}
// The confirmation covers the content of a file. Other programs may touch its attributes meanwhile.
static void touchedTrial(const fs::path& folder){
    auto file=folder/(folder.filename().string()+"-touched");
    writeSample(file);
    Target t=object(folder,file,0);
    FileAction job(t,true),stale(t,true);
    assert(verifyContents(job,job.before)&&verifyContents(stale,stale.before));
    std::this_thread::sleep_for(std::chrono::milliseconds(30));
#ifdef _WIN32
    assert(SetFileAttributesW(file.c_str(),FILE_ATTRIBUTE_HIDDEN));
#else
    fs::permissions(file,fs::perms::owner_read|fs::perms::owner_write|fs::perms::owner_exec);
#endif
    Stamp now;
    assert(unchanged(job,now));
    // The same length, another content.
    {
        std::fstream out(file,std::ios::binary|std::ios::in|std::ios::out);
        out<<'w';out.close();assert(out);
    }
    assert(perform(stale)==Stale&&stale.reason==Gone&&existsEntry(file));
    FileAction last(t,true);
    assert(verifyContents(last,last.before)&&perform(last)==Finished&&!existsEntry(file));
    puts("touched file OK: attributes do not matter, content does");
}
// One refused deletion leaves the others available and brings no new scan.
static void busyTrial(const fs::path& folder,const fs::path& survivor){
    auto stem=folder.filename().string();
    auto busy=folder/(stem+"-busy"),next=folder/(stem+"-next");
    assert(fs::create_directory(busy)&&fs::create_directory(next));
    writeSample(busy/"held");writeSample(next/"file");
    UI ui;ui.start(folder.native());waitReady(ui);
    auto session=ui.session;
#ifdef _WIN32
    HANDLE held=CreateFileW((busy/"held").c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,0,nullptr);
    assert(held!=INVALID_HANDLE_VALUE);
    for(int what:{Trash,Erase}){
        command(ui,what,stem+"-busy");
        assert(ui.notice=="In use by another program"&&existsEntry(busy/"held"));
    }
    CloseHandle(held);
#else
    assert(!chflags((busy/"held").c_str(),UF_IMMUTABLE));
    command(ui,Erase,stem+"-busy");
    assert(ui.notice.starts_with("There is a protected file")&&existsEntry(busy/"held"));
    assert(!chflags((busy/"held").c_str(),0));
#endif
    command(ui,Erase,stem+"-next");
    assert(ui.session==session&&ui.notice=="Deleted"&&!existsEntry(next));
    command(ui,Erase,stem+"-busy");
    assert(ui.session==session&&ui.notice=="Deleted"&&!existsEntry(busy));
    intact(survivor);ui.close();
    puts("refusal OK: other deletions stay available");
}
// Only the check runs here. Nothing is passed to the deletion itself.
static void protectedTrial(){
    std::vector<fs::path> paths;
#ifdef _WIN32
    for(auto id:{FOLDERID_Profile,FOLDERID_LocalAppData,FOLDERID_Documents,FOLDERID_Windows,FOLDERID_ProgramFiles,FOLDERID_UserProfiles}){
        PWSTR p=nullptr;assert(SUCCEEDED(SHGetKnownFolderPath(id,0,nullptr,&p)));paths.push_back(p);CoTaskMemFree(p);
    }
    paths.push_back(paths[3]/"System32");
#else
    fs::path home=NSHomeDirectory().fileSystemRepresentation;
    paths={home,home/"Library",home/"Documents","/Applications","/Users","/System/Volumes/Data/Users"};
#endif
    for(auto& p:paths)for(bool permanent:{false,true}){
        FileAction look(object(p.parent_path(),p,1),permanent);
        bool allowed=verifyContents(look,look.before);
        if(allowed||look.reason!=Protected||look.seen){printf("%s allowed=%d reason=%d\n",utf8(p).c_str(),allowed,int(look.reason));std::abort();}
    }
    puts("protected folders OK");
}
#ifndef _WIN32
// The system volume and its data volume make one disk. /usr/local belongs to the data volume and
// is read in its place. Volumes mounted in /System/Volumes are named and none is opened.
static void disksTrial(){
    // The first pass over a large /usr/local takes long on a slow disk.
    UI ui;ui.start("/usr");waitReady(ui,120000);
    assert(rowNamed(ui,"local").kind==1&&!ui.info.byKind[5]);
    ui.start("/System/Volumes");waitReady(ui);
    assert(!ui.info.files&&rowNamed(ui,"Data").kind==5&&rowNamed(ui,"VM").kind==5);
    ui.close();
    puts("disks OK: data volume read in place, mounted volumes left closed");
}
#endif
static void trial(){
    setvbuf(stdout,nullptr,_IONBF,0);
    auto base=fs::canonical(fs::temp_directory_path());
#ifndef _WIN32
    assert(broadSource("/System/Volumes/Data","/Users/test"));
    assert(broadSource("/System/Volumes/Data/Users/test/","/Users/test"));
    assert(broadSource("/Users/test/Library","/Users/test"));
    assert(!broadSource("/Users/test/Downloads/project","/Users/test"));
    assert(!broadSource("/Users/test/Library-not","/Users/test"));
    for(auto name:{"Desktop","Documents","Downloads","Music","Movies","Pictures"}){
        assert(reader::privateFolder("/Users/test",name));
        assert(reader::privateFolder("/System/Volumes/Data/Users/test",name));
        assert(!reader::privateFolder("/Users/test/Source",name));
    }
    assert(reader::privateFolder("/Users/test/Library","Containers"));
    assert(!reader::privateFolder("/Users/test/Library","Caches"));
#endif
    auto folder=base/("diskeye-test-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    if(!fs::create_directory(folder))std::abort();
    printf("fixture %s\n",utf8(folder).c_str());
#ifndef _WIN32
    {
        auto hidden=folder/".Trash";
        assert(fs::create_directory(hidden));writeSample(hidden/"own");
        UI gate;
        gate.broad=[&](const Path& p){return p==folder.native();};
        bool savedFull=false;
        gate.rememberMode=[&](bool limited){savedFull=!limited;};
        gate.start(folder.native());waitReady(gate);
        assert(gate.limitedSession&&!gate.info.files&&gate.info.byKind[7]==1&&gate.info.denied==0);
        assert(gate.list.size()==1&&gate.list[0].extra==reader::skippedPrivate);
        writeSample(folder/"visible");
        auto until=stamp()+4500;
        while(stamp()<until&&gate.info.files!=1){gate.tick();std::this_thread::sleep_for(std::chrono::milliseconds(20));}
        assert(gate.info.files==1&&gate.info.byKind[7]==1);
        gate.start(hidden.native());waitReady(gate);
        assert(!gate.limitedSession&&gate.info.files==1&&!gate.info.byKind[7]);
        gate.close();gate.activate({FullMode});assert(savedFull&&!gate.session);
        gate.start(folder.native());waitReady(gate);
        assert(!gate.limitedSession&&gate.info.files==2&&!gate.info.byKind[7]);
        gate.close();gate.activate({LimitedMode});assert(!savedFull);
        assert(fs::remove(hidden/"own")&&fs::remove(hidden)&&fs::remove(folder/"visible"));
        puts("modes OK: limited, watched update, picked folder, full");
    }
#endif
    auto stem=folder.filename().string();
    auto external=folder/"keep";
    assert(fs::create_directory(external));
    auto survivor=external/"control";
    writeSample(survivor);
    auto file=folder/(stem+"-empty");
    std::ofstream(file,std::ios::binary).close();
    cycle(folder,file,0);
    auto branch=folder/(stem+"-tree");
    assert(fs::create_directories(branch/"sub"));
    writeSample(branch/"sub"/"nested");
    fs::create_hard_link(survivor,branch/"direct");
    cycle(folder,branch,1,survivor);
    auto hard=folder/(stem+"-hard");
    fs::create_hard_link(survivor,hard);
    cycle(folder,hard,8,survivor);
    assert(fs::hard_link_count(survivor)==1);
    for(bool dir:{false,true}){
        auto link=folder/(stem+(dir?"-symdir":"-symfile"));
        if(makeLink(dir?external:survivor,link,dir))cycle(folder,link,2,survivor);
    }
    touchedTrial(folder);
    mixedTrial(folder,survivor);
    busyTrial(folder,survivor);
    protectedTrial();
    mapTrial(folder,survivor);
    assert(fs::remove(survivor));assert(fs::remove(external));assert(fs::remove(folder));
#ifdef DISKEYE_LINK_FIXTURE
    #define AS_TEXT_(x) #x
#define AS_TEXT(x) AS_TEXT_(x)
    auto isolated=base/AS_TEXT(DISKEYE_LINK_FIXTURE);
    auto control=isolated/"keep"/"control";
    intact(control);
    FileAction nested(object(base,isolated,1),true);
    assert(verifyContents(nested,nested.before)&&nested.before.redirects);
    for(auto name:{"junction","symfile","symdir"}){
        auto alias=isolated/name;
        if(!existsEntry(alias))continue;
        assert((GetFileAttributesW(alias.c_str())&FILE_ATTRIBUTE_REPARSE_POINT)!=0);
        cycle(isolated,alias,2,control);
    }
#endif
}
// A disk with a simple file system: no second names, and the number of a file changes with its place.
static void simpleTrial(const fs::path& disk){
    auto folder=disk/"diskeye-actions";
    assert(fs::create_directory(folder));
    for(bool erase:{false,true})for(U kind:{0u,1u}){
        auto file=folder/(string(erase?"erase":"bin")+(kind?"-folder":"-file"));
        if(kind){fs::create_directory(file);writeSample(file/"inside");}else writeSample(file);
        writeSample(folder/"keep");
        UI ui;ui.start(folder.native());waitReady(ui);
        assert(ui.info.files==2&&!ui.info.links&&ui.info.logical==8192);
        auto row=std::find_if(ui.list.begin(),ui.list.end(),[&](auto& e){return e.label==utf8(file.filename());});
        assert(row!=ui.list.end());
        auto entry=ui.context({Open,row->id});
        assert(entry&&entry->writable);
        live_hold(ui.session,1);
        auto job=std::make_shared<FileAction>(*entry,erase);
        assert(verifyContents(*job,job->before));
        int state=executeAction(*job);
        if(!erase&&job->reason==NoBin){
            printf("no bin: %s\n",job->refusal().c_str());
            assert(state==Failed&&existsEntry(file));fs::remove_all(file);
        }else{
            assert(state==Finished&&!existsEntry(file));
            job->state=Finished;ui.operation=job;waitReady(ui);
            assert(ui.info.files==1&&ui.info.logical==4096);
        }
        intact(folder/"keep");ui.close();fs::remove(folder/"keep");
    }
    assert(fs::remove(folder));
    puts("simple disk OK");
}
#ifndef RECLAIM_TEST
#ifdef _WIN32
int wmain(int argc,wchar_t** argv){
    if(argc==3&&Path(argv[1])==L"--reader")return reader::run(argv[2]);
    setvbuf(stdout,nullptr,_IONBF,0);
    assert(SUCCEEDED(CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED)));
    if(argc==3&&Path(argv[1])==L"--simple")simpleTrial(argv[2]);else trial();
    CoUninitialize();
#else
int main(int argc,char** argv){
    if(argc>=3&&Path(argv[1])=="--reader")return reader::run(argv[2],argc==4&&Path(argv[3])=="--limited");
    setvbuf(stdout,nullptr,_IONBF,0);
    @autoreleasepool{
        if(argc==3&&Path(argv[1])=="--simple")simpleTrial(argv[2]);
        else{disksTrial();trial();}
    }
#endif
    return 0;
}
#endif
