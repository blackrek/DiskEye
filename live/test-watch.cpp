// Read-only driver. A separate process changes an isolated fixture.
#include <iostream>
#ifdef _WIN32
#include "win.cpp"
#else
#import <AppKit/AppKit.h>
#include <sys/resource.h>
#define main app_entry
#include "mac.mm"
#undef main
#endif
static double cpuMs(){
#ifdef _WIN32
    FILETIME a,b,k,u;
    GetProcessTimes(GetCurrentProcess(),&a,&b,&k,&u);
    auto ticks=[](FILETIME f){return B(f.dwHighDateTime)<<32|f.dwLowDateTime;};
    return double(ticks(k)+ticks(u))/10000.;
#else
    struct rusage r{};getrusage(RUSAGE_SELF,&r);
    auto ms=[](timeval t){return t.tv_sec*1000.+t.tv_usec/1000.;};
    return ms(r.ru_utime)+ms(r.ru_stime);
#endif
}
static int drive(Path path,Path second){
    UI ui;
    bool limited=false;
#ifndef _WIN32
    // DISK_STUDY_LIMITED: skip personal folders, as the window does for a whole disk of a Mac.
    limited=std::getenv("DISK_STUDY_LIMITED")!=nullptr;
    if(limited)ui.broad=[](const Path&){return true;};
#endif
    ui.start(path);
    auto snapshot=[&](double limit=12000){
        auto deadline=stamp()+limit;
        do{
            ui.tick();
            if(!ui.waiting&&!ui.seeking&&ui.ready&&ui.info.state==1)return;
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
        }while(stamp()<deadline);
        std::exit(51);
    };
    snapshot(limited?120000:12000);
    std::cout<<"ready"<<std::endl;
    int duration;
    while(std::cin>>duration){
        if(duration==-1){ui.start(second);snapshot();duration=0;}
        if(duration==-2){reader::live_dirty(ui.session,nullptr,0,1);duration=1500;}
        if(duration==-9){
            // A new scan comes back to the open folder and keeps the way back.
            auto before=ui.title.label;auto depth=ui.history.size();
            if(before.empty()||!ui.info.root||!depth)std::exit(54);
            // The scan of a small folder may end while the program still tells the reader what is open.
            for(int i=0;i<20;++i){
                ui.activate({Again});snapshot();
                if(ui.title.label!=before||ui.history.size()!=depth)std::exit(55);
            }
            ui.activate({Back});snapshot();
            if(ui.info.root||ui.title.label==before)std::exit(56);
            ui.activate({Forward});snapshot();
            if(ui.title.label!=before)std::exit(57);
            duration=0;
        }
        if(duration==-3){ui.activate({Open,ui.list.front().id});snapshot();duration=0;}
        if(duration==-5){live_hold(ui.session,1);duration=0;}
        if(duration==-6){live_hold(ui.session,0);duration=900;}
        if(duration==-7){
            ui.activate({Refine});snapshot();
            if(ui.info.detail.state<2)std::exit(52);
            duration=0;
        }
        if(duration==-8){
            bool found=false;
            for(auto& e:ui.list)if(e.kind==0||e.kind==8){ui.activate({Open,e.id});found=true;break;}
            if(!found)std::exit(53);
            snapshot();duration=0;
        }
        if(duration==-4){ui.activate({Home});snapshot();duration=0;}
        auto cpu=cpuMs(),start=stamp();int redraw=0;
        double latency=-1;
        while(stamp()-start<duration){
            if(ui.tick()){
                if(latency<0)latency=stamp()-start;
                ++redraw;
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(180));
        }
        double cost=cpuMs()-cpu;
        ui.choose(ui.requested,ui.page,false);snapshot();
        auto& i=ui.info;
        std::cout<<i.watch<<" "<<i.reads<<" "<<i.batches<<" "<<i.changes<<" "<<i.files<<" "
            <<i.folders<<" "<<i.links<<" "<<i.total<<" "<<i.logical<<" "<<i.errors<<" "<<i.root
            <<" "<<redraw<<" "<<latency<<" "<<cost<<" "<<rss()<<" "<<i.detail.state<<" "<<i.detail.checked<<" "<<i.detail.failed
            <<" "<<i.detail.count<<" "<<i.detail.extra<<" "<<i.cloneBytes<<" "<<i.cloneGroups<<" "<<i.partial
            <<" "<<i.fileLength<<" "<<i.occupied<<" "<<i.available<<std::endl;
    }
    ui.close();std::this_thread::sleep_for(std::chrono::milliseconds(200));return 0;
}
#ifdef _WIN32
int wmain(int argc,wchar_t** argv){
    if(argc==3&&Path(argv[1])==L"--reader")return reader::run(argv[2]);
    if(argc==3&&Path(argv[1])==L"--details")return reader::verify(argv[2],true);
    if(argc==3&&Path(argv[1])==L"--verify")return reader::verify(argv[2]);
    return argc==3?drive(argv[1],argv[2]):1;
}
#else
int main(int argc,char** argv){
    if(argc==4&&Path(argv[1])=="--reader"&&Path(argv[3])=="--limited")return reader::run(argv[2],true);
    if(argc==3&&Path(argv[1])=="--reader")return reader::run(argv[2]);
    if(argc==3&&Path(argv[1])=="--details")return reader::verify(argv[2],true);
    if(argc==3&&Path(argv[1])=="--verify")return reader::verify(argv[2]);
    @autoreleasepool{return argc==3?drive(argv[1],argv[2]):1;}
}
#endif
