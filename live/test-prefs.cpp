// Standalone test of the settings and of what the window draws. Files are written only inside a new temporary folder.
#include <set>
#include <filesystem>
#include <fstream>
#include <iostream>
#ifdef _WIN32
#include "win.cpp"
#else
#import <AppKit/AppKit.h>
#define main app_entry
#include "mac.mm"
#undef main
#endif
namespace fs=std::filesystem;
static int failures=0;
#define EXPECT(...) do{if(!(__VA_ARGS__)){std::cout<<"FAILED line "<<__LINE__<<": "<<#__VA_ARGS__<<std::endl;++failures;}}while(0)
static Path native(const fs::path& p){
#ifdef _WIN32
    return p.wstring();
#else
    return p.string();
#endif
}
// Tick until the condition holds, up to the given time.
template<class Done> static bool wait(UI& ui,Done done,double ms=12000){
    auto deadline=stamp()+ms;
    do{
        ui.tick();
        if(done())return true;
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }while(stamp()<deadline);
    return false;
}
static bool scanned(UI& ui){return ui.session&&ui.ready&&!ui.waiting&&ui.info.state==1;}
static void file(){
    Prefs p;p.start=FixedSource;p.low=true;p.refresh=false;p.otherUnits=true;p.exact=true;p.connect=true;p.theme=DarkTheme;
#ifdef _WIN32
    p.source={L"\\\\server\\share\\folder 100%",7,8,9,true,true};
#else
    p.source={"/Volumes/share/folder 100%\n",7,8,9,true,true};
#endif
    p.window={-40,25,1200,800,true};
    Prefs back;
    EXPECT(readPrefs(writePrefs(p),back)==LoadedFile);
    EXPECT(back==p);
    // Without a source there is nothing to connect to, and no path is kept.
    p.start=ShowDisks;
    EXPECT(readPrefs(writePrefs(p),back)==LoadedFile);
    EXPECT(back.source.empty()&&!back.connect&&back.otherUnits&&back.exact&&back.low&&!back.refresh);
    auto text=writePrefs(Prefs{});
    EXPECT(readPrefs(text.substr(0,text.size()-4),back)==DamagedFile&&back==Prefs{});
    EXPECT(readPrefs("diskeye 2\nstart 9\nend\n",back)==NewerFile&&back==Prefs{});
    EXPECT(readPrefs("diskeye 1\nstart 9\nend\n",back)==DamagedFile);
    EXPECT(readPrefs("diskeye 1\nstart 2\nsource 1 2 3 0 1 relative\nend\n",back)==DamagedFile&&back.start==ShowDisks);
}
#ifdef _WIN32
#include <shlwapi.h>
#pragma comment(lib,"shlwapi")
#endif
// A gigabyte as this system counts it.
constexpr B giga=systemBinary?1073741824:1000000000;
static void units(){
    // Counts of files in three digits.
    EXPECT(brief(0)=="0"&&brief(999)=="999"&&brief(9999)=="9,999"&&brief(10000)=="10.0K"&&brief(15600)=="15.6K");
    EXPECT(brief(99949)=="99.9K"&&brief(99950)=="100K"&&brief(318831)=="319K"&&brief(999499)=="999K"&&brief(999500)=="1.00M");
    EXPECT(brief(1549467)=="1.55M"&&brief(1650000)=="1.65M"&&brief(12345678)=="12.3M"&&brief(234567890)=="235M");
    binaryUnits=false;
    EXPECT(bytes(999)=="999 B"&&bytes(1500)=="1.5 KB"&&bytes(2000000000)=="2.0 GB");
    EXPECT(balanceBytes(320729796608ULL)=="320.730 GB");
    binaryUnits=true;
#ifdef _WIN32
    // What Explorer shows for the same numbers.
    EXPECT(bytes(0)=="0 B"&&bytes(1023)=="1023 B"&&bytes(1536)=="1.50 KB"&&bytes(5457285120ULL)=="5.08 GB"&&bytes(10726932480ULL)=="9.99 GB");
    EXPECT(bytes(69567275008ULL)=="64.7 GB"&&bytes(107266932480ULL)=="99.8 GB"&&bytes(448900624384ULL)=="418 GB"&&bytes(1800342073344ULL)=="1.63 TB");
    int wrong=0;
    for(B n=1025,i=0;n<(B(1)<<50);n+=n/977+(++i%7)*131){
        wchar_t shown[64];StrFormatByteSizeW(LONGLONG(n),shown,64);
        string digits;
        for(auto* c=shown;*c&&*c!=L' '&&*c!=0xa0;++c)digits+=*c==L','?'.':char(*c);
        string ours=bytes(n);
        wrong+=ours.substr(0,ours.find(' '))!=digits;
    }
    EXPECT(!wrong);
    EXPECT(bytes(1047527424)=="999 MB"&&bytes(1072693248)=="0.99 GB"&&bytes(1073741824)=="1.00 GB");
    EXPECT(balanceBytes(320729796608ULL)=="298.703 GB");
#else
    EXPECT(bytes(1023)=="1023 B"&&bytes(1536)=="1.5 KiB"&&bytes(2147483648ULL)=="2.0 GiB");
    EXPECT(balanceBytes(320729796608ULL)=="298.703 GiB");
#endif
    binaryUnits=systemBinary;
}
static void store(const fs::path& folder){
    auto name=native(folder/"nested"/"settings.txt");
    Prefs p;p.otherUnits=true;p.start=SystemDisk;
    {
        Store first(name);
        EXPECT(first.take(3000).has_value());
        first.save(p);
        EXPECT(first.flush(3000));
    }
    Store second(name);
    auto loaded=second.take(3000);
    EXPECT(loaded&&*loaded==p);
    // A file of a newer version is left as it is.
    {std::ofstream out(fs::path(name),std::ios::binary);out<<"diskeye 7\nfuture 1\nend\n";}
    Store third(name);
    EXPECT(third.take(3000).has_value()&&third.newer());
    third.save(p);third.flush(500);
    std::ifstream in{fs::path(name),std::ios::binary};string kept((std::istreambuf_iterator<char>(in)),{});
    EXPECT(kept=="diskeye 7\nfuture 1\nend\n");
}
// The language of the window: the wish of the system, the choice of the user and a file beside the settings.
static void languages(const fs::path& folder){
    auto best=[](std::vector<string> tags){preferred=std::move(tags);return bestTongue();};
    EXPECT(best({})=="en"&&best({"xx-YY","de"})=="en"&&best({"xx","RU-ru","en-US"})=="ru"&&best({"en-GB","ru"})=="en");
    // Every built-in language has a name, units and separators of its own.
    for(auto& w:builtIn){
        speak(w.code);
        EXPECT(*w.text&&digits.units.size()==6&&digits.units1024.size()==6&&!digits.point.empty());
        EXPECT(num(1234567)=="1"+digits.group+"234"+digits.group+"567"&&decimals(2.5,1)=="2"+digits.point+"5");
    }
    speak("ru");
    EXPECT(digits.group==" "&&digits.point==","&&string(T.close)!=builtIn[0].text&&percent(.025)=="2,5 %");
    // Values may hold anything: only the names in the text itself are replaced.
    EXPECT(say("{a} {b} {c}",{{"a","{b}"},{"b","1"}})=="{b} 1 {c}");
    // A translator puts a file beside the settings. What it does not have stays English, and a mistake in it does no harm.
    auto home=folder/"tongues";fs::create_directories(home/"lang");
    auto write=[&](const char* name,const string& text){std::ofstream out(home/"lang"/name,std::ios::binary);out<<text;};
    write("xx-AA.txt","\xef\xbb\xbf# note\nlanguage = Testish\r\nnumber = 1.234,5\r\nused =  Gebraucht \nask_admin = a\\nb\nnothing = x\nno text\nfree =\ndisk_free = {size} there");
    write("en.txt","language = English\nstop = Halt\nunits = a b\nnumber = 5\n");
    write("a_b.txt","language = Bad name\n");write("de.md","language = Not a text\n");
    preferred={"xx-ZZ"};
    UI ui;ui.store=std::make_unique<Store>(native(home/"settings.txt"));
    int renamed=0,answer=-1,current=-1;std::vector<string> offered;
    ui.renamed=[&]{++renamed;};
    ui.choice=[&](const std::vector<string>& items,int now,double,double){offered=items;current=now;return answer;};
    EXPECT(wait(ui,[&]{return !ui.store->loading();},3000));
    EXPECT(renamed==1&&string(T.used)=="Gebraucht"&&string(T.free)=="Free"&&string(T.ask_admin)=="a\nb"&&tongueName("xx-AA")=="Testish");
    EXPECT(num(1234)=="1.234"&&decimals(2.5,1)=="2,5"&&say(T.disk_free,{{"size","1"}})=="1 there"&&digits.units[0]=="B");
    ui.activate({Settings});ui.activate({SetLanguage});
    EXPECT(offered.size()==std::size(builtIn)+2&&current==0&&offered[1]=="English"&&offered.back()=="Testish"&&renamed==1);
    answer=1;ui.activate({SetLanguage});
    EXPECT(renamed==2&&ui.prefs.language=="en"&&string(T.stop)=="Halt"&&digits.units[1]=="KB"&&num(1234)=="1,234");
    ui.activate({SetCount});ui.activate({ResetPrefs});
    EXPECT(ui.prefs.language=="en"&&!ui.prefs.exact&&current==0);
    ui.activate({SetLanguage});EXPECT(current==1&&renamed==2);
    EXPECT(ui.store->flush(3000));
    Prefs kept;
    EXPECT(loadFile(native(home/"settings.txt"),kept)==LoadedFile&&kept.language=="en");
    answer=0;ui.activate({SetLanguage});
    EXPECT(ui.prefs.language.empty()&&string(T.used)=="Gebraucht");
    EXPECT(readPrefs("diskeye 1\nlanguage ../x\nend\n",kept)==LoadedFile&&kept.language.empty());
    EXPECT(!tongueCode("x")&&!tongueCode("-xx")&&!tongueCode("x/y")&&tongueCode("zh-Hans-CN"));
    // The rest of the test is in English. A code without a file gives the wish of the system.
    ui.store->flush(3000);added.clear();preferred.clear();speak("xx-AA");
    EXPECT(string(T.used)=="Used"&&string(T.stop)=="Stop");
}
static void panel(const fs::path& folder){
    UI ui;
    ui.store=std::make_unique<Store>(native(folder/"panel.txt"));
    EXPECT(wait(ui,[&]{return !ui.store->loading();},3000));
    int answer=-1;std::vector<string> offered;
    ui.choice=[&](const std::vector<string>& items,int,double,double){offered=items;return answer;};
    ui.activate({Settings});
    EXPECT(ui.settingsOpen);
    answer=1;ui.activate({SetUnit});
    EXPECT(ui.prefs.otherUnits&&binaryUnits!=systemBinary&&offered.size()==2);
    ui.activate({SetLoad});
    EXPECT(ui.prefs.low);
    ui.activate({SetLive});
    EXPECT(!ui.prefs.refresh);
    ui.activate({SetCount});EXPECT(ui.prefs.exact);
    ui.activate({SetCount});EXPECT(!ui.prefs.exact);
    // The command in the menu of folders is asked for anew each time the settings open. It is not a part of the settings file.
    bool there=true;
    ui.menuShown=[&]{return there;};ui.showMenu=[&](bool on){there=on;};
    ui.activate({Settings});ui.activate({Settings});EXPECT(ui.settingsOpen&&ui.menuOn);
    ui.activate({SetFolders});EXPECT(!there&&!ui.menuOn);
    ui.activate({SetFolders});EXPECT(there&&ui.menuOn);
    answer=-1;ui.activate({SetStart});
    EXPECT(ui.prefs.start==ShowDisks&&offered.size()==4);
    answer=FixedSource;ui.activate({SetStart});
    EXPECT(ui.prefs.start==FixedSource&&ui.prefs.source.empty());
    // A folder for the start: the last line of the list opens the folder dialog.
    auto target=folder/"target";fs::create_directory(target);
    ui.pickSource=[&](Path& out){out=native(target);return true;};
    answer=int(ui.drives.size());ui.activate({PickTarget});
    EXPECT(wait(ui,[&]{return !ui.fixing;},3000));
    EXPECT(ui.prefs.source.path==native(target)&&ui.prefs.source.verified&&!ui.targetFailed);
    ui.pickSource=[&](Path& out){out=native(folder/"missing");return true;};
    ui.activate({PickTarget});
    EXPECT(wait(ui,[&]{return !ui.fixing;},3000));
    EXPECT(ui.targetFailed&&ui.prefs.source.path==native(target));
    EXPECT(ui.store->flush(3000));
    Prefs saved;EXPECT(loadFile(native(folder/"panel.txt"),saved)==LoadedFile&&saved==ui.prefs);
    auto before=ui.prefs;
    ui.activate({ResetPrefs});
    EXPECT(ui.prefs==Prefs{}&&binaryUnits==systemBinary&&ui.undo);
    ui.activate({UndoPrefs});
    EXPECT(ui.prefs==before&&binaryUnits!=systemBinary&&!ui.undo);
    ui.key(4);
    EXPECT(!ui.settingsOpen);
    ui.activate({Settings});ui.activate({ResetPrefs});ui.activate({Settings});
    EXPECT(ui.store->flush(3000));
    binaryUnits=systemBinary;live_load(0);
}
// What opens at the start for each choice in the settings.
#ifdef _WIN32
// The command in the menu of folders. The keys are made inside a key of the test, not where File Explorer looks.
static void folderMenu(){
    namespace menu=folder_menu;
    const Path own=L"Software\\DiskEye-test-"+std::to_wstring(GetCurrentProcessId());
    menu::classes=own+L"\\";
    const Path place=menu::places[0],line=place+L"\\command";
    menu::refresh(L"Open");EXPECT(!menu::on());
    EXPECT(menu::add(L"Open")&&menu::on()&&menu::value(place)==L"Open");
    for(auto each:menu::places)EXPECT(menu::value(Path(each)+L"\\command")==menu::command(menu::program()));
    menu::refresh(L"Other");EXPECT(menu::value(place)==L"Other");
    // Another copy keeps the command while it exists. After it has gone, this one takes the command over.
    wchar_t windows[MAX_PATH];GetWindowsDirectoryW(windows,MAX_PATH);
    auto other=menu::command(Path(windows)+L"\\explorer.exe");
    menu::put(line,nullptr,other);menu::refresh(L"Third");
    EXPECT(menu::value(line)==other&&menu::value(place)==L"Other");
    menu::put(line,nullptr,menu::command(Path(windows)+L"\\no such program.exe"));menu::refresh(L"Third");
    EXPECT(menu::value(line)==menu::command(menu::program())&&menu::value(place)==L"Third");
    menu::off();EXPECT(!menu::on());
    for(auto each:menu::places)EXPECT(menu::value(Path(each)+L"\\command").empty());
    RegDeleteTreeW(HKEY_CURRENT_USER,own.c_str());
    // What the program gets for a folder, a disk and a share.
    auto given=[](const wchar_t* path){
        auto text=menu::command(L"C:\\a b\\DiskEye.exe");text.replace(text.find(L"%V"),2,path);
        int n=0;auto list=CommandLineToArgvW(text.c_str(),&n);
        Path got=n==2?menu::argument(list[1]):L"";LocalFree(list);return got;
    };
    for(auto path:{L"C:\\",L"C:\\a b\\c",L"\\\\server\\share\\"})EXPECT(given(path)==path);
}
#endif
// Words are readable on their ground in both themes, and the window follows the system or the settings.
static void themes(){
    struct Pair{const char* name;Tint words,ground;};
    const Tint letters{white,white};
    const Pair pairs[]={{"ink",ink,paper},{"ink on a bar",ink,pane},{"ink, chosen",ink,selected},{"ink, row",ink,lit},{"muted",muted,paper},{"muted on a bar",muted,pane},
        {"blue",blue,paper},{"blue, chosen",blue,selected},{"deep",deep,paper},{"violet",violet,paper},{"violet, row",violet,lit},{"amber",amber,paper},
        {"red",red,paper},{"red on red",red,blush},{"red, pointed",red,deepBlush},{"button",letters,solid},{"button, pointed",letters,deepSolid},{"danger",letters,danger},{"danger, pointed",letters,deepDanger},
        {"amber sign",amber,selected},{"violet sign",violet,selected},{"red sign",red,selected},
        {"hint",letters,bubble},{"not on the map",blankName,blank}};
    auto contrast=[](int a,int b){double x=luminance(a),y=luminance(b);return (std::max(x,y)+.05)/(std::min(x,y)+.05);};
    for(bool night:{false,true})for(auto& p:pairs){
        dark=night;
        double got=contrast(p.words,p.ground);
        if(got<4.5){std::cout<<"FAILED contrast of "<<p.name<<(night?" (dark): ":": ")<<got<<std::endl;++failures;}
    }
    dark=false;
    UI ui;int dressed=0;
    ui.dressed=[&]{++dressed;};
    ui.wear();EXPECT(!dark&&dressed==1);
    ui.systemDark=true;ui.wear();ui.wear();EXPECT(dark&&int(paper)==paper.night&&dressed==2);
    int answer=LightTheme;
    ui.choice=[&](const std::vector<string>& items,int,double,double){EXPECT(items.size()==3);return answer;};
    ui.activate({SetTheme});EXPECT(!dark&&dressed==3&&ui.usual().theme==LightTheme);
    ui.systemDark=false;ui.wear();EXPECT(!dark&&dressed==3);
    answer=DarkTheme;ui.activate({SetTheme});EXPECT(dark&&dressed==4);
    answer=SystemTheme;ui.activate({SetTheme});EXPECT(!dark&&dressed==5);
}
#ifdef _WIN32
// A folder reads the same in each of the three ways. FAT32, exFAT and simple servers do not answer the first one.
static void listings(const fs::path& folder){
    auto at=folder/"listings";fs::create_directories(at/"inside");
    for(int i=0;i<900;++i)std::ofstream(at/(std::to_string(i)+" a file with a name of some length.bin"),std::ios::binary)<<string(size_t(i)*7,'x');
    HANDLE h=CreateFileW(at.c_str(),FILE_LIST_DIRECTORY,7,nullptr,OPEN_EXISTING,FILE_FLAG_BACKUP_SEMANTICS,nullptr);
    EXPECT(h!=INVALID_HANDLE_VALUE&&reader::severalNames(h));
    using Line=std::tuple<Path,DWORD,DWORD,B,B,B,B>;
    std::set<Line> seen[3];
    std::vector<B> block(8192);
    for(U way=0;way<3;++way){
        U used=way;
        EXPECT(!reader::listFolder(h,block,used,[&](const reader::FolderEntry& e){
            seen[way].insert({Path(e.name),e.attributes,e.tag,e.allocated,e.length,way<2?e.lo:0,e.hi});
            EXPECT(way==2?!e.lo:e.lo!=0);return true;
        })&&used==way);
    }
    EXPECT(seen[0].size()==901&&seen[0]==seen[1]&&seen[2].size()==901);
    auto a=seen[0].begin();
    for(auto& line:seen[2]){EXPECT(std::get<0>(line)==std::get<0>(*a)&&std::get<4>(line)==std::get<4>(*a)&&std::get<3>(line)==std::get<3>(*a));++a;}
    int some=0;U used=0;
    EXPECT(!reader::listFolder(h,block,used,[&](const reader::FolderEntry&){return ++some<3;})&&some==3);
    reader::FileKey key;reader::Identity old;
    EXPECT(reader::keyOf(h,key)&&reader::identify(at.wstring(),old)&&key.lo==old.file&&U(key.volume)==U(old.volume));
    CloseHandle(h);
}
#endif
// Two fingers: the start of the way chooses between the list and the history for the whole gesture.
static void strokes(){
    Stroke down;
    EXPECT(!down.move(.5,2)&&down.axis==Stroke::Unknown);
    EXPECT(down.move(.5,2)==4&&down.axis==Stroke::Along);
    EXPECT(down.move(40,1)==1&&down.axis==Stroke::Along);
    Stroke across;
    EXPECT(!across.move(-2,.5)&&!across.move(-2,1)&&across.axis==Stroke::Across);
    EXPECT(!across.move(0,30));
    Stroke slanted;
    EXPECT(slanted.move(4,-3)==-3&&slanted.axis==Stroke::Along);
    UI ui;
    EXPECT(!ui.leads(Back)&&!ui.leads(Forward));
    ui.info.root=3;EXPECT(ui.leads(Back)&&!ui.leads(Forward));
    ui.future.push_back({1,0,0,{}});EXPECT(ui.leads(Forward));
    ui.waiting=true;EXPECT(!ui.leads(Back)&&!ui.leads(Forward));
    // From the settings there is only the way back to the map.
    ui.settingsOpen=true;EXPECT(ui.leads(Back)&&!ui.leads(Forward));
    ui.activate({Forward});EXPECT(ui.settingsOpen);
    ui.activate({Back});EXPECT(!ui.settingsOpen&&ui.future.size()==1);
}
static void launch(const fs::path& folder){
    auto name=native(folder/"launch.txt");
    auto source=folder/"source";fs::create_directories(source/"inside");
    {std::ofstream out(source/"inside"/"data.bin",std::ios::binary);out<<string(70000,'x');}
    {
        // The choice made in the window is remembered when the last source is asked for.
        UI ui;ui.store=std::make_unique<Store>(name);
        EXPECT(wait(ui,[&]{return !ui.store->loading();},3000));
        int answer=LastSource;
        ui.choice=[&](const std::vector<string>&,int,double,double){return answer;};
        ui.activate({SetStart});
        EXPECT(ui.prefs.start==LastSource&&ui.prefs.source.empty());
        ui.start(native(source),true);
#ifndef _WIN32
        // A reader that ends early must not take the window with it.
        struct sigaction pipe{};
        EXPECT(!sigaction(SIGPIPE,nullptr,&pipe)&&pipe.sa_handler==SIG_IGN);
#endif
        EXPECT(wait(ui,[&]{return scanned(ui)&&!ui.remembering&&!ui.picked;}));
        EXPECT(ui.prefs.source.path==native(source)&&ui.prefs.source.verified);
        // A path given from outside is opened once and is not remembered.
        ui.start(native(source/"inside"));
        EXPECT(wait(ui,[&]{return scanned(ui);}));
        EXPECT(ui.prefs.source.path==native(source));
        ui.close();EXPECT(ui.store->flush(3000));
    }
    {
        UI ui;ui.store=std::make_unique<Store>(name);ui.autostart=true;
        EXPECT(wait(ui,[&]{return scanned(ui);}));
        EXPECT(ui.path==native(source)&&ui.info.files==1&&ui.startNote==Looking);
        ui.close();
    }
    fs::rename(source,folder/"moved");
    {
        UI ui;ui.store=std::make_unique<Store>(name);ui.autostart=true;
        EXPECT(wait(ui,[&]{return ui.startNote!=Looking;},5000));
        EXPECT(!ui.session&&ui.startNote==NoFolder);
        // Another folder under the same name is not the remembered one.
        fs::create_directory(source);
        ui.activate({TryAgain});
        EXPECT(wait(ui,[&]{return !ui.lookup&&ui.startNote!=Looking;},5000));
        EXPECT(!ui.session&&ui.startNote==Replaced);
        fs::remove(source);fs::rename(folder/"moved",source);
        ui.activate({TryAgain});
        EXPECT(wait(ui,[&]{return scanned(ui);}));
        // The user's own choice is newer than a pending answer.
        ui.close();ui.openRemembered();ui.activate({Settings});
        EXPECT(!ui.lookup&&!ui.session);
        ui.activate({Settings});
        // A named source without a path starts nothing.
        ui.prefs.start=FixedSource;ui.prefs.source={};ui.openRemembered();
        EXPECT(!ui.session&&ui.startNote==NoTarget);
        // A network source waits for the user.
        ui.prefs.source.path=native(source);ui.prefs.source.network=true;ui.openRemembered();
        EXPECT(!ui.session&&!ui.lookup&&ui.startNote==AskNetwork);
        ui.activate({Connect});
        EXPECT(wait(ui,[&]{return scanned(ui);}));
        ui.close();
    }
}
// The switch of updates after the scan, and the reduced load.
static void behaviour(const fs::path& folder){
    auto source=folder/"watched";fs::create_directory(source);
    {std::ofstream out(source/"one.bin",std::ios::binary);out<<string(5000,'x');}
    UI ui;ui.prefs.refresh=false;ui.prefs.low=true;ui.applyPrefs();
    ui.start(native(source));
    EXPECT(wait(ui,[&]{return scanned(ui);}));
    EXPECT(ui.info.watch==2&&ui.info.files==1&&live_workers()==1);
    // A wide window remembers whether the list is shown. A narrow one only swaps the map and the list.
    ui.layout(960,660);EXPECT(ui.side&&ui.hasList());
    ui.activate({Details});ui.layout(960,660);
    EXPECT(ui.prefs.listHidden&&!ui.side&&!ui.hasList());
    ui.layout(560,660);ui.activate({Details});ui.layout(560,660);
    EXPECT(ui.prefs.listHidden&&ui.compactList&&ui.hasList());
    ui.layout(960,660);EXPECT(!ui.compactList&&!ui.hasList());
    ui.activate({Details});ui.layout(960,660);
    EXPECT(!ui.prefs.listHidden&&ui.side&&ui.hasList());
    {std::ofstream out(source/"two.bin",std::ios::binary);out<<string(5000,'x');}
    EXPECT(!wait(ui,[&]{return ui.info.files==2;},1200));
    // Turned on, the map catches up with what changed meanwhile.
    ui.activate({SetLive});
    EXPECT(wait(ui,[&]{return ui.info.files==2&&ui.info.watch==1;},20000));
    {std::ofstream out(source/"three.bin",std::ios::binary);out<<string(5000,'x');}
    EXPECT(wait(ui,[&]{return ui.info.files==3;},20000));
    ui.activate({SetLive});
    EXPECT(wait(ui,[&]{return ui.info.watch==2;},3000));
    ui.close();ui.prefs=Prefs{};ui.applyPrefs();
}
// A server that went silent: the reading never answers. The window goes on, "Stop" works at once, and another folder opens.
static void silence(const fs::path& folder){
    auto source=folder/"silent-server",other=folder/"after-silence";
    fs::create_directory(source);fs::create_directory(other);
    {std::ofstream out(other/"one.bin",std::ios::binary);out<<string(5000,'x');}
    UI ui;ui.start(native(source));
    double longest=0;
    for(auto end=stamp()+700;stamp()<end;std::this_thread::sleep_for(std::chrono::milliseconds(5))){
        double from=stamp();ui.tick();longest=std::max(longest,stamp()-from);
    }
    EXPECT(ui.session&&!ui.info.state&&longest<100);
    double from=stamp();ui.activate({Stop});
    EXPECT(wait(ui,[&]{return ui.info.state==2;},5000)&&stamp()-from<1000);
    ui.start(native(other));
    EXPECT(wait(ui,[&]{return scanned(ui);})&&ui.info.files==1);
    from=stamp();ui.close();EXPECT(stamp()-from<1000);
}
static int silentReader(){std::this_thread::sleep_for(std::chrono::seconds(20));return 1;}
// A surface that draws nothing and remembers the words. A letter is as wide on Windows as on a Mac,
// so the places of the controls can be checked with numbers.
struct Blank{
    std::vector<string> words;
    void box(demo::Rect,int){}
    void text(const string& v,demo::Rect,int,int,bool,int){words.push_back(v);}
    void polygon(demo::Point*,int,int,bool){}
    double textWidth(const string& v,int size){double n=0;for(unsigned char c:v)n+=(c&192)!=128;return n*size*.55;}
    bool wrote(const string& v)const{return std::find(words.begin(),words.end(),v)!=words.end();}
};
// The row of disks first drops the free space, then takes the short names, then hides what does not fit.
static void row(const fs::path& folder){
    auto source=folder/"row";fs::create_directories(source/"sub");
    {std::ofstream out(source/"sub"/"one.bin",std::ios::binary);out<<string(5000,'x');}
    UI ui;
    int asked=0;
    ui.sizeDisks=[&]{++asked;};
    ui.drives.push_back({native(source),"System (C:)","C:",144*giga,true});
    ui.drives.push_back({native(folder/"d"),"Archive (D:)","D:",665*giga,true});
    ui.drives.push_back({native(folder/"e"),"Camera (E:)","E:"});
    for(auto& d:ui.drives)fs::create_directories(fs::path(d.path));
    ui.start(native(source));
    EXPECT(wait(ui,[&]{return scanned(ui);}));
    // The free space is asked again once the map is ready, and not on every step.
    for(int i=0;i<5;++i)ui.tick();
    EXPECT(asked==1);
    Blank blank;
    auto tabs=[&](double w){
        blank.words.clear();ui.layout(w,660);ui.paint(blank);
        std::vector<demo::Rect> found;
        for(auto& z:ui.zones)if(z.second.cmd==DriveBtn)found.push_back(z.first);
        return found;
    };
    auto wide=tabs(960);
    EXPECT(wide.size()==3&&ui.driveLevel==0&&ui.hiddenDrives.empty()&&wide[0].w==220&&wide[2].w==122);
    EXPECT(blank.wrote("System (C:)")&&blank.wrote("·  144 GB free")&&blank.wrote("Camera (E:)"));
    auto middle=tabs(760);
    EXPECT(middle.size()==3&&ui.driveLevel==1&&ui.hiddenDrives.empty()&&middle[0].w==122);
    EXPECT(blank.wrote("Archive (D:)")&&!blank.wrote("·  144 GB free"));
    // A shortened tab under the pointer tells the rest in the status bar.
    ui.hover={DriveBtn,1};blank.words.clear();ui.paint(blank);
    EXPECT(blank.wrote("Archive (D:)   ·   665 GB free"));
    auto narrow=tabs(500);
    EXPECT(narrow.size()==3&&ui.driveLevel==2&&ui.hiddenDrives.empty()&&narrow[0].w==58);
    EXPECT(blank.wrote("C:")&&blank.wrote("D:")&&!blank.wrote("System (C:)"));
    // The open disk pressed again leads to its root and keeps the session.
    ui.layout(960,660);
    U sub=none;
    for(auto& item:ui.list)if(item.label=="sub")sub=item.id;
    EXPECT(sub!=none);
    ui.activate({Open,sub});
    EXPECT(wait(ui,[&]{return ui.info.root==sub&&!ui.waiting;}));
    auto session=ui.session;
    ui.activate({DriveBtn,0});
    EXPECT(wait(ui,[&]{return ui.info.root==0&&!ui.waiting;})&&ui.session==session);
    ui.activate({DriveBtn,0});ui.tick();
    EXPECT(ui.session==session&&ui.info.root==0);
    // The open disk has gone: its tab stays in the row, the last one, and leads to the root of its map.
    {
        auto kept=ui.drives;
        ui.drives.erase(ui.drives.begin());
        auto lost=tabs(960);
        EXPECT(lost.size()==3&&ui.opened.gone&&blank.wrote("System (C:)")&&blank.wrote("·  disconnected")&&!blank.wrote("·  144 GB free"));
        EXPECT(std::any_of(ui.zones.begin(),ui.zones.end(),[](auto& z){return z.second==Hit{DriveBtn,2};}));
        // A crowded row shortens the name and keeps the note. Under the pointer the status bar tells the full name.
        tabs(500);
        EXPECT(ui.driveLevel==2&&blank.wrote("C:")&&blank.wrote("·  disconnected"));
        ui.hover={DriveBtn,2};blank.words.clear();ui.paint(blank);
        EXPECT(blank.wrote("System (C:)   ·   disconnected"));
        ui.hover={};ui.layout(960,660);
        ui.activate({Open,sub});
        EXPECT(wait(ui,[&]{return ui.info.root==sub&&!ui.waiting;}));
        ui.activate({DriveBtn,2});
        EXPECT(wait(ui,[&]{return ui.info.root==0&&!ui.waiting;})&&ui.session==session);
        // The disk is back: its own tab takes over.
        ui.drives=kept;
        auto back=tabs(960);
        EXPECT(back.size()==3&&blank.wrote("·  144 GB free")&&!blank.wrote("·  disconnected"));
    }
    // With more disks than fit, the open one stays in the row with its neighbours.
    for(char c:{'F','G','H','I','J'}){
        auto extra=folder/string(1,c);fs::create_directory(extra);
        ui.drives.push_back({native(extra),"Disk ("+string(1,c)+":)",string(1,c)+":"});
    }
    auto crowded=tabs(500);
    EXPECT(crowded.size()==4&&ui.driveLevel==2&&ui.hiddenDrives==std::vector<U>({4,5,6,7}));
    std::swap(ui.drives[0],ui.drives[7]);
    crowded=tabs(500);
    EXPECT(crowded.size()==4&&ui.hiddenDrives==std::vector<U>({0,1,2,3}));
    // The button of the rest offers the hidden disks, and the chosen one is opened.
    std::vector<string> offered;
    ui.choice=[&](const std::vector<string>& items,int,double,double){offered=items;return 1;};
    auto wanted=ui.drives[1].path;
    ui.activate({More});
    EXPECT(offered.size()==4&&offered[1]==ui.drives[1].label&&ui.session&&ui.session!=session&&ui.path==wanted);
    ui.close();
}
// Before a choice the disks and the choice of a folder stand in the middle of the window, without the bars of the map.
static void invitation(const fs::path& folder){
    UI ui;
    ui.drives.push_back({native(folder/"c"),"System (C:)","C:",144*giga,true});
    ui.drives.push_back({native(folder/"d"),"Archive (D:)","D:",665*giga,true});
    ui.drives.push_back({native(folder/"e"),"Camera (E:)","E:"});
    Blank blank;
    auto paint=[&](double w){blank.words.clear();ui.layout(w,660);ui.paint(blank);};
    auto zone=[&](int cmd){return std::count_if(ui.zones.begin(),ui.zones.end(),[&](auto& z){return z.second.cmd==cmd;});};
    paint(960);
    EXPECT(!ui.session&&zone(DriveBtn)==3&&zone(Pick)==1&&zone(Settings)==1);
    // Nothing is open, so there is nothing to close, to refresh or to go back to.
    EXPECT(!zone(Close)&&!zone(Back)&&!zone(Forward)&&!zone(Up)&&!zone(Details)&&!zone(Again)&&!zone(Stop));
    EXPECT(blank.wrote("What takes up space?")&&blank.wrote("Choose a disk or folder")&&blank.wrote("Choose a folder"));
    EXPECT(ui.driveLevel==0&&blank.wrote("System (C:)")&&blank.wrote("·  144 GB free"));
    // The row is shortened as on the map, and a shortened button under the pointer tells the rest below.
    paint(510);
    EXPECT(ui.driveLevel==1&&zone(DriveBtn)==3&&blank.wrote("System (C:)")&&!blank.wrote("·  144 GB free"));
    paint(480);
    EXPECT(ui.driveLevel==2&&zone(DriveBtn)==3&&blank.wrote("C:")&&!blank.wrote("System (C:)"));
    ui.hover={DriveBtn,1};paint(480);
    EXPECT(blank.wrote("Archive (D:)   ·   665 GB free")&&blank.wrote("Folder…"));
    ui.hover={};
    // The disks that do not fit are offered as a list. Leaving the list starts nothing.
    for(char c:{'F','G','H','I','J'})ui.drives.push_back({native(folder/string(1,c)),"Disk ("+string(1,c)+":)",string(1,c)+":"});
    paint(500);
    EXPECT(zone(DriveBtn)==5&&zone(More)==1&&ui.hiddenDrives==std::vector<U>({5,6,7}));
    std::vector<string> offered;
    ui.choice=[&](const std::vector<string>& items,int,double,double){offered=items;return -1;};
    ui.activate({More});
    EXPECT(offered.size()==3&&offered[0]==ui.drives[5].label&&!ui.session);
    paint(960);
    EXPECT(zone(DriveBtn)==8&&!zone(More)&&ui.hiddenDrives.empty());
    // Why the source named in the settings did not open by itself, and what can be done about it.
#ifdef _WIN32
    ui.prefs.source.path=L"E:\\Camera";
#else
    ui.prefs.source.path="/Volumes/Camera";
#endif
    ui.prefs.start=LastSource;ui.startNote=NoDisk;paint(960);
    EXPECT(blank.wrote("The disk is not connected")&&blank.wrote(UI::shown(ui.prefs.source.path))&&zone(TryAgain)==1&&!zone(Connect));
    // The invitation and the disks stay: another source can be chosen at once.
    EXPECT(blank.wrote("Choose a disk or folder")&&zone(DriveBtn)==8&&zone(Pick)==1);
    ui.startNote=AskNetwork;paint(960);
    EXPECT(blank.wrote("Network folder")&&zone(Connect)==1&&!zone(TryAgain));
    ui.startNote=Replaced;paint(960);
    EXPECT(blank.wrote("The folder has been replaced")&&blank.wrote("Choose it again")&&!zone(TryAgain)&&!zone(Connect));
    // An empty setting is not a failure: a line below the choice explains it.
    ui.prefs.source={};ui.prefs.start=FixedSource;ui.startNote=NoTarget;paint(960);
    EXPECT(blank.wrote("Choose a disk or folder")&&blank.wrote("The settings do not say what to scan")&&!zone(TryAgain));
}
// The system disk answers with its name and its free space.
// A surface that also remembers the colours of the shapes and the names written on the sectors.
struct Sketch:Blank{
    std::vector<int> shapes;
    std::vector<std::pair<string,int>> names;
    int outlined=0;
    void polygon(demo::Point*,int,int color,bool outline){shapes.push_back(color);outlined+=outline;}
    std::optional<LabelBox> folderLabel(const string& name,const LabelArea& area,double,double,int size,bool trim,int color,bool draw=true){
        double letters=double(std::count_if(name.begin(),name.end(),[](unsigned char c){return (c&192)!=128;}));
        auto box=area.layout(letters*size*.5,size+4,trim);
        if(box&&draw)names.push_back({name,color});
        return box;
    }
    bool filled(int color)const{return std::find(shapes.begin(),shapes.end(),color)!=shapes.end();}
    int named(const string& name)const{for(auto& n:names)if(n.first==name)return n.second;return -1;}
};
// A sector as the core sends it: `a` and `b` are parts of the circle, the name is a full path.
struct Sector{U id,kind,level;double a,b;B size;string name;U extra=0;};
// Hand the window a frame of a folder with the given sectors. Those of the first ring are also the rows of the list,
// and one of level 0 is a row of the list alone: a folder too small for a sector.
static void feed(UI& ui,B size,const std::vector<Sector>& sectors){
    std::vector<Row> rows;string text;
    auto add=[&](Row r,const string& label){r.pos=U(text.size());r.len=U(label.size());text+=label;rows.push_back(r);};
    Row title{};title.kind=1;title.size=size;add(title,"Disk");
    Row crumb{};crumb.level=crumbRow;add(crumb,"Disk");
    U count=0;
    for(auto& s:sectors)if(s.level<=1&&s.id!=none){
        Row item{};item.id=s.id;item.kind=s.kind;item.size=s.size;item.extra=s.extra;
        add(item,s.name.substr(s.name.rfind(char(reader::sep))+1));
        item.level=pathRow;item.size=0;add(item,s.name);++count;
    }
    U branch=0;
    for(auto& s:sectors){
        if(!s.level)continue;
        Row r{};r.id=s.id;r.kind=s.kind;r.level=s.level;r.a=s.a;r.b=s.b;r.size=s.size;r.extra=s.extra;
        if(s.level==1)branch=s.id;
        r.branch=branch;add(r,s.name);
    }
    ui.info.size=ui.info.total=size;ui.info.count=count;
    ui.receive(rows.data(),U(rows.size()),text.data());
}
// The colours of the map tell shares, and at the root of a disk the space not found is a sector of its own.
static void map(const fs::path& folder){
    EXPECT(tone(0)==0x6895c2&&tone(.025)==0x147ba6&&tone(.08)==0x008378&&tone(.18)==0xbf8115&&tone(.38)==0xc8531a&&
           tone(1)==0x843409&&tone(3)==0x843409&&tone(.0525)==blend(0x147ba6,0x008378,.5));
    EXPECT(ringShade(1,7,false)==1&&ringShade(2,0,true)==.9&&ringShade(2,1,false)==.85);
    EXPECT(percent(0)=="< 0.1%"&&percent(.0004)=="< 0.1%"&&percent(.025)=="2.5%"&&percent(.0995)=="10%"&&
           percent(.494)=="49%"&&percent(1.3)=="100%");
    auto source=folder/"map";fs::create_directories(source);
    {std::ofstream out(source/"one.bin",std::ios::binary);out<<string(5000,'x');}
    UI ui;ui.applyPrefs();ui.layout(960,660);
    ui.start(native(source));
    EXPECT(wait(ui,[&]{return scanned(ui);}));
    string sep(1,char(reader::sep));
    std::vector<Sector> sectors{{1,1,1,0,.5,400,"Disk"+sep+"A"},{3,1,2,0,.25,200,"Disk"+sep+"A"+sep+"A1"},
        {2,1,1,.5,.75,200,"Disk"+sep+"B"},{none,10,1,.75,1,200,"Disk"}};
    // A point in the middle of a ring, at a part of the circle.
    auto at=[&](double part,U ring){
        double t=part*6.283185307179586,rr=(ui.ringFrom(ring)+ui.ringTo(ring))*.5;
        return demo::Point{ui.cx+rr*std::sin(t),ui.cy-rr*std::cos(t)};
    };
    auto over=[&](double part,U ring){auto p=at(part,ring);return ui.hit(p.x,p.y);};
    // A disk with 1000 occupied bytes, 800 of them found: the found sectors take four fifths of the circle.
    ui.info.occupied=1000;ui.info.available=500;ui.info.errors=0;
    feed(ui,800,sectors);
    EXPECT(ui.arcs.size()==5&&ui.arcs[0].b==.4&&ui.arcs[1].b==.2&&ui.arcs[3].b==.8);
    auto& rest=ui.arcs.back();
    EXPECT(rest.kind==unread&&rest.id==issues&&rest.level==1&&rest.a==.8&&rest.b==1&&rest.size==200&&rest.label=="Not on the map");
    Sketch sketch;ui.paint(sketch);
    // A sector is coloured by its share of the occupied space, an outer ring paler than the first one.
    EXPECT(sketch.filled(tone(.4))&&sketch.filled(tone(.2))&&sketch.filled(blend(paper,tone(.2),ringShade(2,3,false))));
    EXPECT(sketch.filled(0xecf0f5)&&std::count(sketch.shapes.begin(),sketch.shapes.end(),0xc9d3e0)>5&&sketch.filled(0xcfd9e7));
    // Letters are white on a dark sector and dark on a light one.
    EXPECT(sketch.named("A")==paper&&sketch.named("B")==0x101d30&&sketch.named("A1")==0x101d30&&sketch.named("Not on the map")==0x44546c);
    EXPECT(sketch.wrote("Share of used space")&&sketch.wrote("0%")&&sketch.wrote("100%"));
    EXPECT(sketch.wrote("Used")&&sketch.wrote("Free")&&sketch.wrote(bytes(1000))&&sketch.wrote("500 B"));
    // The tab of the open disk tells the free space of the map, the others what was measured.
    Drive here{native(source),"Disk","D:",700,true},other{native(folder),"Disk","E:",700,true};
    EXPECT(ui.freeOf(here)==500&&ui.freeOf(other)==700);
    // The sector of the rest and the middle of the map both lead to the balance of the disk.
    EXPECT(over(.9,1)==Hit{Open,issues}&&over(.2,1)==Hit{Open,1}&&over(.1,2)==Hit{Open,3}&&over(.9,2)==Hit{});
    EXPECT(ui.hit(ui.cx,ui.cy)==Hit{Issues}&&!ui.context({Open,issues}));
    // Under the pointer it tells its name, its size and its share.
    auto spot=at(.9,1);
    EXPECT(ui.point(spot.x,spot.y)&&ui.pointing&&ui.detail=="Not on the map"&&ui.anchor==issues);
    sketch=Sketch{};ui.paint(sketch);
    EXPECT(sketch.wrote("Not on the map")&&sketch.wrote("200 B   ·   20%"));
    // While it is under the pointer it stays in place, and the sectors found since then share the rest of the circle.
    feed(ui,900,sectors);
    EXPECT(ui.arcs.back().a==.8&&ui.arcs.back().b==1&&ui.arcs.back().size==100&&std::abs(ui.arcs[0].b-.4)<1e-9);
    ui.focus({});
    // During a scan the same sector is what is still to be counted, and nothing leads to the balance yet.
    ui.info.state=0;feed(ui,800,sectors);
    EXPECT(ui.arcs.back().label=="Still counting"&&ui.hit(ui.cx,ui.cy)==Hit{});
    ui.activate({Open,issues});
    EXPECT(ui.requested==0);
    ui.info.state=2;feed(ui,800,sectors);
    EXPECT(ui.arcs.back().label=="Not checked");
    // A difference too small to be seen, or none at all, leaves the map as the core gave it.
    ui.info.state=1;ui.info.occupied=100050;feed(ui,100000,sectors);
    EXPECT(ui.arcs.size()==4&&ui.arcs[0].b==.5);
    ui.info.occupied=700;feed(ui,800,sectors);
    EXPECT(ui.arcs.size()==4&&ui.arcs[0].b==.5);
    // Inside a folder the shares are of the folder, and the middle leads up.
    ui.info.occupied=1000;ui.info.root=5;feed(ui,800,sectors);
    sketch=Sketch{};ui.paint(sketch);
    EXPECT(ui.arcs.size()==4&&sketch.filled(tone(.5))&&sketch.filled(tone(.25))&&!sketch.filled(0xecf0f5));
    EXPECT(sketch.wrote("Share of the folder")&&!sketch.wrote("Used")&&sketch.wrote("800 B")&&ui.hit(ui.cx,ui.cy)==Hit{Up});
    // A larger circle has more rings, and the first ring is the widest. The core is asked for as many as the window
    // has room for, and the map draws no more of them than the last frame has.
    ui.info.root=0;
    ui.info.rings=4;ui.layout(1280,860);
    EXPECT(ui.wanted==6&&ui.levels==4&&std::abs(ui.band-ui.step)<1e-9&&std::abs(ui.ringTo(4)-ui.r)<1e-9);
    ui.info.rings=6;ui.layout(1280,860);
    EXPECT(ui.wanted==6&&ui.levels==6&&ui.ringFrom(1)==ui.inner&&ui.ringTo(1)==ui.ringFrom(2)&&std::abs(ui.ringTo(6)-ui.r)<1e-9&&ui.band>=ui.step);
    EXPECT(ui.ringAt(ui.inner+1)==1&&ui.ringAt(ui.ringFrom(2)+1)==2&&ui.ringAt(ui.r-1)==6);
    ui.layout(1100,760);
    EXPECT(ui.wanted==5&&ui.levels==5&&ui.band>=ui.step&&ui.step>=34&&std::abs(ui.ringTo(5)-ui.r)<1e-9);
    ui.layout(960,660);
    EXPECT(ui.wanted==4&&ui.levels==4&&ui.band==ui.step&&std::abs(ui.ringTo(4)-ui.r)<1e-9);
    ui.layout(700,520);
    EXPECT(ui.levels==4&&ui.band>ui.step&&std::abs(ui.ringTo(4)-ui.r)<1e-9);
    ui.layout(960,660);
    // A sector of a ring that the window does not show is neither drawn nor found under the pointer.
    {
        auto deep=sectors;
        for(U ring=3;ring<=6;++ring)deep.push_back({10+ring,1,ring,0,.2,100,"Disk"+sep+"A"+sep+"A1"+sep+"x"});
        ui.layout(700,520);feed(ui,800,deep);
        sketch=Sketch{};ui.paint(sketch);
        int shown=0;
        for(auto& arc:ui.arcs)if(arc.level<=ui.levels&&arc.kind!=unread)++shown;
        // Besides these there are the sector of the rest with its stripes and the green mark of a finished scan, two shapes.
        EXPECT(shown==6&&int(sketch.shapes.size())-int(std::count(sketch.shapes.begin(),sketch.shapes.end(),0xc9d3e0))==shown+3);
        ui.layout(1280,860);sketch=Sketch{};ui.paint(sketch);
        EXPECT(over(.05,6)==Hit{Open,16}&&over(.05,5)==Hit{Open,15});
        ui.layout(960,660);
    }
    // A folder with something unread inside carries a lock, and under the pointer tells its files and what was not read.
    {
        auto locked=sectors;locked[0].extra=4;
        feed(ui,800,locked);
        sketch=Sketch{};ui.paint(sketch);
        // The lock stands on the sector and on the row of the folder in the list.
        EXPECT(std::count(sketch.shapes.begin(),sketch.shapes.end(),0xb82442)==2);
        ui.prefs.listHidden=true;ui.layout(960,660);
        sketch=Sketch{};ui.paint(sketch);
        EXPECT(std::count(sketch.shapes.begin(),sketch.shapes.end(),0xb82442)==1);
        ui.prefs.listHidden=false;ui.layout(960,660);
        sketch=Sketch{};ui.paint(sketch);
        auto a=at(.2,1);
        ui.point(a.x,a.y);
        sketch=Sketch{};ui.paint(sketch);
        // Until the numbers come, the window asks the core for frames often.
        EXPECT(ui.anchor==1&&ui.spot==1&&ui.eager()&&!sketch.wrote("Files  12,345")&&sketch.wrote(T.lock_meaning));
        ui.info.spot=1;ui.info.spotFiles=12345;ui.info.spotBlocked=3;
        sketch=Sketch{};ui.paint(sketch);
        EXPECT(!ui.eager()&&sketch.wrote("Files  12,345")&&sketch.wrote("400 B   ·   40%"));
        // The hint says what the lock means, and shows it once more. A window may ask for the picture without the hint.
        const string missed="Not read  3   ·   "+string(T.lock_meaning);
        EXPECT(ui.tip.lock==missed&&ui.tip.h==110&&sketch.wrote(missed)&&
            std::count(sketch.shapes.begin(),sketch.shapes.end(),0xb82442)==3);
        sketch=Sketch{};ui.paint(sketch,false);
        EXPECT(!sketch.wrote(missed)&&!sketch.wrote("400 B   ·   40%"));
        // The hint follows every move of the pointer. Only another object under it changes the picture of the map.
        auto from=ui.tipPlace();
        EXPECT(ui.point(a.x,a.y)==UI::Still&&ui.point(a.x+1,a.y)==UI::TipMoved&&ui.tipPlace().x==from.x+1&&ui.tipPlace().y==from.y);
        auto other=at(.7,1);
        EXPECT(ui.point(other.x,other.y)==UI::Changed&&ui.point(a.x,a.y)==UI::Changed&&ui.point(a.x,a.y+1)==UI::TipMoved);
        // The same folder in the list is told in the same way, and there the map marks nothing more.
        for(auto& zone:ui.zones)if(zone.second==Hit{Open,1}){
            EXPECT(ui.point(zone.first.x+20,zone.first.y+10)==UI::Changed&&ui.point(zone.first.x+22,zone.first.y+10)==UI::TipMoved);
            sketch=Sketch{};ui.paint(sketch);
            EXPECT(ui.tip.lock==missed&&sketch.wrote(missed));break;
        }
        ui.point(other.x,other.y);
        sketch=Sketch{};ui.paint(sketch);
        EXPECT(ui.tip.w>0&&ui.tip.lock.empty()&&!sketch.wrote(missed)&&!sketch.wrote(T.lock_meaning));
        ui.point(a.x,a.y);
        ui.info.spot=1;ui.info.spotBlocked=0;
        sketch=Sketch{};ui.paint(sketch);
        EXPECT(sketch.wrote("Files  12,345"));
        // It does not wait for the numbers longer than a second.
        ui.info.spot=none;
        EXPECT(ui.eager());
        ui.sought-=1001;
        EXPECT(!ui.eager());
        ui.focus({});
        EXPECT(ui.spot==none&&!ui.eager());
        feed(ui,800,sectors);
        sketch=Sketch{};ui.paint(sketch);
        EXPECT(!sketch.filled(0xb82442));
    }
    // A running scan has a strip and a share of the disk, a finished one has a green mark and the time it took.
    {
        auto keep=ui.info;double before=ui.took;
        ui.info.root=0;ui.info.state=0;ui.info.occupied=1000;ui.info.total=420;feed(ui,420,sectors);
        sketch=Sketch{};ui.paint(sketch);
        EXPECT(ui.busy()&&ui.progress()==.42&&sketch.wrote("Scanning   ·   42%")&&!sketch.filled(0x1b8a5a));
        // The found part grows to its value without a jump and does not run past it.
        ui.stripShown=0;ui.stripAt=1000;
        auto first=ui.strip(1016),later=ui.strip(1900);
        EXPECT(first.first==0&&first.second>0&&first.second<.1&&later.second>.4&&later.second<=.42);
        ui.info.total=1200;EXPECT(ui.progress()==.99);
        // The whole of a folder is not known: a piece runs along the strip.
        ui.info.occupied=0;feed(ui,420,sectors);
        sketch=Sketch{};ui.paint(sketch);
        EXPECT(ui.progress()<0&&sketch.wrote("Scanning"));
        double seen=0;
        for(double t=0;t<1500;t+=16){auto [a,b]=ui.strip(t);EXPECT(a>=0&&b<=1&&b>=a);seen=std::max(seen,b-a);}
        EXPECT(seen>.3);
        ui.info.state=1;ui.info.errors=0;ui.took=5200;feed(ui,800,sectors);
        sketch=Sketch{};ui.paint(sketch);
        EXPECT(!ui.busy()&&sketch.wrote("Done in 5 s")&&sketch.filled(0x1b8a5a));
        ui.info.errors=3;ui.took=72000;sketch=Sketch{};ui.paint(sketch);
        EXPECT(sketch.wrote("Done in 1 min 12 s")&&sketch.wrote("Skipped  3   ›"));
        // The counts are short, in full under the pointer, and always in full when the settings say so.
        ui.info.files=1549451;ui.info.folders=318829;ui.info.occupied=1000;ui.info.total=800;
        const string tail="   ·   On the map  800 B of "+bytes(1000),whole="Files  1,549,451   ·   Folders  318,829"+tail;
        ui.layout(1280,860);sketch=Sketch{};ui.paint(sketch);
        EXPECT(sketch.wrote("Files  1.55M   ·   Folders  319K"+tail));
        EXPECT(ui.point(20,860-20)==UI::Changed&&!ui.pointing);
        sketch=Sketch{};ui.paint(sketch);
        EXPECT(sketch.wrote(whole));
        ui.focus({});ui.prefs.exact=true;sketch=Sketch{};ui.paint(sketch);
        EXPECT(sketch.wrote(whole)&&ui.point(20,860-20)==UI::Still);
        ui.prefs.exact=false;ui.layout(960,660);
        ui.info=keep;ui.took=before;ui.stripShown=0;feed(ui,800,sectors);
    }
    // A folder too small for a sector is a row of the list alone, and its files are counted as well.
    {
        auto tiny=sectors;tiny.push_back({5,1,0,0,0,1,"Disk"+sep+"C"});
        feed(ui,800,tiny);
        sketch=Sketch{};ui.paint(sketch);
        auto row=std::find_if(ui.zones.begin(),ui.zones.end(),[](auto& z){return z.second==Hit{Open,5};});
        EXPECT(row!=ui.zones.end());
        if(row!=ui.zones.end()){
            ui.point(row->first.x+20,row->first.y+10);
            EXPECT(ui.hover==Hit{Open,5}&&ui.pointing&&ui.anchor==none&&ui.spot==5&&ui.eager());
            ui.info.spot=5;ui.info.spotFiles=7;ui.info.spotBlocked=0;
            sketch=Sketch{};ui.paint(sketch);
            EXPECT(!ui.eager()&&sketch.wrote("Files  7"));
        }
        ui.focus({});feed(ui,800,sectors);
    }
    // Shared files are a violet sector with its own name.
    {
        auto shared=sectors;shared[2].kind=9;shared[2].id=group|7;
        feed(ui,800,shared);
        sketch=Sketch{};ui.paint(sketch);
        EXPECT(sketch.filled(0x7841c0)&&sketch.named("Shared files")==paper);
        auto g=at(.5,1);
        ui.point(g.x,g.y);
        sketch=Sketch{};ui.paint(sketch);
        // Only a folder has files to count.
        EXPECT(sketch.wrote(UI::sharedMeaning())&&ui.spot==none&&!ui.eager());
        ui.focus({});feed(ui,800,sectors);
    }
    // Where the circle comes close to the corner, the key to the colours gives way: first its caption, then all of it.
    ui.info.root=0;feed(ui,800,sectors);
    ui.layout(500,660);sketch=Sketch{};ui.paint(sketch);
    EXPECT(!sketch.wrote("Share of used space")&&sketch.wrote("0%")&&sketch.wrote("100%"));
    ui.layout(380,300);sketch=Sketch{};ui.paint(sketch);
    EXPECT(!sketch.wrote("0%")&&sketch.filled(tone(.4)));
    ui.layout(960,660);
    // The folders without access offer two commands. In a narrow window they stand under the note, and one row less fits.
    {
        ui.focus({});ui.title={};ui.title.kind=14;ui.title.label="No access";
        ui.info.state=1;ui.info.root=filter+3;ui.info.denied=2;ui.info.errors=2;ui.info.count=2;
        ui.trail.clear();ui.arcs.clear();ui.list.clear();
        for(U i=1;i<=2;++i){Item item{};item.id=i;item.kind=3;item.extra=5;item.label="folder "+std::to_string(i);ui.list.push_back(item);}
        ui.desc=ui.list;
        auto command=[&](int cmd){for(auto& z:ui.zones)if(z.second.cmd==cmd)return z.first.y;return -1.;};
        auto row=[&]{for(auto& z:ui.zones)if(z.second==Hit{Open,1})return z.first.y;return -1.;};
        ui.layout(960,660);sketch=Sketch{};ui.paint(sketch);
        EXPECT(!ui.tallHead()&&ui.rows==10&&command(Retry)==ui.top+4&&command(Grant)==ui.top+4&&row()==ui.top+41);
        EXPECT(sketch.wrote("Choose a folder or check all of them."));
        ui.layout(560,530);sketch=Sketch{};ui.paint(sketch);
        EXPECT(ui.tallHead()&&ui.rows==6&&command(Retry)==ui.top+40&&command(Grant)==ui.top+40&&row()==ui.top+77);
        EXPECT(sketch.wrote("Choose a folder or check all of them."));
        // Other lists keep the single line.
        ui.info.root=filter+2;ui.layout(560,530);
        EXPECT(!ui.tallHead()&&ui.rows==7);
    }
    // A note too long for its line loses its last sentence, not its middle.
    {
        ui.title={};ui.title.kind=12;ui.title.label="Skipped";ui.info.root=issues;ui.info.count=1;ui.scope=7;
        ui.list.clear();Item links{};links.id=filter+2;links.kind=12;links.extra=1234567;links.label="Links";ui.list.push_back(links);
        ui.desc=ui.list;
        ui.layout(570,530);sketch=Sketch{};ui.paint(sketch);
        EXPECT(sketch.wrote("Links are not followed.")&&!sketch.wrote("Links are not followed. The target may be counted separately."));
        ui.layout(960,660);sketch=Sketch{};ui.paint(sketch);
        EXPECT(sketch.wrote("Links are not followed. The target may be counted separately."));
        // The note may run up to the number at the right edge: beside a short number the whole of it fits.
        ui.list.front().extra=4;ui.desc=ui.list;
        ui.layout(570,530);sketch=Sketch{};ui.paint(sketch);
        EXPECT(sketch.wrote("Links are not followed. The target may be counted separately."));
        ui.scope=0;
    }
    // Entries too small for sectors of their own share one. It leads to them: to the list of the open folder
    // or into the folder where they are. Only the pointed one of these sectors is outlined.
    {
        ui.info.root=0;
        auto crowded=sectors;crowded.push_back({none,10,2,.3,.5,150,"Disk"+sep+"A",1});
        feed(ui,800,crowded);
        EXPECT(over(.35,2)==Hit{Small,1}&&over(.7,1)==Hit{Small,0}&&ui.sectors()==2);
        auto nested=at(.35,2),own=at(.7,1);
        ui.point(nested.x,nested.y);sketch=Sketch{};ui.paint(sketch);
        EXPECT(ui.pointing&&ui.anchor==none&&ui.spot==none&&ui.detail=="Disk"+sep+"A · Small items");
        EXPECT(sketch.outlined==1&&sketch.wrote(T.small_open)&&sketch.wrote("150 B   ·   15%"));
        feed(ui,800,crowded);EXPECT(ui.hover==Hit{Small,1}&&!ui.context(ui.hover));
        ui.point(own.x,own.y);sketch=Sketch{};ui.paint(sketch);
        EXPECT(sketch.outlined==1&&sketch.wrote(T.small_show)&&ui.detail=="Disk · Small items");
        ui.info.count=500;ui.activate({Small,0});
        EXPECT(ui.scrollY==78&&ui.requested==0);
        ui.scrollY=0;feed(ui,800,crowded);
        ui.prefs.listHidden=true;ui.layout(960,660);
        EXPECT(!ui.hasList());
        ui.activate({Small,0});
        EXPECT(ui.hasList()&&!ui.prefs.listHidden);
        ui.activate({Small,1});
        EXPECT(ui.requested==1);
        ui.requested=0;ui.waiting=false;ui.history.clear();
    }
    // Back on the map of the disk, the sector of the space not found leads to the balance.
    ui.info.root=0;ui.info.denied=0;ui.info.errors=0;feed(ui,800,sectors);
    ui.activate({Open,issues});
    EXPECT(ui.requested==issues);
    ui.close();
}
static void disks(){
#ifdef _WIN32
    wchar_t system[MAX_PATH]{};
    GetWindowsDirectoryW(system,MAX_PATH);
    Path root=Path(system).substr(0,3);
    auto found=measureDisks({root});
    EXPECT(found.size()==1&&found[0].path==root&&found[0].sized&&found[0].free>0&&found[0].brief.size()==2);
    if(found.size()==1){
        auto& d=found[0];
        EXPECT(d.label==d.brief||(d.label.size()>d.brief.size()+3&&d.label.ends_with(" ("+d.brief+")")));
    }
#else
    auto found=listedDisks();
    auto startup=std::find_if(found.begin(),found.end(),[](const Drive& d){return d.path=="/";});
    EXPECT(startup!=found.end()&&startup->sized&&startup->free>0&&!startup->folder&&!startup->label.empty());
    EXPECT(!found.empty()&&found.back().folder&&!found.back().sized&&UI::called(found.back())=="My folder");
#endif
    if(std::getenv("DISK_STUDY_FRAME"))for(auto& d:found)std::cout<<"disk "<<d.label<<" free "<<(d.sized?bytes(d.free):"?")<<std::endl;
}
#ifdef _WIN32
// The window takes the names and the free space of its disks from the other thread.
// The window here only receives messages and is never shown.
static void answer(){
    Main a;
    WNDCLASSW cls{};
    cls.hInstance=GetModuleHandleW(nullptr);cls.lpfnWndProc=dispatchLive;cls.lpszClassName=L"DiskEyeAnswer";
    RegisterClassW(&cls);
    auto hwnd=CreateWindowW(cls.lpszClassName,L"",0,0,0,0,0,HWND_MESSAGE,nullptr,cls.hInstance,&a);
    EXPECT(hwnd&&a.hwnd==hwnd);
    a.drives();
    EXPECT(!a.u.drives.empty()&&a.measuring);
    MSG msg;
    for(auto deadline=stamp()+5000;a.measuring&&stamp()<deadline;Sleep(5))
        while(PeekMessageW(&msg,nullptr,0,0,PM_REMOVE))DispatchMessageW(&msg);
    wchar_t system[MAX_PATH]{};
    GetWindowsDirectoryW(system,MAX_PATH);
    Path root=Path(system).substr(0,3);
    bool sized=false;
    for(auto& d:a.u.drives)if(d.path==root)sized=d.sized&&d.free>0&&d.used>0&&d.brief.size()==2;
    EXPECT(!a.measuring&&sized);
    // A fresh answer is not asked again at once, a change of the disks is.
    a.measure();EXPECT(!a.measuring);
    a.measure(true);EXPECT(a.measuring);
    for(auto deadline=stamp()+5000;a.measuring&&stamp()<deadline;Sleep(5))
        while(PeekMessageW(&msg,nullptr,0,0,PM_REMOVE))DispatchMessageW(&msg);
    EXPECT(!a.measuring);
    DestroyWindow(hwnd);
    while(PeekMessageW(&msg,nullptr,0,0,PM_REMOVE)){}
}
#endif
#ifdef _WIN32
// The hint moved over the kept picture leaves the same pixels as a picture drawn anew, at any scale.
// The window here is never shown.
static void moving(){
    for(UINT dpi:{96u,144u}){
        Main a;
        a.hwnd=CreateWindowW(L"STATIC",L"",0,0,0,0,0,HWND_MESSAGE,nullptr,GetModuleHandleW(nullptr),nullptr);
        a.dpi=dpi;a.w=1200;a.h=900;
        a.u.session=reinterpret_cast<live::Session*>(&a);
        a.u.ready=true;a.u.title.kind=1;a.u.info.state=1;a.u.info.size=1000;a.u.trail.push_back({"Disk",0});
        a.u.prefs.listHidden=true;
        Item item{};item.id=1;item.level=1;item.kind=1;item.extra=4;item.b=1;item.size=1000;item.label="Disk\\Folder";
        a.u.arcs.push_back(item);
        double k=dpi/96.;
        a.u.layout(a.w/k,a.h/k);
        double x=std::floor(a.u.cx),y=std::floor(a.u.cy-(a.u.inner+a.u.ringTo(1))*.5);
        // The answer about the folder is there already, so that the core is not asked.
        a.u.hover={Open,1};a.u.detail=item.label;a.u.pointing=true;a.u.pointerX=x;a.u.pointerY=y;
        Layer out;out.resize(a.w,a.h);
        // A window gets a fresh clip region with every paint.
        auto painted=[&](Layer& to,const RECT& part){int saved=SaveDC(to.dc);a.paint(to.dc,part);RestoreDC(to.dc,saved);};
        painted(out,{0,0,a.w,a.h});
        EXPECT(!a.stale&&!IsRectEmpty(&a.hintShown));
        // The numbers of the folder are not known yet: the hint is as wide as its words, not as wide as it may be.
        EXPECT(a.u.tip.note.empty()&&a.u.tip.w<420);
        for(int step=1;step<=12;++step){
            RECT before=a.hintShown,dirty;
            EXPECT(a.u.point(x-step*3,y+step%3*2)==UI::TipMoved);
            a.moveHint();UnionRect(&dirty,&before,&a.hintShown);
            painted(out,dirty);
        }
        GdiFlush();
        // A new picture of the map with the hint in its last place.
        Layer fresh;fresh.resize(a.w,a.h);
        a.stale=true;painted(fresh,{0,0,a.w,a.h});GdiFlush();
        DIBSECTION one{},two{};
        GetObjectW(out.bitmap,sizeof(one),&one);GetObjectW(fresh.bitmap,sizeof(two),&two);
        auto p=static_cast<DWORD*>(one.dsBm.bmBits),q=static_cast<DWORD*>(two.dsBm.bmBits);
        size_t wrong=0,dark=0;
        for(size_t i=0;i<size_t(a.w)*a.h;++i){wrong+=(p[i]&0xffffff)!=(q[i]&0xffffff);dark+=(p[i]&0xffffff)==DWORD(bubble);}
        EXPECT(wrong==0&&dark>size_t(a.hint.w)*a.hint.h/2);
        a.u.session=nullptr;DestroyWindow(a.hwnd);a.hwnd=nullptr;
    }
}
// Every line of the menu has its sign, a pale and grey one where the command is not available.
// The menu of a folder begins with the icon of the program, which this test does not have.
static void menus(){
    Target t{};t.item.kind=0;t.item.label="C:\\Windows\\notes.txt";
    auto m=Menu::commands(t,false);
    EXPECT(m.rows.size()==6&&m.rows[0].id==Inspect&&m.rows[0].label==T.menu_details&&m.rows[3].label.empty());
    for(auto& r:m.rows)EXPECT(r.label.empty()||(r.sign&&r.enabled==(r.id!=Trash&&r.id!=Erase)));
    // The arrow keys go round and pass over the line and the pale rows.
    for(int want:{0,1,2,0}){m.move(1);EXPECT(m.chosen==want);}
    m.move(-1);EXPECT(m.chosen==2);
    t.item.kind=1;t.writable=true;
    m=Menu::commands(t,true);
    EXPECT(m.rows[0].label==T.menu_open&&!m.rows[0].enabled&&m.rows[4].enabled&&m.rows[5].enabled);
    t.item.label.clear();EXPECT(Menu::commands(t,false).rows.size()==1);
    t.item.label="C:\\Windows";
    Canvas canvas;canvas.init();
    m.arrange(canvas,900);
    EXPECT(m.hit(20,m.rows[1].y+2)==1&&m.hit(20,m.rows[3].y+2)<0&&m.hit(20,m.rows[0].y+2)<0&&m.hit(-1,m.rows[1].y+2)<0);
    std::vector<string> many(27,"Disk");
    auto all=Menu::choices(many,2);all.arrange(canvas,600);
    EXPECT(all.h<=600&&all.chosen==2&&all.rows[2].sign==Menu::Tick&&!all.rows[1].sign);
    // The windows here are never shown. They get the same messages as from the mouse and the keyboard.
    auto owner=CreateWindowW(L"STATIC",L"",WS_OVERLAPPEDWINDOW,100,100,900,700,nullptr,nullptr,GetModuleHandleW(nullptr),nullptr);
    auto spot=[](Popup& p,double x,double y){return MAKELPARAM(p.px(x),p.px(y));};
    {
        Picker p;EXPECT(p.open(owner,m,{400,300})&&!IsWindowVisible(p.hwnd));
        auto at=spot(p,30,p.m.rows[2].y+8);
        SendMessageW(p.hwnd,WM_MOUSEMOVE,0,at);EXPECT(p.m.chosen==2);
        // The release of the button that opened the menu chooses nothing.
        SendMessageW(p.hwnd,WM_RBUTTONUP,0,at);EXPECT(!p.done);
        SendMessageW(p.hwnd,WM_LBUTTONDOWN,0,at);SendMessageW(p.hwnd,WM_LBUTTONUP,0,at);
        EXPECT(p.done&&p.got==CopyName);
    }
    {
        Picker p;EXPECT(p.open(owner,m,{400,300}));
        SendMessageW(p.hwnd,WM_LBUTTONDOWN,0,spot(p,-40,10));EXPECT(p.done&&p.got==-1);
    }
    {
        Picker p;EXPECT(p.open(owner,m,{400,300}));
        p.key(VK_RETURN);EXPECT(!p.done);
        p.key(VK_DOWN);p.key(VK_DOWN);p.key(VK_RETURN);EXPECT(p.done&&p.got==CopyName);
    }
    {
        // In a corner of the screen the menu stays whole.
        auto work=Popup::screenOf({400,300});
        Picker p;EXPECT(p.open(owner,m,{work.right-3,work.bottom-3}));
        RECT r;GetWindowRect(p.hwnd,&r);EXPECT(r.right<=work.right&&r.bottom<=work.bottom&&r.left>=work.left&&r.top>=work.top);
        p.key(VK_ESCAPE);EXPECT(p.done&&p.got==-1);
    }
    FileAction job(t,true);
    auto q=Question::deletion(job);
    EXPECT(q.title==T.ask_erase&&q.action==T.button_erase&&q.danger&&q.object==t.item.label&&q.warning==T.no_undo&&!q.facts.empty());
    auto soft=Question::deletion(FileAction(t,false));
    EXPECT(soft.title==T.ask_trash&&soft.action==T.button_trash&&!soft.danger&&soft.warning.empty()&&soft.facts.size()==3);
    EXPECT(Question::rights("C:\\Windows").facts.size()==2);
    auto lines=wrapped(canvas,"C:\\"+string(90,'w')+"\\end",13,300,'\\');
    string whole;for(auto& l:lines){whole+=l;EXPECT(canvas.textWidth(l,13)<=300);}
    EXPECT(lines.size()>3&&lines[0]=="C:\\"&&whole=="C:\\"+string(90,'w')+"\\end");
    auto answered=[&](bool want,auto act){
        Asker a;EXPECT(a.open(owner,q)&&!IsWindowVisible(a.hwnd));act(a);EXPECT(a.done&&a.yes==want);
    };
    auto click=[&](int button){return [&,button](Asker& a){
        auto& b=a.q.buttons[button];auto at=spot(a,b.x+9,b.y+9);
        SendMessageW(a.hwnd,WM_LBUTTONDOWN,0,at);SendMessageW(a.hwnd,WM_LBUTTONUP,0,at);
    };};
    auto keys=[&](std::vector<WPARAM> list){return [list](Asker& a){for(auto k:list)SendMessageW(a.hwnd,WM_KEYDOWN,k,1);};};
    answered(true,click(Question::Agree));answered(false,click(Question::Cancel));
    // Enter alone never deletes.
    answered(false,keys({VK_RETURN}));answered(false,keys({VK_TAB,VK_ESCAPE}));answered(true,keys({VK_TAB,VK_RETURN}));
    answered(false,[](Asker& a){SendMessageW(a.hwnd,WM_CLOSE,0,0);});
    {
        Asker a;EXPECT(a.open(owner,q));
        SendMessageW(a.hwnd,WM_KEYDOWN,VK_RETURN,1|1<<30);EXPECT(!a.done);
        RECT r;GetWindowRect(a.hwnd,&r);EXPECT(r.right-r.left==a.px(a.q.w)&&r.bottom-r.top==a.px(a.q.h));
        auto& b=a.q.buttons[Question::Agree];
        EXPECT(SendMessageW(a.hwnd,WM_NCHITTEST,0,MAKELPARAM(r.left+9,r.top+9))==HTCAPTION);
        EXPECT(SendMessageW(a.hwnd,WM_NCHITTEST,0,MAKELPARAM(r.left+a.px(b.x+9),r.top+a.px(b.y+9)))==HTCLIENT);
    }
    DestroyWindow(owner);
}
#else
static void menus(){
    @autoreleasepool{
        Target t{};t.item.kind=1;t.item.id=5;t.item.label="/Library";
        DiskView* view=[[DiskView alloc] initWithFrame:NSMakeRect(0,0,960,660)];
        NSMenu* menu=[view menuFor:t];
        EXPECT(menu.numberOfItems==6);
        for(NSMenuItem* row in menu.itemArray)EXPECT(row.separatorItem||(row.image&&row.enabled==(row.tag!=Trash&&row.tag!=Erase)));
        // The window follows the appearance of the application, which is that of the system.
        [NSApplication sharedApplication];
        for(NSAppearanceName name in @[NSAppearanceNameDarkAqua,NSAppearanceNameAqua]){
            NSApp.appearance=[NSAppearance appearanceNamed:name];
            [view viewDidChangeEffectiveAppearance];
            EXPECT(dark==(name==NSAppearanceNameDarkAqua));
        }
        NSApp.appearance=nil;dark=false;
    }
}
#endif
// Pictures of the window for a look by eye, written when DISK_STUDY_FRAME is set: with 1 all of them,
// with another value only those that have it in the name. The full set is tens of megabytes.
static bool kept(const string& name){
    const char* only=std::getenv("DISK_STUDY_FRAME");
    return only&&(string(only)=="1"||name.find(only)!=string::npos);
}
// Every picture is also checked in every language: a text must not be wider than its place.
static string language;
static std::set<string> cut;
template<class Base>struct Ruler:Base{
    string screen;
    void text(const string& v,demo::Rect r,int size,int color,bool bold,int align){
        // The measure is of bold text, a plain one is narrower.
        if(double need=this->textWidth(v,size)*(bold?1:.96);need>r.w+2)
            cut.insert(language+" "+screen+": \""+v+"\" needs "+std::to_string(int(need))+" of "+std::to_string(int(r.w)));
        Base::text(v,r,size,color,bold,align);
    }
};
#ifdef _WIN32
static void shot(UI& ui,int w,int h,const string& picture){
    const string name=language=="en"?picture:language+"-"+picture;
    Ruler<Canvas> canvas;canvas.screen=picture;ui.layout(w,h);canvas.prepare(w,h,96);
    if(ui.session||ui.settingsOpen){ui.paint(canvas);checkHR(canvas.target->EndDraw());}
    else{checkHR(canvas.target->EndDraw());Ruler<StartScreen> start{{canvas.dc,96}};start.screen=picture;ui.paint(start);GdiFlush();}
    FILE* f=nullptr;if(kept(name)&&!fopen_s(&f,name.c_str(),"wb")){fwrite(canvas.pixels,4,size_t(w)*h,f);fclose(f);}
}
#else
static void shot(UI& ui,int w,int h,const string& picture){
    const string name=language=="en"?picture:language+"-"+picture;
    auto space=CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
    auto ctx=CGBitmapContextCreate(nullptr,w,h,8,w*4,space,uint32_t(kCGImageAlphaNoneSkipFirst)|uint32_t(kCGBitmapByteOrder32Little));
    CGColorSpaceRelease(space);
    CGContextTranslateCTM(ctx,0,h);CGContextScaleCTM(ctx,1,-1);
    [NSGraphicsContext saveGraphicsState];
    NSGraphicsContext.currentContext=[NSGraphicsContext graphicsContextWithCGContext:ctx flipped:YES];
    Ruler<Canvas> s{{ctx}};s.screen=picture;ui.layout(w,h);ui.paint(s);CGContextFlush(ctx);
    [NSGraphicsContext restoreGraphicsState];
    if(auto f=kept(name)?fopen(name.c_str(),"wb"):nullptr){fwrite(CGBitmapContextGetData(ctx),4,size_t(w)*h,f);fclose(f);}
    CGContextRelease(ctx);
}
#endif
#ifdef _WIN32
// The questions and the menus in both themes, with every text inside its place.
template<class Content,class Paint>static void piece(Content& c,const string& picture,Paint paint){
    for(bool night:{false,true}){
        dark=night;
        const string name=(language=="en"?"":language+"-")+"small-"+picture+(night?"-dark":"")+".bgra";
        Ruler<Canvas> canvas;canvas.screen=picture;canvas.init();
        if constexpr(requires{c.arrange(canvas,900.);})c.arrange(canvas,900.);else c.arrange(canvas);
        const int dpi=night?144:96,w=int(std::ceil(c.w*dpi/96)),h=int(std::ceil(c.h*dpi/96));
        canvas.prepare(w,h,dpi);paint(canvas);checkHR(canvas.target->EndDraw());
        if(kept(name))std::cout<<name<<" "<<w<<"x"<<h<<std::endl;
        FILE* f=nullptr;if(kept(name)&&!fopen_s(&f,name.c_str(),"wb")){fwrite(canvas.pixels,4,size_t(w)*h,f);fclose(f);}
    }
    dark=false;
}
static void smallShots(){
    Target t{};t.item.kind=1;t.item.size=73400320;t.writable=true;
    t.item.label="C:\\Users\\Public\\AppData\\Local\\JetBrains\\Installations\\Rider2026.3\\plugins\\a folder with a rather long name\\lib";
    FileAction erase(t,true),trash(t,false);
    erase.before.files=1254;erase.before.folders=87;erase.before.known=true;erase.before.allocation=erase.before.reclaim=73400320;
    for(auto job:{&erase,&trash}){
        auto q=Question::deletion(*job);q.hover=job==&trash?Question::Agree:Question::None;
        piece(q,job->permanent?"erase":"trash",[&](auto& s){q.paint(s,true);});
    }
    auto q=Question::rights(say(T.denied_all,{{"n","42"}})+"\n"+T.also_ntfs);
    q.chosen=Question::Agree;piece(q,"rights",[&](auto& s){q.paint(s,true);});
    auto m=Menu::commands(t,false);m.chosen=1;piece(m,"menu",[&](auto& s){m.paint(s,true);});
    t.writable=false;auto pale=Menu::commands(t,true);piece(pale,"menu-pale",[&](auto& s){pale.paint(s,false);});
    auto c=Menu::choices({T.start_disks,T.start_system,T.start_last,T.start_fixed},2);piece(c,"choices",[&](auto& s){c.paint(s,true);});
}
#endif
// A made-up disk for the pictures. A folder takes a part of its parent, and what its folders leave is small files.
struct Twig{const char* name;double part;std::vector<Twig> kids;};
static void grow(std::vector<Sector>& out,const Twig& twig,const string& path,U level,double a,double b,double size,U& next){
    double at=a;const U self=next-1;
    for(auto& kid:twig.kids){
        double end=at+(b-a)*kid.part;
        string full=path+char(reader::sep)+kid.name;
        out.push_back({next++,string(kid.name).find('.')==string::npos?1u:0u,level,at,end,B(size*kid.part),full});
        if(level<6)grow(out,kid,full,level+1,at,end,size*kid.part,next);
        at=end;
    }
    if(level>1&&b-at>.0006)out.push_back({none,10,level,at,b,B(size*(b-at)/(b-a)),path,self});
}
static void shots(const fs::path& folder){
    UI ui;ui.prefs.language=language;
    ui.store=std::make_unique<Store>(native(folder/("shots-"+language+".txt")));
    wait(ui,[&]{return !ui.store->loading();},3000);
    ui.prefs.language=language;
    // The pictures of the dark window are asked for with DISK_STUDY_THEME.
    if(std::getenv("DISK_STUDY_THEME"))ui.prefs.theme=DarkTheme;
    ui.applyPrefs();
#ifdef _WIN32
    ui.drives.push_back({L"C:\\","System (C:)","C:",144*giga,true});
    ui.drives.push_back({L"D:\\","Archive (D:)","D:",665300000000ULL,true});
    ui.drives.push_back({L"E:\\","E:","E:"});
    Path camera=L"E:\\Camera",shared=L"\\\\NAS\\Team\\Projects";
#else
    ui.drives.push_back({"/","Macintosh HD","",462420000000ULL,true});
    ui.drives.push_back({"/Volumes/Photos 2024","Photos 2024","",81200000000ULL,true});
    ui.drives.push_back({"/Users/alex","","",0,false,true});
    Path camera="/Volumes/Camera",shared="/Volumes/Team/Projects";
#endif
    shot(ui,960,660,"shot-start.bgra");
    shot(ui,560,660,"shot-start-narrow.bgra");
    ui.prefs.start=LastSource;ui.prefs.source.path=camera;ui.startNote=NoDisk;
    shot(ui,960,660,"shot-note.bgra");
    ui.startNote=Unsure;
    shot(ui,560,660,"shot-note-narrow.bgra");
    ui.prefs=ui.usual();ui.startNote=Looking;
#ifdef _WIN32
    ui.menuShown=[]{return true;};ui.showMenu=[](bool){};
#endif
    ui.activate({Settings});
    shot(ui,960,660,"shot-settings.bgra");
    shot(ui,560,660,"shot-narrow.bgra");
    ui.prefs.start=FixedSource;ui.prefs.source.path=shared;ui.prefs.source.network=true;
    ui.prefs.otherUnits=true;ui.prefs.low=true;ui.prefs.refresh=false;
    shot(ui,960,660,"shot-fixed.bgra");
    shot(ui,560,660,"shot-fixed-narrow.bgra");
    // Every setting is within the lowest window, also with the two rows of a network folder.
    ui.layout(544,490);{Sketch sketch;ui.paint(sketch);}
    U settings=0;
    for(auto& [at,action]:ui.zones){EXPECT(at.y+at.h<=490);settings+=action.cmd==SetCount||action.cmd==ResetPrefs||action.cmd==SetLanguage;}
    EXPECT(settings==3);
    shot(ui,544,490,"shot-fixed-low.bgra");
    ui.prefs=ui.usual();ui.applyPrefs();ui.activate({Settings});
    auto source=folder/"shots";fs::create_directories(source/fs::path(u8"folder"));
    {std::ofstream out(source/fs::path(u8"folder")/"data.bin",std::ios::binary);out<<string(700000,'x');}
    // The first disk stands for the scanned folder, so that the row shows an open disk.
    ui.drives[0].path=native(source);
    ui.start(native(source));
    if(wait(ui,[&]{return scanned(ui);})){
        shot(ui,960,660,"shot-map.bgra");shot(ui,560,660,"shot-map-narrow.bgra");
        Twig tree{"",1,{
            {"Users",.46,{{"Alex",.82,{{"Documents",.34,{{"Projects",.7,{{"DiskEye",.5,{{"cache",.7}}},{"site",.3}}},{"Archive",.2}}},
                {"Video",.28,{{"2026",.6,{{"Holiday",.6,{{"raw",.8}}},{"Home",.3}}},{"Old",.3}}},
                {"Photos",.2,{{"Summer",.5},{"Winter",.3}}},{"Downloads",.1}}},{"Guest",.1},{"Public",.05}}},
            {"Windows",.14,{{"System32",.4,{{"DriverStore",.5}}},{"WinSxS",.35},{"Installer",.1}}},
            {"Program Files",.12,{{"Microsoft Office",.3},{"Adobe",.25,{{"Photoshop",.6}}},{"JetBrains",.2},{"Steam",.1}}},
            {"Games",.11,{{"Cyber",.5,{{"data",.9}}},{"Racing",.3}}},
            {"ProgramData",.06,{{"Docker",.5},{"Package Cache",.3}}},
            {"pagefile.sys",.05},{"hiberfil.sys",.03},{"Temp",.02}}};
        std::vector<Sector> disk;U next=1;
#ifdef _WIN32
        grow(disk,tree,"C:",1,0,1,231e9,next);
#else
        grow(disk,tree,"",1,0,1,231e9,next);
#endif
        // Something in two large folders could not be read.
        for(auto& sector:disk)if(sector.level==1&&(sector.name.ends_with("Users")||sector.name.ends_with("Windows")||sector.name.ends_with("Library")))sector.extra=4;
        // The disk after a scan: a part of its occupied space is not on the map. The frame has all six rings.
        ui.info.rings=6;
        ui.info.occupied=256000000000ULL;ui.info.available=119000000000ULL;ui.info.files=412345;ui.info.folders=51234;
        feed(ui,231000000000ULL,disk);
        shot(ui,960,660,"shot-disk.bgra");shot(ui,560,660,"shot-disk-narrow.bgra");shot(ui,1280,860,"shot-disk-wide.bgra");
        shot(ui,1100,760,"shot-disk-five.bgra");
        // The open disk has gone: its tab stays, the last in the row.
        {
            auto all=ui.drives;ui.drives.erase(ui.drives.begin());
            shot(ui,960,660,"shot-disk-gone.bgra");shot(ui,560,660,"shot-disk-gone-narrow.bgra");
            ui.drives=all;
        }
        // The list alone, as a narrow window shows it in place of the map.
        ui.layout(560,660);ui.compactList=true;shot(ui,560,660,"shot-disk-list-narrow.bgra");ui.compactList=false;
        ui.layout(960,660);
            auto under=[&](const string& name,U ring){
            // The places of the controls are those of the last picture.
            {Sketch sketch;ui.paint(sketch);}
            for(auto& arc:ui.arcs)if(arc.label.ends_with(name)){
                double t=(arc.a+arc.b)*3.141592653589793,rr=(ui.ringFrom(ring)+ui.ringTo(ring))*.5;
                ui.point(ui.cx+rr*std::sin(t),ui.cy-rr*std::cos(t));return;
            }
        };
        under("Video",3);
        shot(ui,960,660,"shot-disk-hover.bgra");
        under("Users",1);
        ui.info.spot=ui.hover.id;ui.info.spotFiles=318204;ui.info.spotBlocked=14;
        shot(ui,960,660,"shot-disk-lock.bgra");
        ui.focus({Issues});
        shot(ui,960,660,"shot-disk-middle.bgra");
        ui.focus({});
        // An open folder has its name in the centre. A long one is cut in the middle.
        for(string name:{"Users","Working papers and reports 2026"}){
            auto way=ui.trail;auto root=ui.info.root;
            ui.trail.push_back({name,1});ui.info.root=1;
            string folder=name.size()>9?"folder-long":"folder";
            shot(ui,960,660,"shot-"+folder+".bgra");shot(ui,560,530,"shot-"+folder+"-narrow.bgra");
            ui.trail=way;ui.info.root=root;
        }
        // The same disk in the middle of a scan.
        ui.info.state=0;feed(ui,96000000000ULL,disk);
        shot(ui,960,660,"shot-disk-scan.bgra");
        under(T.still_counting,1);
        shot(ui,960,660,"shot-disk-rest.bgra");
        ui.focus({});
        // The reports in the smallest window and in the usual one.
        auto report=[&](U kind,U root,const string& label,const std::vector<std::tuple<U,U,U,string>>& rows){
            ui.focus({});ui.title={};ui.title.kind=kind;ui.title.label=label;
            ui.info.state=1;ui.info.root=root;ui.info.count=U(rows.size());ui.trail.clear();ui.arcs.clear();ui.list.clear();
            for(auto& [id,k,extra,name]:rows){Item item{};item.id=id;item.kind=k;item.extra=extra;item.label=name;ui.list.push_back(item);}
            ui.desc=ui.list;
        };
        auto both=[&](const string& name){
            shot(ui,560,530,("shot-"+name+"-narrow.bgra").c_str());shot(ui,960,660,("shot-"+name+".bgra").c_str());
        };
#ifdef _WIN32
        string denied[]={"C:\\System Volume Information","C:\\Users\\Anna\\Documents\\Working papers 2026\\A very long name of a folder with reports"};
#else
        string denied[]={"/Library/Protected","/Users/anna/Documents/Working papers 2026/A very long name of a folder with reports"};
#endif
        ui.info.denied=2;ui.info.errors=126;
        report(14,filter+3,T.no_access,{{1,3,5,denied[0]},{2,3,5,denied[1]}});
        both("access");
        report(12,issues,T.skipped,{{filter+3,12,2,T.no_access},{filter+2,12,120,T.links},{filter+5,12,4,T.other_volumes}});
        ui.scope=7;both("reasons");
        ui.scope=0;ui.info.total=231000000000ULL;both("balance");
    }
    ui.close();
}
#ifdef _WIN32
int wmain(int argc,wchar_t** argv){
    if(argc>=3&&Path(argv[1])==L"--reader"&&Path(argv[2]).ends_with(L"silent-server"))return silentReader();
    if(argc==3&&Path(argv[1])==L"--reader")return reader::run(argv[2]);
    if(argc>=3&&Path(argv[1])==L"--verify")return reader::verify(argv[2]);
    // --bind <settings file> <folder>: settings that open this folder at the start, for a check of the real window.
    if(argc==4&&Path(argv[1])==L"--bind"){
        Prefs p;p.start=FixedSource;
        return describeSource(argv[3],p.source)==Same&&replaceFile(argv[2],writePrefs(p))?0:1;
    }
#else
int main(int argc,char** argv){
    if(argc>=3&&Path(argv[1])=="--reader"&&Path(argv[2]).ends_with("silent-server"))return silentReader();
    if(argc>=3&&Path(argv[1])=="--reader")return reader::run(argv[2],argc==4&&Path(argv[3])=="--limited");
    if(argc>=3&&Path(argv[1])=="--verify")return reader::verify(argv[2]);
    if(argc==4&&Path(argv[1])=="--bind"){
        Prefs p;p.start=FixedSource;
        return describeSource(argv[3],p.source)==Same&&replaceFile(argv[2],writePrefs(p))?0:1;
    }
#endif
    // On a Mac the temporary folder is reached through a link, and a link in the path turns updates off.
    auto folder=fs::canonical(fs::temp_directory_path())/("diskeye-test-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    fs::create_directory(folder);
    languages(folder);
    file();strokes();themes();units();store(folder);panel(folder);launch(folder);behaviour(folder);silence(folder);row(folder);invitation(folder);map(folder);disks();
#ifdef _WIN32
    listings(folder);folderMenu();answer();moving();
#endif
    menus();
    // A made-up language with texts a third longer than the English ones stands for German and the like.
    {
        string longer;
        auto p=builtIn[0].text;
        for(int i=0;i<textCount;++i,p+=std::strlen(p)+1){
            string text=p;
            bool words=text.size()>3&&text.find_first_of("{0123456789")==string::npos&&text!=T.units&&text!=T.units_1024;
            if(words)text.insert(text.find_last_not_of(".…?")+1,text.size()*35/100,'n');
            longer+=text+'\0';
        }
        added.push_back({"long",longer});
    }
    for(auto& code:tongues()){
        language=code;shots(folder);
#ifdef _WIN32
        speak(code);smallShots();
#endif
    }
    for(auto& line:cut){std::cout<<"cut: "<<line<<std::endl;++failures;}
    std::error_code ignored;fs::remove_all(folder,ignored);
    std::cout<<(failures?"settings FAILED":"settings OK")<<std::endl;
    return failures?1:0;
}
