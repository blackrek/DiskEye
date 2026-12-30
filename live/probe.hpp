#pragma once
#include "ui.hpp"
#ifndef _WIN32
#include <libproc.h>
#endif
namespace live {
B rss(U id=0){
#ifdef _WIN32
    HANDLE p=id?OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION|PROCESS_VM_READ,FALSE,id):GetCurrentProcess();
    PROCESS_MEMORY_COUNTERS m{};
    if(p)GetProcessMemoryInfo(p,&m,sizeof(m));if(p&&id)CloseHandle(p);return m.WorkingSetSize;
#else
    proc_taskinfo m{};proc_pidinfo(id?id:getpid(),PROC_PIDTASKINFO,0,&m,sizeof(m));return m.pti_resident_size;
#endif
}
extern "C" U live_pid();
extern "C" U live_workers();
struct Probe {
    std::atomic<bool> done{false};std::thread monitor;
    ~Probe(){finish();}
    void finish(){done=true;if(monitor.joinable())monitor.join();}
    bool cancelTest=false,cancelled=false,activeNav=false,activeStop=false,enabled=false,asked=false,entered=false,returned=false,switched=false;
    int historyPhase=0;
    U areas[7]{};
    U target=0,hovered=none; Path second;
    double begin=0,first=0,choose=0,nav=0,stop=0,sw=0,back=0;
    double maxGap=0,lastTick=0;B mem=0,child=0;
    // Where the time between two steps went: the previous step, waiting for the timer,
    // the tick, the frame. `worst` keeps the split of the longest gap.
    double parts[4]{},worst[4]{},left=0;
    void spent(double woke,double ticked,double drawn){
        parts[1]=left?woke-left:0;parts[2]=ticked-woke;parts[3]=drawn-ticked;
    }
    void init(){
        printf("{\"ready\":%llu}\n",(unsigned long long)rss());fflush(stdout);
        monitor=std::thread([this]{
            while(!done){
                auto id=live_pid();auto c=id?rss(id):0;
                child=std::max(child,c);mem=std::max(mem,c+rss());
                std::this_thread::sleep_for(std::chrono::milliseconds(4));
            }
        });
        begin=lastTick=stamp();
    }
    template<class Draw,class Save> bool step(UI& u,Draw draw,Save save){
        double now=stamp();
        if(now-lastTick>maxGap){maxGap=now-lastTick;memcpy(worst,parts,sizeof(worst));}
        lastTick=now;
        struct Leave{Probe& p;double from;~Leave(){p.left=stamp();p.parts[0]=p.left-from;}} leave{*this,now};

        if(now-begin>110000)std::_Exit(51);
        if(!u.ready||u.waiting)return false;
        if(!first&&u.info.total){
            first=stamp()-begin;
        }
        if(!asked&&!switched){
            for(auto& e:u.list)if(e.kind==1&&e.size){
                activeNav=!u.info.state;target=e.id;asked=true;choose=stamp();u.activate({Open,target});return false;
            }
        }else if(asked&&!entered&&u.info.root==target){
            entered=true;nav=stamp()-choose;choose=stamp();u.activate({Up});return false;
        }else if(entered&&!returned&&u.info.root==0){
            returned=true;back=stamp()-choose;
        }
        if(cancelTest&&returned&&!cancelled){
            activeStop=!u.info.state;
            double t=stamp();u.activate({Stop});draw();stop=stamp()-t;cancelled=true;return false;
        }
        if(!second.empty()&&!switched&&returned){
            activeStop=!u.info.state;
            double t=stamp();u.activate({Stop});draw();stop=stamp()-t;
            sw=stamp();u.start(second);switched=true;return false;
        }
        if(!u.info.state)return false;
#ifdef _WIN32
        char value[24]{};
        size_t used=0;
        const char* panel=!getenv_s(&used,value,sizeof(value),"DISK_STUDY_PANEL")&&used?value:nullptr;
#else
        const char* panel=std::getenv("DISK_STUDY_PANEL");
#endif
        if(panel){
            string name(panel);
#ifdef _WIN32
            if(name=="system"){
                if(!u.info.root){u.choose(issues,0,false);return false;}
                if(u.info.root!=issues)std::_Exit(91);
                // Synthetic counters on a temporary folder, no elevation.
                u.info.systemFlags=7;u.info.mftAllocated=3456000000ULL;
                u.info.shadowUsed=6371000000ULL;u.info.shadowAllocated=7200000000ULL;
                u.info.reserve=31000000;u.info.denied=18;u.info.errors=20;
                u.info.count=2;u.info.occupied=320000000000ULL;u.info.total=307000000000ULL;
                u.info.retry=2;u.info.recovered=30;u.info.retryCount=48;u.info.retryAfter=u.info.total;u.info.retryBefore=292000000000ULL;
                u.list.resize(2);u.list[0].id=filter+3;u.list[0].label="No access";u.list[0].extra=18;
                u.list[1].id=filter+2;u.list[1].label="Links";u.list[1].extra=2;
                draw();
                if(u.hit(48,u.top+195)!=Hit{Open,filter+3})std::_Exit(92);
            }else
#endif
            if(name=="balance"){
                if(balanceBytes(320729796608ULL)!="320.730 GB"||balanceBytes(291250454272ULL)!="291.250 GB"||
                   balanceBytes(29479342336ULL)!="29.479 GB"||balanceBytes(0)!="0 B")std::_Exit(88);
                if(!u.info.root){
                    if(!u.hasBalance())std::_Exit(86);
                    u.choose(u.info.denied?filter+3:issues,0,false);return false;
                }
                if(u.info.root==filter+3){
                    // Only aggregate categories leave this process. Never save a path.
                    for(auto& item:u.list){
                        const auto& p=item.label;
#ifdef _WIN32
                        const char* const prefixes[]={"C:\\Windows\\","C:\\Program Files\\","C:\\ProgramData\\","C:\\Users\\","C:\\$Recycle.Bin","C:\\System Volume Information"};
#else
                        const char* const prefixes[]={"/System/Volumes/Data/Users/","/System/Volumes/Data/private/","/System/Volumes/Data/Library/","/System/Volumes/Data/System/","/System/Volumes/Data/Applications/","/System/Volumes/Data/.Spotlight-V100"};
#endif
                        unsigned k=0;
                        while(k<6&&!p.starts_with(prefixes[k]))++k;
                        ++areas[k];
                    }
                    U end=u.info.page+U(u.list.size());
                    if(end<u.info.count&&!u.list.empty())u.choose(filter+3,end,false);
                    else u.choose(issues,0,false);
                    return false;
                }
                if(u.info.root!=issues||u.title.kind!=12)std::_Exit(87);
                draw();
                if(num(320729796608ULL)!="320,729,796,608")std::_Exit(89);
                for(U k=0;k<3;++k){
                    if(!u.point(32+k*((u.w-44)/3.+6),u.top+26)||u.hover!=Hit{Nothing,k})std::_Exit(90);
                    draw();
                }
                u.focus({});draw();
            }else if(name=="scroll"){
                if(u.info.count<=96||!u.hasList())std::_Exit(79);
                const double start=u.top+41;
                if(!historyPhase){
                    auto before=u.hit(u.w-65,start+10);
                    if(!u.wheel(39)||u.scrollY!=39)std::_Exit(80);
                    draw();
                    if(before==u.hit(u.w-65,start+10)||u.hit(u.w-5,start+10).cmd!=ScrollBar)std::_Exit(81);
                    u.grabBar(u.thumbY()+8);
                    if(!u.dragBar(start+u.viewport()+8))std::_Exit(82);
                    u.dragging=false;++historyPhase;return false;
                }
                if(u.fetch!=none)return false;
                draw();
                if(u.scrollY!=u.maxScroll()||u.list.back().id!=u.hit(u.w-65,u.h-u.foot-5).id||
                   u.info.root!=0||u.info.page==0)std::_Exit(83);
            }else if(name=="footer"){
                u.info.files=1361317;u.info.folders=291946;u.info.links=43218;u.info.errors=1534;
                draw();
                auto z=std::find_if(u.zones.begin(),u.zones.end(),[](auto& e){return e.second.cmd==Issues;});
                if(z==u.zones.end()||z->first.x+z->first.w>u.w-8||
                   u.hit(z->first.x+8,z->first.y+8).cmd!=Issues)std::_Exit(78);
            }else if(name=="history"){
                if(!historyPhase){++historyPhase;u.activate({Back});return false;}
                if(historyPhase==1){
                    if(u.info.root!=target)std::_Exit(62);
                    ++historyPhase;u.activate({Forward});return false;
                }
                if(u.info.root)std::_Exit(63);
            }else if(name=="hover"){
                if(!historyPhase){
                    auto found=std::find_if(u.arcs.begin(),u.arcs.end(),[](auto& e){return e.level==2&&e.kind==1&&e.b-e.a>.1;});
                    if(found==u.arcs.end())std::_Exit(64);
                    auto angle=(found->a+found->b)*3.141592653589793;
                    auto radius=(u.ringFrom(2)+u.ringTo(2))*.5;
                    u.point(u.cx+radius*std::sin(angle),u.cy-radius*std::cos(angle));
                    hovered=found->id;++historyPhase;return false;
                }
                // The core answers with the numbers of the folder under the pointer: three files, all of them read.
                if(u.info.spot!=hovered)return false;
                auto it=std::find_if(u.arcs.begin(),u.arcs.end(),[&](auto& e){return e.id==hovered;});
                if(it==u.arcs.end()||u.info.spotFiles!=3||u.info.spotBlocked)std::_Exit(98);
                auto t=u.context(u.hover);
                if(!t||t->item.id!=it->id||u.detail!=it->label||!u.pointing||
                    std::none_of(u.list.begin(),u.list.end(),[&](auto& e){return e.id==it->branch;}))std::_Exit(65);
                Stamp st{};
                FileAction folder(*t,true);
                if(!verifyContents(folder,st)||!st.files)std::_Exit(66);
                Stamp again;
                if(!verifyContents(folder,again)||!(again==st))std::_Exit(72);
                folder.cancelled=true;
                if(verifyContents(folder,again))std::_Exit(73);
                t->item.lo^=1;
                if(inspect(*t,st))std::_Exit(67);
                auto file=std::find_if(u.list.begin(),u.list.end(),[](auto& e){return e.kind==0;});
                if(file==u.list.end())std::_Exit(68);
                t=u.context({Open,file->id});
                if(!t||!inspect(*t,st))std::_Exit(69);
                string copied,shown;
                u.copyPath=[&](auto& p){copied=p;};u.reveal=[&](auto& p){shown=p;};
                u.invoke(CopyName,*t);u.invoke(ShowInFolder,*t);
                if(copied!=shown||!copied.ends_with("pagefile.sys"))std::_Exit(70);
                u.copyPath={};u.reveal={};
                for(bool permanent:{false,true}){
                    u.operation=std::make_shared<FileAction>(*t,permanent);
                    u.operation->state=Confirm;
                    u.confirm=[](auto&){return false;};
                    if(!u.advanceAction()||u.operation)std::_Exit(71);
                }
                draw();
            }else if(name=="home"){
                auto session=u.session;u.session=nullptr;draw();
#ifndef _WIN32
                // The choice of what a scan may read answers where it is drawn.
                for(int cmd:{LimitedMode,FullMode,Privacy}){
                    auto found=std::find_if(u.zones.begin(),u.zones.end(),[&](auto& zone){return zone.second.cmd==cmd;});
                    if(found==u.zones.end()||u.hit(found->first.x+8,found->first.y+8).cmd!=cmd)std::_Exit(96);
                }
#endif
                u.session=session;
            }else if(name=="volume"){
                // Use illustrative capacity values only for a hidden screenshot.
                u.info.occupied=362000000000ULL;u.info.available=150000000000ULL;
                for(auto& e:u.list)e.size=B(double(e.size)*307000000000./std::max<B>(1,u.info.size));
                for(auto& e:u.arcs)e.size=B(double(e.size)*307000000000./std::max<B>(1,u.info.size));
                u.info.size=u.info.total=307000000000ULL;u.info.errors=0;
                u.trail.clear();u.trail.push_back({"Disk",0});u.spread();draw();
                auto z=std::find_if(u.zones.begin(),u.zones.end(),[](auto& e){return e.second.cmd==Issues;});
                if(z==u.zones.end()||u.hit(z->first.x+8,z->first.y+8).cmd!=Issues)std::_Exit(84);
                // What the scan has not found is the last sector of the first ring. It leads to the balance, as the middle does.
                auto& rest=u.arcs.back();
                double angle=(rest.a+rest.b)*3.141592653589793,radius=(u.ringFrom(1)+u.ringTo(1))*.5;
                if(rest.kind!=unread||rest.b!=1||rest.size!=55000000000ULL||u.hit(u.cx,u.cy)!=Hit{Issues}||
                   u.hit(u.cx+radius*std::sin(angle),u.cy-radius*std::cos(angle))!=Hit{Open,issues})std::_Exit(97);
                u.activate({Open,issues});
                if(u.requested!=issues)std::_Exit(85);
            }else if(name=="path"){
                if(u.title.kind==1&&!u.list.empty()){
                    u.activate({Open,u.list.front().id});return false;
                }
                if(u.title.kind!=11||u.trail.size()<3)std::_Exit(60);
                auto parent=u.info.parent;
                u.activate({Up});
                if(u.requested!=parent)std::_Exit(61);
            }else if(name=="retry"){
                u.info.root=issues;u.info.denied=9;u.info.errors=9;u.info.count=1;
                u.title.kind=12;u.title.label="Skipped";u.trail.clear();
                u.info.retry=2;u.info.retryCount=6;u.info.recovered=4;u.info.newDenied=7;
                u.info.retryBefore=1230000000;u.info.retryAfter=2780000000;
                u.info.occupied=u.info.available=0;
                u.list.resize(1);u.list[0].id=filter+3;u.list[0].label="No access";u.list[0].extra=9;
                draw();
                if(u.hit(48,u.top+58)!=Hit{Open,filter+3})std::_Exit(93);
            }else if(name=="access"){
                u.info.root=filter+3;u.info.denied=2;u.info.errors=2;u.info.count=2;
                u.title.kind=14;u.title.label="No access";u.trail.clear();
                u.list.resize(2);
                for(int i=0;i<2;++i){
                    u.list[i].kind=3;u.list[i].id=U(i+1);u.list[i].extra=5;
#ifdef _WIN32
                    u.list[i].label=i?"C:\\Users\\Anna\\Documents":"C:\\System Volume Information";
#else
                    u.list[i].label=i?"/Users/anna/Documents":"/Library/Protected";
#endif
                }
                u.desc=u.list;draw();
            }else{
            if(!u.info.root){
                if(name=="issues"||name=="reason"){
                    if(!u.info.errors)std::_Exit(54);
                    u.activate({Issues});
                }else u.activate({Open,group});
                return false;
            }
            if(u.list.empty())std::_Exit(55);
            if((name=="links"&&u.title.kind==13)||(name=="reason"&&u.title.kind==12)){
                u.activate({Open,u.list.front().id});return false;
            }
            if(u.title.kind!=(name=="links"?8u:name=="groups"?13u:name=="issues"?12u:14u))std::_Exit(56);
            if(name=="links"){
                string copied,shown;
                u.copyPath=[&](const string& s){copied=s;};
                u.reveal=[&](const string& s){shown=s;};
                for(U i=0;i<std::min(U(u.rows),U(u.list.size()));++i){
                    auto copy=u.hit(u.w-65,u.top+60+i*39);
                    auto show=u.hit(u.w-165,u.top+60+i*39);
                    if(copy.cmd!=CopyPath||show.cmd!=Reveal)std::_Exit(57);
                    u.activate(copy);u.activate(show);
                    if(copied.empty()||copied!=u.list[i].label||shown!=copied)std::_Exit(58);
                }
                u.copyPath={};u.reveal={};
            }
            }
        }else if(u.info.root!=0)return false;
        if(cancelTest&&u.info.state==2&&returned&&cancelled){
            if(!u.info.total||!u.info.files)std::_Exit(53);
        }
        auto total=stamp()-begin;
        finish();save();
        auto& i=u.info;
        printf("{\"snapshot_status\":%u,\"denied_areas\":[%u,%u,%u,%u,%u,%u,%u],",
            U(i.snapshots),areas[0],areas[1],areas[2],areas[3],areas[4],areas[5],areas[6]);
        printf("\"occupied\":%llu,\"reserve\":%llu,\"free\":%llu,\"clone_saved\":%llu,\"clone_groups\":%u,\"partial\":%u,",
               (unsigned long long)i.occupied,(unsigned long long)i.reserve,(unsigned long long)i.available,(unsigned long long)i.cloneBytes,i.cloneGroups,i.partial);
        printf("\"disputed\":%u,\"checked\":%u,\"uncertain\":%u,\"verified_bytes\":%llu,\"previous_min\":%llu,"
               "\"replay\":[%u,%u,%u],\"reasons\":[%u,%u,%u,%u,%u,%u],",
               i.checked+i.uncertain,i.checked,i.uncertain,(unsigned long long)i.added,(unsigned long long)i.oldMin,
               i.replay[0],i.replay[1],i.replay[2],i.byKind[2],i.byKind[3],i.byKind[4],i.byKind[5],i.byKind[6],i.byKind[7]);
        printf("\"workers\":%u,\"active_nav\":%d,\"active_stop\":%d,",live_workers(),int(activeNav),int(activeStop));
        printf("\"first_ms\":%.3f,\"finish_ms\":%.3f,\"nav_ms\":%.3f,\"back_ms\":%.3f,"
               "\"max_gap_ms\":%.3f,\"gap_parts_ms\":[%.3f,%.3f,%.3f,%.3f],\"stop_ms\":%.3f,\"switch_ms\":%.3f,\"state\":%u,"
               "\"files\":%u,\"folders\":%u,\"logical\":%llu,\"bytes\":%llu,\"issues\":%u,\"denied\":%u,"
               "\"links\":%u,\"repeats\":%u,\"rss\":%llu,\"peak\":%llu,\"child_peak\":%llu}\n",
               first,total,nav,back,maxGap,worst[0],worst[1],worst[2],worst[3],stop,switched?total+begin-sw:0.,i.state,i.files,i.folders,
               (unsigned long long)i.logical,(unsigned long long)i.total,i.errors,i.denied,i.links,i.repeats,
               (unsigned long long)rss(),(unsigned long long)mem,(unsigned long long)child);
        fflush(stdout);return true;
    }
};
}
