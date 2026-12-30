#pragma once
#include "reader.hpp"
#include "verify.hpp"
#include "labels.hpp"
#include <cctype>
#include <cstring>
#include <functional>
#include <optional>
#include <unordered_map>
#include <memory>
namespace live {
using namespace demo;
using U=uint32_t;using B=uint64_t;using reader::Path;
#include "lang.hpp"
constexpr U none=~0u,issues=none-1,group=0x80000000u,filter=0xffffffc0;
struct Row {B size;double a,b;U id,kind,level,pos,len,extra;B lo,hi;U missed,branch;};
struct DetailInfo{B extra;U scope,state,checked,failed,count,skipped;};
struct Info {B total,logical,size;U files,folders,errors,denied,links,repeats,root,parent,page,count,state,pid,version,checking,checked,uncertain,byKind[8],replay[3];B added,oldMin;U retry,recovered;B occupied,available,device,source;U watch,reads,batches,changes,behind,seeking;B cloneBytes;U cloneGroups,partial;B fileLength,cloneDetail;DetailInfo detail;B reserve,snapshots,retryBefore,retryAfter;U retryCount,newDenied;
    // The folder under the pointer, its files with everything below, the entries in it that could not be read,
    // and the number of rings the frame was built for.
    U spot,spotFiles,spotBlocked,rings;
#ifdef _WIN32
    B systemFlags,mftAllocated,shadowAllocated,shadowUsed;
#endif
};
struct Session;
extern "C" {
#ifdef _WIN32
const Session* live_start(const void*,U);
#else
const Session* live_start(const void*,U,U);
#endif
void live_close(const Session*);
void live_hold(const Session*,U);
void live_choose(const Session*,U,U,U);
void live_seek(const Session*,const char*,U,U);
void live_spot(const Session*,U,U);
void live_rings(const Session*,U);
void live_stop(const Session*);
void live_watch(const Session*,U);
void live_load(U);
void live_detail(const Session*,U);
void live_retry(const Session*,U,U);
void live_removed(const Session*,U,U,B,B,B,B,const char*,U);
void live_space(const Session*,B,B,B);
U live_poll(const Session*,U,Info*,void*,void(*)(void*,const Row*,U,const char*));
}
static_assert(sizeof(Row)==72);
#ifdef _WIN32
static_assert(sizeof(Info)==368);
#else
static_assert(sizeof(Info)==336);
#endif
struct Item:Row {string label;};
// A disk or a folder offered for a scan. The shell adds the short name for a crowded row and,
// once the disk is measured, its free, used and reserved space. `gone` marks the tab of an open disk that is no longer connected.
struct Drive{Path path;string label;string brief;B free=0;bool sized=false,folder=false,gone=false;B used=0,reserve=0;};
struct Hit {int cmd=0;U id=none;bool operator==(const Hit&)const=default;};
enum Cmd {Nothing,Open,Up,Pick,DriveBtn,Stop,Again,Issues,Prev,Next,Details,Home,Close,Back,More,Reveal,OnMap,CopyPath,Crumb,Earlier,Retry,Grant,Forward,CancelCheck,ScrollBar,Refine,LimitedMode,FullMode,Privacy,
    Settings,SetTheme,SetLanguage,SetStart,SetLoad,SetLive,SetUnit,SetCount,SetFolders,PickTarget,SetConnect,ResetPrefs,UndoPrefs,TryAgain,Connect,Small};
// The level of a row tells what it is: 0 is a line of the list, 1 to 6 a sector of that ring of the map,
// then the full path of a line, the folder that owns shared data, and a step of the path to the open folder.
constexpr U pathRow=16,ownerRow=17,crumbRow=18;
// The sector of the first ring for the occupied space of a disk that the scan has not found.
constexpr U unread=17;
// Two fingers on a trackpad. The first points of the way decide for the whole gesture: along the list, which
// scrolls it, or across, which goes back and forward. A slanted way counts as along.
struct Stroke {
    enum Axis {Unknown,Along,Across};
    Axis axis=Unknown;
    double x=0,y=0;
    // How far the list moves by this step of the gesture.
    double move(double dx,double dy){
        if(axis==Along)return dy;
        if(axis==Across)return 0;
        x+=dx;y+=dy;
        if(std::hypot(x,y)<3)return 0;
        axis=std::abs(x)>std::abs(y)*1.5?Across:Along;
        return axis==Along?y:0;
    }
};
// Two colours mixed: `part` of the second one.
inline int blend(int from,int to,double part){
    int c=0;
    for(int s:{0,8,16})c|=int(((from>>s)&255)*(1-part)+((to>>s)&255)*part+.5)<<s;
    return c;
}
// The colour of a sector tells its share of the space the map stands for.
// The steps of the scale are uneven, so small shares differ as clearly as large ones.
constexpr double shareStops[]={0,.025,.08,.18,.38,1};
constexpr int shareTones[]={0x6895c2,0x147ba6,0x008378,0xbf8115,0xc8531a,0x843409};
inline int tone(double share){
    int i=1;
    while(i<5&&share>shareStops[i])++i;
    return blend(shareTones[i-1],shareTones[i],std::clamp((share-shareStops[i-1])/(shareStops[i]-shareStops[i-1]),0.,1.));
}
// How much of its colour a sector keeps: outer rings are paler, and neighbours in a ring differ a little.
// With `even` the answer is one for the whole ring.
inline double ringShade(U level,U id,bool even){return level<2?1:(96-5.*std::min<U>(level-2,8)-(even?6:id*37%13))/100;}
// Relative luminance of a colour: 0 for black, 1 for white.
inline double luminance(int c){
    auto part=[&](int s){double v=((c>>s)&255)/255.;return v<=.04045?v/12.92:std::pow((v+.055)/1.055,2.4);};
    return .2126*part(16)+.7152*part(8)+.0722*part(0);
}
// A number with this many digits after the point.
inline string decimals(double v,int places){
    char s[64]{};
    std::snprintf(s,sizeof(s),"%.*f",places,v);
    string out(s);
    if(auto dot=out.find('.');dot!=string::npos)out.replace(dot,1,digits.point);
    return out;
}
// A share in per cent: with tenths below ten, and without a number for a trace.
inline string percent(double share){
    double v=std::min(share,1.)*100;
    if(v<.05)return "< "+say(T.percent,{{"n","0"+digits.point+"1"}});
    return say(T.percent,{{"n",decimals(v,v<9.95?1:0)}});
}
// Explorer counts by 1024 and the Finder by 1000, and both call the result a gigabyte. Sizes
// are counted as in the file manager of the system, or the other way when the settings say so.
#ifdef _WIN32
constexpr bool systemBinary=true;
#else
constexpr bool systemBinary=false;
#endif
static bool binaryUnits=systemBinary;
string bytes(B s){
    if(systemBinary&&binaryUnits){
        // The digits of Explorer: three of them, the rest is dropped, and 1000 MB is already 0,97 GB.
        // The part below one is taken from the whole number of the next smaller units.
        int u=0;B unit=1;
        while(u<5&&s/unit>=(u?1000:1024)){unit*=1024;++u;}
        B whole=s/unit;
        string out=std::to_string(whole);
        if(u&&whole<100){
            B scale=whole<10?100:10;
            out+=digits.point+std::to_string(scale+s/(unit/1024)%1024*scale/1024).substr(1);
        }
        return out+" "+digits.units[u];
    }
    double step=binaryUnits?1024:1000;int u=0;double d=double(s);
    while(d>=step&&u<5){d/=step;++u;}
    return decimals(d,u&&d<100?1:0)+" "+(binaryUnits?digits.units1024:digits.units)[u];
}
// Keep MB precision for large amounts. Hover shows the original byte count.
string balanceBytes(B value){
    B unit=binaryUnits?1048576:1000000,step=binaryUnits?1024:1000;
    if(value<unit*step||value>=unit*step*10000)return bytes(value);
    auto mb=(value+unit/2)/unit;
    auto fraction=std::to_string(1000+mb%step*1000/step).substr(1);
    return std::to_string(mb/step)+digits.point+fraction+" "+(binaryUnits&&!systemBinary?digits.units1024:digits.units)[3];
}
string num(B i){
    string s=std::to_string(i);
    for(int n=int(s.size())-3;n>0;n-=3)s.insert(n,digits.group);
    return s;
}
// A count in three digits with K or M. Below ten thousand it is short enough as it is.
inline string brief(B n){
    if(n<10000)return num(n);
    bool millions=n>=999500;
    double d=double(n)/(millions?1e6:1e3);
    return decimals(d,d<9.995?2:d<99.95?1:0)+(millions?T.million:T.thousand);
}
// A length of time in words, for a finished scan.
inline string lasting(double ms){
    B s=std::max<B>(1,B(ms/1000+.5));
    return say(s<60?T.seconds:s%60?T.minutes_seconds:T.minutes,{{"m",num(s/60)},{"n",num(s%60)}});
}
string shorten(const string& s,int n){
    if(n<8)n=8;
    std::vector<size_t> loc;
    for(size_t i=0;i<s.size();++i)if((s[i]&192)!=128)loc.push_back(i);
    if(int(loc.size())<=n)return s;
    return s.substr(0,loc[n/3])+"…"+s.substr(loc[loc.size()-n+n/3+1]);
}
#include "actions.hpp"
#include "prefs.hpp"
struct UI {
    double w=960,h=660,cx=0,cy=0,r=0,inner=0,step=0,split=0;
    // The rings of the map. `wanted` is how many the window has room for and `sentRings` how many the core was asked for.
    // `levels` is how many are drawn: no more than the last frame has, so the rings of a window that grew come filled.
    // `band` is the width of the first ring and `step` of every other one.
    U levels=4,wanted=4,sentRings=0;
    double band=0;
    double ringFrom(U level)const{return level<2?inner:inner+band+(level-2)*step;}
    double ringTo(U level)const{return ringFrom(level)+(level<2?band:step);}
    U ringAt(double radius)const{return radius<inner+band?1:U((radius-inner-band)/step)+2;}
    // The map and the list stand between the bars: they begin at `top`, the status bar is `foot` high.
    double top=97,foot=62;
    int rows=10;
    // How far the row of disks is shortened, and the disks left out of it.
    int driveLevel=0;
    std::vector<U> hiddenDrives;
    // Asks the shell to measure the free space of the disks again.
    std::function<void()> sizeDisks;
    U sizedVersion=none;
    double sizedAt=0;
    bool compactList=false,side=true,waiting=false,pressed=false,stopping=false,ready=false;
    std::vector<Drive> drives;
    // The tab of the open disk as the row last had it. It stays in the row when the disk goes away,
    // for as long as its map is on the screen.
    Drive opened;
    std::function<void()> pick;
#ifndef _WIN32
    bool limitedMode=true,limitedSession=false;
    std::function<void(bool)> rememberMode;
    std::function<void()> settings;
    std::function<bool(const Path&)> broad;
#endif
    std::function<bool(const string&)> grant;
    std::function<void(const string&)> reveal,copyPath;
    std::function<bool(const FileAction&)> confirm;
    // Settings. Without a store they live until the application exits.
    Prefs prefs;
    std::unique_ptr<Store> store;
    std::optional<Prefs> undo;
    bool settingsOpen=false,autostart=false,edited=false,picked=false,targetFailed=false;
    // A native list of choices below a point of the window. Returns the chosen line or -1.
    std::function<int(const std::vector<string>&,int,double,double)> choice;
    std::function<bool(Path&)> pickSource;
    // The command in the menu of folders: whether it is there, and a request to add or remove it.
    // Without them the settings have no such row.
    std::function<bool()> menuShown;
    std::function<void(bool)> showMenu;
    bool menuOn=false;
    // Answers about the source to open at the start, the source of the open map
    // and the source picked in the settings.
    std::shared_ptr<Lookup> lookup,remembering,fixing;
    int startNote=Looking;
    Binding chosen;
    // The rule of the units: 1 GB = 1,024 MB.
    static string unitRule(int step,const std::vector<string>& units){return "1 "+units[3]+" = "+num(step)+" "+units[2];}
    static string unitName(bool other){
        if(systemBinary)return other?unitRule(1000,digits.units):T.units_as_explorer;
        return other?unitRule(1024,digits.units1024):T.units_as_finder;
    }
    // The language of the window now, and what the shell writes again when it changes.
    std::optional<string> spoken;
    std::function<void()> renamed;
    void talk(){
        if(spoken==prefs.language)return;
        spoken=prefs.language;speak(prefs.language);
        // The next frame of the core brings the names anew.
        if(session)live_spot(session,anchor,spot);
        if(renamed)renamed();
    }
    // Whether the system is dark, told by the shell, and what the shell does when the theme of the window changes.
    bool systemDark=false;
    std::function<void()> dressed;
    std::optional<U> worn;
    void wear(){
        dark=prefs.theme==SystemTheme?systemDark:prefs.theme==DarkTheme;
        const U now=prefs.theme*2+dark;
        if(worn==now)return;
        worn=now;if(dressed)dressed();
    }
    void applyPrefs(){
        talk();wear();
        binaryUnits=systemBinary!=prefs.otherUnits;live_load(prefs.low);
        if(session)live_watch(session,prefs.refresh);
    }
    void savePrefs(){edited=true;applyPrefs();if(store)store->save(prefs);}
    bool keptPrefs()const{return store&&!store->failed()&&!store->newer();}
    // Take the settings from the file once it has been read, waiting up to the given time.
    bool adoptPrefs(int ms){
        if(!store||!store->loading())return false;
        auto loaded=store->take(ms);
        if(!loaded)return false;
        if(auto more=store->languages();!more.empty()){added=std::move(more);spoken.reset();}
        if(edited)store->save(prefs);
        else prefs=std::move(*loaded);
        applyPrefs();
        return true;
    }
    void note(int reason){startNote=reason;}
    // Open what the settings name for the start. Only for a launch without a path.
    void openRemembered(){
        startNote=Looking;lookup.reset();
        if(prefs.start==SystemDisk){auto disk=systemSource();if(!disk.empty())start(disk);return;}
        if(prefs.start<LastSource)return;
        if(prefs.source.empty()){if(prefs.start==FixedSource)note(NoTarget);return;}
        if(prefs.source.network&&!(prefs.start==FixedSource&&prefs.connect)){note(AskNetwork);return;}
        lookup=look(prefs.source,true);
    }
    // Work that needs no open map: the settings read from the file and the answers about sources.
    bool settle(){
        bool changed=adoptPrefs(0);
        if(autostart&&store&&!store->loading()){
            autostart=false;
            if(!session&&!edited)openRemembered();
            changed=true;
        }
        if(lookup&&lookup->state!=Looking){
            auto job=std::move(lookup);lookup.reset();changed=true;
            if(!session){
                if(job->state==Same){
                    if(!(job->result==prefs.source)){prefs.source=job->result;savePrefs();}
                    start(job->result.path);
                }else note(job->state);
            }
        }
        if(remembering&&remembering->state!=Looking){
            auto job=std::move(remembering);remembering.reset();
            if(job->state==Same){
                chosen=job->result;
                if(prefs.start==LastSource&&!(prefs.source==chosen)){prefs.source=chosen;savePrefs();changed=true;}
            }
        }
        if(fixing&&fixing->state!=Looking){
            auto job=std::move(fixing);fixing.reset();changed=true;
            targetFailed=job->state!=Same;
            if(!targetFailed&&prefs.start==FixedSource){prefs.source=job->result;prefs.connect=false;savePrefs();}
        }
        return changed;
    }
    static string shown(const Path& p){
#ifdef _WIN32
        int n=WideCharToMultiByte(CP_UTF8,0,p.data(),int(p.size()),nullptr,0,nullptr,nullptr);
        string out(size_t(std::max(n,0)),0);
        if(n>0)WideCharToMultiByte(CP_UTF8,0,p.data(),int(p.size()),out.data(),n,nullptr,nullptr);
        return out;
#else
        return p;
#endif
    }
    std::shared_ptr<FileAction> operation;
    U applying=0;
    string notice;
    double progressAt=0;
    Path path;
    const Session* session=nullptr;
    Info info{};
    Item title{};
    std::vector<Item> list,desc,arcs;
    struct CrumbItem{string label;U node;};
    std::vector<CrumbItem> trail;
    size_t trailSkip=0,firstVisible=0;
    void rootTrail(const string& name){
        auto sep=char(reader::sep);
        size_t len=name.size();
        while(len>1&&name[len-1]==sep)--len;
#ifdef _WIN32
        if(name.size()<3||name[1]!=':'||name[2]!=sep){trail.push_back({name,0});return;}
        size_t pos=2;
#else
        if(!name.starts_with('/')){trail.push_back({name,0});return;}
        size_t pos=0;
#endif
        trail.push_back({pos?name.substr(0,pos):"/",none});
        while(++pos<len){
            auto end=std::min(name.find(sep,pos),len);
            if(end>pos)trail.push_back({name.substr(pos,end-pos),none});
            pos=end;
        }
        trail.back().node=0;
    }
    void follow(size_t i){
        if(i>=trail.size()||waiting)return;
        auto& part=trail[i];
        if(part.node!=none)choose(part.node);
        else{
            auto prefix=path;size_t n=0;
            for(size_t j=0;j<=i;++j){
                n=prefix.find(reader::sep,n);
                if(n==Path::npos)return;
                ++n;
            }
            start(prefix.substr(0,i?n-1:n));
        }
    }
    // `place` is the full path of the folder. After a new scan the old numbers mean
    // nothing, so such a view has no `id` and is found again by its path.
    struct View{U id,offset,scope;string place;};
    std::vector<View> history,future;
    U scope=0;
    string rootLabel,target;
    bool seeking=false;
    double resume=-1;
    // Full path of the folder on screen, or of the folder that holds the file on screen.
    // Empty for the reports: they belong to no folder.
    string place()const{
        if(seeking)return target;
        if(!ready||waiting||info.root!=requested||rootLabel.empty())return {};
        std::vector<const string*> names;
        for(auto& part:trail)if(part.node&&part.node<group)names.push_back(&part.label);
        if(!names.empty()&&(title.kind==11||title.kind==8))names.pop_back();
        string folder=rootLabel;
        for(auto name:names){
            if(folder.back()!=char(reader::sep))folder+=char(reader::sep);
            folder+=*name;
        }
        return folder;
    }
    // Open a folder by its path. The view follows the scan down to it.
    void seek(const string& folder,double y){
        if(!session)return;
        target=folder;resume=y;seeking=true;waiting=true;reset();trailSkip=0;
        live_seek(session,folder.data(),U(folder.size()),U(y/39));
    }
    // A new scan of the same source that comes back to the folder on screen.
    void refresh(){
        auto here=place();double y=scrollY;
        auto keep=[](std::vector<View> views){
            std::erase_if(views,[](const View& v){return v.place.empty();});
            for(auto& v:views){v.id=none;v.scope=0;}
            return views;
        };
        auto back=keep(history),ahead=keep(future);
        start(path);
        history=std::move(back);future=std::move(ahead);
        if(!here.empty())seek(here,y);
    }
    double pointerX=-1,pointerY=-1;
    bool pointing=false,dragging=false;
    double scrollY=0,grab=0;
    U fetch=none;
    double viewport()const{return std::clamp(h-top-41-foot,39.,39.*90);}
    double maxScroll()const{return std::max(0.,info.count*39.-viewport());}
    double thumbHeight()const{return std::max(30.,viewport()*viewport()/(viewport()+maxScroll()));}
    double thumbY()const{return top+41+(viewport()-thumbHeight())*scrollY/std::max(1.,maxScroll());}
    bool hasList()const{return ready&&title.kind==1&&(side||compactList||arcs.empty());}
    U topRow()const{return title.kind==1?U(scrollY/39):page;}
    void bufferRows(){
        if(!hasList()||waiting||seeking||!session)return;
        scrollY=std::clamp(scrollY,0.,maxScroll());
        U head=topRow(),end=std::min(info.count,U(std::ceil((scrollY+viewport())/39)));
        U pad=U(std::max(0.,(96-std::ceil(viewport()/39)-1)/2));
        bool inside=page<=head&&page+list.size()>=end;
        if(inside&&fetch==none)return;
        U start=std::min(head>pad?head-pad:0,info.count>96?info.count-96:0);
        if(start!=fetch){fetch=start;live_choose(session,requested,start,scope);}
    }
    bool scrollTo(double y){
        if(!hasList()||waiting||pressed||applying)return false;
        double next=std::clamp(y,0.,maxScroll());
        if(next==scrollY)return false;
        scrollY=next;
        if(hover.cmd==Open&&pointerX>=split)focus({});
        bufferRows();return true;
    }
    bool wheel(double pixels){
        if(!pixels||pressed||waiting)return false;
        if(title.kind==1)return scrollTo(scrollY+pixels);
        if(!ready||title.kind==12||info.count<=U(rows))return false;
        double to=std::clamp(double(page)+std::copysign(std::max(1.,std::round(std::abs(pixels)/39)),pixels),0.,double(info.count-rows));
        if(U(to)==page)return false;
        choose(requested,U(to),false);return true;
    }
    void grabBar(double y){
        if(y<thumbY()||y>=thumbY()+thumbHeight()){
            scrollTo(scrollY+(y<thumbY()?-1:1)*viewport());return;
        }
        dragging=true;grab=y-thumbY();
    }
    bool dragBar(double y){
        return dragging&&scrollTo((y-grab-top-41)*maxScroll()/std::max(1.,viewport()-thumbHeight()));
    }
    U owner=0;string ownerName;
    std::vector<std::pair<demo::Rect,Hit>> zones;
    Hit hover,down;
    U anchor=none,requested=0,page=0;double left=0,right=0,started=0,updated=0,took=0;
    // The folder under the pointer, on the map or in the list: the core counts its files for the hint.
    // `sought` is when the pointer came to it.
    U spot=none;double sought=0;
    // The window waits for an answer of the core, so the shell asks for frames often: a view, a page of the list,
    // a step of an action, or the numbers of the folder under the pointer. The numbers are waited for a second at most.
    bool eager()const{return waiting||operation||fetch!=none||(spot!=none&&info.spot!=spot&&stamp()-sought<1000);}
    string detail;
    ~UI(){close();}
    void close(){
        if(session)live_close(session);
        if(operation)operation->cancelled=true;
        operation.reset();notice.clear();applying=0;
        session=nullptr;info={};title={};history.clear();future.clear();scope=0;trail.clear();trailSkip=0;list.clear();desc.clear();arcs.clear();
        rootLabel.clear();target.clear();seeking=false;resume=-1;
        pressed=stopping=waiting=ready=false;page=requested=0;scrollY=0;fetch=none;reset();opened={};
        picked=false;remembering.reset();
    }
    // `byUser`: the source was picked in the window, so it can become the last choice.
    void start(Path p,bool byUser=false){
        if(operation)return;
        close();path=std::move(p);started=updated=stamp();took=0;stripShown=0;
        waitingShown=false;lookup.reset();startNote=Looking;settingsOpen=false;picked=byUser;sizedVersion=none;
#ifdef _WIN32
        session=live_start(path.data(),U(path.size()*sizeof(Path::value_type)));
#else
        limitedSession=limitedMode&&broad&&broad(path);
        session=live_start(path.data(),U(path.size()),limitedSession);
#endif
        if(!prefs.refresh)live_watch(session,0);
        live_rings(session,wanted);sentRings=wanted;
        waiting=true;
    }
    void reset(){
        dragging=false;pointing=false;hover={};down={};detail.clear();pressed=false;
        // The core no longer keeps a sector on the map nor counts a folder for the pointer.
        if(session&&(anchor!=none||spot!=none))live_spot(session,none,none);
        anchor=none;spot=none;
    }
    void choose(U id,U offset=0,bool remember=true){
        if(!session||id==none)return;
        if(id!=requested)trailSkip=0;
        if(remember&&requested!=id){
            if(!operation)notice.clear();
            history.push_back({requested,topRow(),scope,place()});future.clear();
            if(ready&&title.kind==1)scope=info.root;
            if(id==0)scope=0;
        }
        seeking=false;resume=-1;
        scrollY=offset*39.;fetch=none;
        requested=id;page=offset;waiting=true;reset();live_choose(session,id,page,scope);
    }
    // The core sends names and paths. The words for what is neither a file nor a folder are added here.
    static const char* wordFor(const Row& r){
        switch(r.kind){
        case 9:case 13:return T.shared_files;
        case 10:return T.small_items;
        case 15:return T.apfs_clones;
        case 12:case 14:return r.id==issues?T.skipped:reasonName(r.id-filter);
        }
        return nullptr;
    }
    static const char* reasonName(U code){
        switch(code){
        case 2:return T.links;
        case 3:return T.no_access;
        case 4:return T.cloud;
        case 5:return T.other_volumes;
        case 6:return T.read_errors;
#ifdef _WIN32
        case 7:return T.special_files;
#else
        case 7:return T.special_files_mac;
#endif
        case 8:return T.size_unsure;
        }
        return T.skipped;
    }
    void receive(const Row* p,U n,const char* text){
        list.clear();arcs.clear();desc.clear();trail.clear();ownerName.clear();owner=0;rootLabel.clear();
        for(U i=0;i<n;++i){
            Item t{p[i],string(text+p[i].pos,p[i].len)};
            if(auto word=wordFor(t))t.label=t.label.empty()?word:t.label+" · "+word;
            if(!i)title=std::move(t);
            else if(!t.level)list.push_back(std::move(t));
            else if(t.level==pathRow)desc.push_back(std::move(t));
            else if(t.level==ownerRow){owner=t.id;ownerName=t.label;}
            else if(t.level==crumbRow){if(!t.id){rootLabel=t.label;rootTrail(t.label);}else trail.push_back({t.label,t.id});}
            else arcs.push_back(std::move(t));
        }
        spread();
        if(hover.cmd==Open){
            bool found=false;
            for(auto& a:arcs)if(a.id==hover.id){detail=a.label;found=true;break;}
            for(auto& d:desc)if(d.id==hover.id){detail=d.label;found=true;break;}
            if(!found)reset();
        }else if(hover.cmd==Small){
            auto it=std::find_if(arcs.begin(),arcs.end(),[&](auto& a){return aim(a)==hover;});
            if(it!=arcs.end())detail=it->label;else reset();
        }
        if(anchor!=none&&hover.cmd==Open){
            auto it=std::find_if(arcs.begin(),arcs.end(),[&](auto& a){return a.id==anchor;});
            if(it!=arcs.end()&&it->b>it->a){
                auto a=it->a,b=it->b;
                auto warp=[&](double t){return t<a?t*left/a:t>b?right+(t-b)*(1-right)/(1-b):left+(t-a)*(right-left)/(b-a);};
                for(auto& arc:arcs){arc.a=warp(arc.a);arc.b=warp(arc.b);}
            }
        }
    }
    // At the root of a disk the circle stands for all its occupied space. What the scan has not found yet,
    // or cannot find, takes the last sector of the first ring, and the found sectors move closer to make room.
    void spread(){
        if(title.kind!=1||info.root||info.occupied<=info.size)return;
        double found=double(info.size)/double(info.occupied);
        if(1-found<.0006)return;
        for(auto& a:arcs){a.a*=found;a.b*=found;}
        Item rest{};
        rest.size=info.occupied-info.size;rest.a=found;rest.b=1;rest.id=rest.branch=issues;rest.kind=unread;rest.level=1;
        rest.label=!info.state?T.still_counting:info.state==1?T.not_on_map:T.not_checked;
        arcs.push_back(std::move(rest));
    }
    bool waitingShown=false;
    std::optional<Target> context(Hit selectedHit)const{
        if(!ready||waiting||selectedHit.cmd!=Open||selectedHit.id==none||selectedHit.id==issues||title.kind==12)return {};
        Item item{};
        for(size_t i=0;i<list.size();++i)if(list[i].id==selectedHit.id){
            item=list[i];item.label=desc[i].label;break;
        }
        if(!item.id)for(auto& e:arcs)if(e.id==selectedHit.id){item=e;break;}
        if(!item.id)return {};
        if(item.id>=group||info.state==4||info.state==5||title.kind==13||!validPathText(item.label))item.label.clear();
        // The disk is checked again before any deletion, so an outdated map does not block it.
        bool writable=!item.label.empty()&&info.state==1&&concrete(item.kind)&&!(item.kind==1&&item.extra&2)&&
            (item.lo||item.hi)&&!operation;
        return Target{item,path,info.device,info.source,writable};
    }
    void invoke(int command,const Target& t){
        if(command==Inspect){activate({Open,t.item.id});return;}
        if(t.item.label.empty())return;
        if(command==ShowInFolder&&reveal)reveal(t.item.label);
        if(command==CopyName&&copyPath)copyPath(t.item.label);
        if((command==Trash||command==Erase)&&t.writable&&!operation){
            live_hold(session,1);
            operation=std::make_shared<FileAction>(t,command==Erase);
            notice=T.checking_object;startCheck(operation);
        }
    }
    bool advanceAction(){
        if(!operation)return false;
        auto job=operation;
        int result=job->state.load();
        if(result==Checking){
            U files=job->seen;
            if(files<1000||stamp()-progressAt<200)return false;
            progressAt=stamp();notice=tag(T.checking_files,num(files));return true;
        }
        if(result==Working||result==Updating)return false;
        if(result==Confirm){
            job->state=Working;
            if(confirm&&confirm(*job)&&job==operation){
                notice=job->permanent?T.erasing:T.trashing;
                std::thread([job]{job->state=executeAction(*job);}).detach();
            }else if(job==operation){operation.reset();notice.clear();live_hold(session,0);}
            return true;
        }
        if(result==Finished){
            auto& item=job->target.item;
            job->state=Updating;
            applying=info.version+1;
            if(requested==item.id&&info.root==item.id)choose(info.parent,0,false);
            reset();waiting=true;notice=T.updating_map;
            live_removed(session,item.id,applying,item.lo,item.hi,job->occupied,job->available,
                job->destination.data(),U(job->destination.size()));
            return true;
        }
        operation.reset();live_hold(session,0);
        notice=job->refusal();
        // Without watching nothing else will bring the changed folder back in line.
        if(result!=Unavailable&&info.watch!=1)notice+=string(". ")+T.refresh_the_map;
        return true;
    }
    bool tick(){
        bool settled=settle();
        if(!session||pressed)return settled;
        bool action=advanceAction()||settled;
        if(!session)return action;
        // The core builds as many rings as the window has room for.
        if(sentRings!=wanted){sentRings=wanted;live_rings(session,wanted);}
        bool got=live_poll(session,anchor,&info,this,[](void* self,const Row* p,U n,const char* s){
            static_cast<UI*>(self)->receive(p,n,s);
        });
        if(got){
            if(applying&&info.version!=applying&&info.version!=none)return true;
            seeking=info.seeking;
            if(requested!=info.root){
                requested=info.root;scope=info.root;trailSkip=0;reset();
                // While a folder is sought by path, the core leads and any request would cancel the search.
                if(!seeking)live_choose(session,requested,info.page,scope);
            }
            if(applying){
                notice=operation->permanent?T.erased:T.trashed;
                if(info.version!=applying)notice+=string(". ")+T.refresh_the_map;
                applying=0;operation.reset();reset();live_hold(session,0);
            }
            waiting=false;ready=true;updated=stamp();waitingShown=false;page=info.page;
            if(info.state&&!took)took=updated-started;
            if(!seeking&&resume>=0){scrollY=resume;resume=-1;}
            fetch=none;bufferRows();
            // The root was read: remember the user's choice with the identity of its disk and folder.
            if(picked&&info.state<=2){picked=false;Binding b;b.path=path;remembering=look(std::move(b),false);}
        }
        // The free space on the disk tabs is measured again after the map changes, at most once in five seconds.
        if(sizeDisks&&ready&&info.state&&info.version!=sizedVersion&&stamp()-sizedAt>=5000){
            sizedVersion=info.version;sizedAt=stamp();sizeDisks();
        }
        if(!info.state&&!waitingShown&&!stopping&&stamp()-updated>=500){waitingShown=true;return true;}
        return got||action;
    }
    void layout(double width,double height){
        if(width!=w||height!=h){w=width;h=height;reset();}
        // The list replaces the map only in a narrow window.
        if(w>=700)compactList=false;
        side=w>=700&&!prefs.listHidden;split=side?w-std::clamp(w*.335,300.,420.):w;
        cx=split*.5;cy=(top+h-foot)*.5;
        r=std::max(70.,std::min(split-40,h-top-foot-38)*.5);
        inner=std::clamp(r*.325,58.,90.);
        // A larger circle has more rings, up to six, as long as a ring stays as wide as a name needs.
        // Until the core sends a frame with that many, the map keeps the rings of the last frame.
        // In a small circle the first ring is wider than the others.
        double depth=r-inner;
        wanted=U(std::clamp(int((depth-36)/34)+1,4,6));
        levels=info.rings?std::clamp<U>(info.rings,4,wanted):wanted;
        band=std::max(depth/levels,std::min(36.,depth*.29));step=(depth-band)/(levels-1);
        rows=std::clamp(int((h-top-foot-(title.kind==1?63:84)-(tallHead()?36:0))/39),1,46);
        if(title.kind==1){rows=int(viewport()/39);bufferRows();}
        if(title.kind==12)rows=7;
    }
    // The middle of the map is a button: it leads up, and at the root of a disk to its balance.
    Hit middle()const{return info.root||trail.size()>1?Hit{Up}:info.errors||hasBalance()?Hit{Issues}:Hit{};}
    Hit hit(double x,double y)const{
        for(auto it=zones.rbegin();it!=zones.rend();++it){
            auto b=it->first;if(x>=b.x&&x<b.x+b.w&&y>=b.y&&y<b.y+b.h)return it->second;
        }
        if(settingsOpen)return {};
        if(!session||!ready||title.kind!=1||(!side&&compactList)||arcs.empty())return {};
        double radius=std::hypot(x-cx,y-cy);
        if(radius<inner)return middle();
        if(radius>=r)return {};
        double t=std::atan2(x-cx,cy-y)/turn;if(t<0)t+=1;
        U level=ringAt(radius);
        for(auto& arc:arcs)if(arc.level==level&&arc.a<=t&&t<arc.b)return aim(arc);
        return {};
    }
    // What a sector leads to. Entries too small for sectors of their own share one, and it knows their folder.
    static Hit aim(const Item& arc){return arc.kind==10?Hit{Small,arc.extra}:Hit{Open,arc.id};}
    // Rows of the list that have sectors in the first ring. The rows are sorted by size, so the small ones follow.
    U sectors()const{return U(std::count_if(arcs.begin(),arcs.end(),[](auto& a){return a.level==1&&a.kind!=10&&a.kind!=unread;}));}
    // What a move of the pointer asks the window for: nothing, the hint at its new place, or a new picture.
    enum Redraw{Still,TipMoved,Changed};
    Redraw point(double x,double y){
        if(dragging)return dragBar(y)?Changed:Still;
        if(pressed)return Still;
        auto over=hit(x,y);
        bool told=pointing,onMap=pointerX<split,moved=x!=pointerX||y!=pointerY;
        bool changed=focus(over);
        pointerX=x;pointerY=y;
        pointing=(over.cmd==Open||over.cmd==Small)&&title.kind==1;
        if(changed||pointing!=told||(pointing&&onMap!=(x<split)))return Changed;
        return moved&&pointing?TipMoved:Still;
    }
    bool focus(Hit a){
        if(a==hover||pressed)return false;
        U pin=anchor,counted=spot;
        pointing=false;hover=a;detail.clear();anchor=none;spot=none;
        if(a.cmd==Open){
            for(auto& arc:arcs)if(arc.id==a.id){
                detail=arc.label;
                if(a.id!=none){anchor=arc.id;left=arc.a;right=arc.b;}
                break;
            }
            for(auto& row:desc)if(row.id==a.id)detail=row.label;
            // The hint with the numbers of a folder belongs to the view of a folder.
            if(title.kind==1&&a.id<group){
                for(auto& arc:arcs)if(arc.id==a.id&&arc.kind==1)spot=a.id;
                for(auto& row:list)if(row.id==a.id&&row.kind==1)spot=a.id;
            }
            if(spot!=none)sought=stamp();
        }else if(a.cmd==Small)for(auto& arc:arcs)if(aim(arc)==a)detail=arc.label;
        // The core keeps the sector under the pointer on the map and counts the files of the folder under it.
        if((anchor!=pin||spot!=counted)&&session)live_spot(session,anchor,spot);
        return true;
    }
    // The list of choices opens under the control that asked for it.
    int ask(Hit from,const std::vector<string>& items,int current){
        if(!choice)return -1;
        for(auto& zone:zones)if(zone.second==from)return choice(items,current,zone.first.x,zone.first.y+zone.first.h);
        return choice(items,current,w*.5,h*.5);
    }
    // Whether there is a view to go back or forward to.
    bool leads(Cmd way)const{
        if(settingsOpen)return way==Back;
        return !waiting&&!applying&&(way==Back?!history.empty()||info.root:!future.empty());
    }
    void activate(Hit a){
        pressed=false;
        if(applying)return;
        // Any action in the window is newer than the answer about the source to open at the start.
        if(a.cmd!=Nothing&&a.cmd!=TryAgain)lookup.reset();
        if(operation&&(a.cmd==Pick||a.cmd==DriveBtn||a.cmd==Again||a.cmd==Close||a.cmd==Grant||a.cmd==Retry))return;
        switch(a.cmd){
        case CancelCheck:
            if(operation&&operation->state!=Working){operation->cancelled=true;operation.reset();notice.clear();live_hold(session,0);}
            break;
        case Details:
            // A wide window shows the list beside the map and remembers the choice. A narrow one shows the list in place of the map.
            if(w>=700){prefs.listHidden=!prefs.listHidden;savePrefs();}else compactList=!compactList;
            reset();break;
        case Close:close();break;
        case Pick:pick();break;
        case Settings:
            settingsOpen=!settingsOpen;undo.reset();targetFailed=false;reset();
            if(settingsOpen&&menuShown)menuOn=menuShown();
            break;
        case SetLive:undo.reset();prefs.refresh=!prefs.refresh;savePrefs();break;
        case SetCount:undo.reset();prefs.exact=!prefs.exact;savePrefs();break;
        case SetFolders:if(showMenu){showMenu(!menuOn);menuOn=menuShown();}break;
        case SetConnect:undo.reset();prefs.connect=!prefs.connect&&prefs.source.network;savePrefs();break;
        case SetTheme:{
            const char* names[]={T.theme_system,T.theme_light,T.theme_dark};
            int got=ask(a,{names[0],names[1],names[2]},int(prefs.theme));
            if(got<0||got==int(prefs.theme))break;
            undo.reset();prefs.theme=U(got);savePrefs();break;
        }
        case SetLanguage:{
            auto codes=tongues();
            std::vector<string> names{T.system_language};
            int current=0;
            for(auto& code:codes){names.push_back(tongueName(code));if(code==prefs.language)current=int(names.size())-1;}
            int got=ask(a,names,current);
            if(got<0||got==current)break;
            undo.reset();prefs.language=got?codes[got-1]:"";savePrefs();break;
        }
        case SetStart:case SetLoad:case SetUnit:{
            const std::vector<string> lists[3]={
                {T.start_disks,T.start_system,T.start_last,T.start_fixed},
                {T.load_auto,T.load_low},{unitName(false),unitName(true)}};
            int current=a.cmd==SetStart?int(prefs.start):a.cmd==SetLoad?int(prefs.low):int(prefs.otherUnits);
            int got=ask(a,lists[a.cmd==SetStart?0:a.cmd==SetLoad?1:2],current);
            if(got<0||got==current)break;
            undo.reset();
            if(a.cmd==SetStart){
                prefs.start=U(got);prefs.connect=false;targetFailed=false;
                prefs.source=got==LastSource?chosen:Binding{};
            }else if(a.cmd==SetLoad)prefs.low=got==1;
            else prefs.otherUnits=got==1;
            savePrefs();break;
        }
        case PickTarget:{
            std::vector<string> items;std::vector<Path> places;
            for(auto& d:drives){items.push_back(called(d));places.push_back(d.path);}
            if(session&&std::none_of(places.begin(),places.end(),[&](auto& p){return p==path;})){
                items.push_back(say(T.open_folder,{{"path",shorten(shown(path),44)}}));places.push_back(path);
            }
            items.push_back(string(T.choose_folder)+"…");
            int got=ask(a,items,-1);
            if(got<0)break;
            Binding b;
            if(got<int(places.size()))b.path=places[got];
            else if(!pickSource||!pickSource(b.path))break;
            undo.reset();targetFailed=false;fixing=look(std::move(b),false);break;
        }
        case ResetPrefs:{
            auto fresh=usual();
            if(fresh==prefs)break;
            // The way back never connects to a network by itself.
            undo=prefs;undo->connect=false;prefs=fresh;targetFailed=false;savePrefs();break;
        }
        case UndoPrefs:if(undo){prefs=*undo;undo.reset();savePrefs();}break;
        case TryAgain:if(!session)openRemembered();break;
        case Connect:if(!session&&!prefs.source.empty())start(prefs.source.path);break;
#ifndef _WIN32
        case LimitedMode:case FullMode:
            if(!session){
                limitedMode=a.cmd==LimitedMode;
                if(rememberMode)rememberMode(limitedMode);
            }
            break;
        case Privacy:if(settings)settings();break;
#endif
        case DriveBtn:
            if(a.id<drives.size()){
                // The open disk goes back to its root. A new scan of it is a separate command.
                if(session&&info.state<=2&&drives[a.id].path==path){if(ready&&info.root)choose(0);}
                else start(drives[a.id].path,true);
            // The tab of a disk that has gone leads to the root of its map.
            }else if(a.id==drives.size()&&session&&opened.path==path&&ready&&info.root)choose(0);
            break;
        case More:
            // The disks that did not fit are offered as a list.
            if(choice&&!hiddenDrives.empty()){
                auto offered=hiddenDrives;
                std::vector<string> items;
                for(U i:offered)items.push_back(called(i<drives.size()?drives[i]:opened));
                int got=ask({More},items,-1);
                if(got>=0&&got<int(offered.size()))activate({DriveBtn,offered[got]});
            }
            break;
        case Refine:
            if(session&&!operation&&!waiting&&info.state==1&&info.root<group&&info.watch<3){
                notice.clear();stopping=false;info.state=0;info.detail.state=1;updated=stamp();waitingShown=false;
                live_detail(session,info.root);
            }break;
        case Stop:if(session&&!info.state){stopping=true;live_stop(session);}break;
        case Again:if(!path.empty())refresh();break;
        case Crumb:follow(a.id);break;
        case Earlier:trailSkip=!a.id&&firstVisible?trail.size()-firstVisible:0;reset();break;
        case Up:if(isReport())activate({Back});else if(trail.size()>1)follow(trail.size()-2);else if(info.root)choose(info.parent);break;
        case Reveal:case CopyPath:
            if(!waiting&&a.id<desc.size()&&desc[a.id].label.find("\xef\xbf\xbd")==string::npos){
                if(a.cmd==Reveal&&reveal)reveal(desc[a.id].label);
                else if(a.cmd==CopyPath&&copyPath)copyPath(desc[a.id].label);
            }
            break;
        case Retry:case Grant:{
            if(!session||waiting||info.state!=1||!info.denied)break;
            if(a.id!=none&&a.id!=info.root)break;
            string description=a.id==none?say(T.denied_all,{{"n",num(info.denied)}}):title.label;
            if(a.id!=none)for(auto& d:desc)if(d.id==a.id)description=d.label;
#ifdef _WIN32
            if(a.cmd==Grant&&a.id==none&&!scope&&path.size()==3&&info.occupied)
                description+=string("\n")+T.also_ntfs;
#endif
            if(a.cmd==Grant&&(!grant||!grant(description)))break;
            reset();stopping=false;info.state=0;info.retry=1;updated=stamp();waitingShown=false;
            live_retry(session,a.id,a.cmd==Grant);break;
        }
        case OnMap:choose(owner);break;
        case Home:choose(0);break;
        case Back:case Forward:{
            // From the settings the way back is to the map.
            if(settingsOpen){if(a.cmd==Back)activate({Settings});break;}
            auto& from=a.cmd==Back?history:future;
            auto& to=a.cmd==Back?future:history;
            if(!from.empty()&&!waiting){
                to.push_back({requested,topRow(),scope,place()});
                auto v=from.back();from.pop_back();
                if(v.id==none)seek(v.place,v.offset*39.);
                else{scope=v.scope;choose(v.id,v.offset,false);}
            }else if(a.cmd==Back&&!waiting&&info.root)choose(info.parent);
            break;
        }
        case Issues:if(info.root==issues)activate({Back});else if(info.errors||hasBalance())choose(issues);break;
        case Prev:if(page)choose(requested,page>U(rows)?page-rows:0,false);break;
        case Next:if(page+rows<info.count)choose(requested,page+rows,false);break;
        case Open:
            // The sector of the unread space leads where the button of the balance does.
            if(a.id==issues&&title.kind==1)activate({Issues});
            else if(a.id!=none&&a.id!=info.root&&!waiting)choose(a.id);
            break;
        case Small:
            if(waiting)break;
            if(a.id!=info.root){choose(a.id);break;}
            // The small entries of the open folder are in its list.
            if(!hasList()){if(w>=700){prefs.listHidden=false;savePrefs();}else compactList=true;layout(w,h);}
            scrollTo(sectors()*39.);break;
        }
    }
    void key(int k){
        // In the settings Esc only closes them: a running scan goes on.
        if(settingsOpen){if(k==0||k==4)activate({Settings});return;}
        if(k==0)activate({operation?CancelCheck:Back});
        if(k==2)activate(hover);
        if(k==3)activate({Pick});
        if(k==4)activate({Stop});
        if((k==1||k==-1)&&!list.empty()){
            if(hasList()){
                U at=topRow();
                for(U i=0;i<list.size();++i)if(list[i].id==hover.id){
                    at=U(std::clamp(double(page+i)+k,0.,std::max(0.,double(info.count)-1)));break;
                }
                if(at*39.<scrollY)scrollTo(at*39.);
                else if((at+1)*39.>scrollY+viewport())scrollTo((at+1)*39.-viewport());
                if(at>=page&&at-page<list.size())focus({Open,list[at-page].id});
                return;
            }
            int n=std::min(rows,int(list.size())),at=k==1?-1:n;
            for(int i=0;i<n;++i)if(list[i].id==hover.id)at=i;
            at+=k;
            if(at<0)activate({Prev});else if(at>=n)activate({Next});else focus({Open,list[at].id});
        }
    }
    // The tab of the open disk and its map show one number, also while the map follows the changes.
    B freeOf(const Drive& d)const{
        return session&&ready&&!d.gone&&d.path==path&&(info.occupied||info.available)?info.available:d.free;
    }
    // The disks were measured again. The core takes the answer for the open one: by itself it
    // measures the disk at the start of a scan and after changes on the map.
    void measured(){
        if(!session||operation||!(info.occupied||info.available))return;
        for(auto& d:drives)if(d.path==path&&d.used){
            if(d.used!=info.occupied||d.free!=info.available)live_space(session,d.used,d.free,d.reserve);
            return;
        }
    }
    bool hasBalance()const{return ready&&!info.root&&info.state==1&&(info.occupied||info.available);}
    bool isReport()const{return title.kind==12||title.kind==14;}
    // The folders without access offer two commands. In a narrow window they stand under the note, not beside it.
    bool tallHead()const{
        return w<700&&ready&&info.state==1&&info.denied&&((title.kind==14&&info.root==filter+3)||(title.kind==11&&title.extra==3));
    }
    string copyText()const{
        if(!detail.empty())return detail;
        if(title.kind==13)return {};
        return isReport()?string():title.label;
    }
    // Shares and colours are counted from the occupied space at the root of a disk, and from the open folder elsewhere.
    bool diskShares()const{return ready&&!info.root&&title.kind==1&&info.occupied;}
    B shareBase()const{return std::max<B>(1,diskShares()?std::max(info.occupied,info.size):info.size);}
    bool hinted()const{return pointing&&(hover.cmd==Open||hover.cmd==Small)&&title.kind==1&&!detail.empty();}
    // The start screen may have a surface of its own, which never shows the settings or the map.
    template<class Surface>static constexpr bool fullSurface=!requires{ Surface::startOnly; };
    template<class Surface>static double extent(Surface& s,const string& value,int sz){
        if constexpr(requires{ s.textWidth(value,sz); })return std::ceil(s.textWidth(value,sz));
        else return double(value.size())*sz*.55;
    }
    // A box with rounded corners, where the surface can draw one.
    template<class Surface>static void rounded(Surface& s,demo::Rect r,double radius,int col){
        if constexpr(requires{ s.round(r,radius,col); })s.round(r,radius,col);
        else s.box(r,col);
    }
    // A red lock, for a folder with something inside that could not be read. On a sector it stands on a white plate.
    template<class Surface>static void padlock(Surface& s,double x,double y,bool plate){
        std::array<demo::Point,26> shape;
        if(plate){
            for(int i=0;i<20;++i)shape[i]={x+9.5*std::sin(turn*i/20),y-9.5*std::cos(turn*i/20)};
            s.polygon(shape.data(),20,white,false);
        }
        int n=0;
        for(int i=0;i<=12;++i){double t=turn*(.75+i/24.);shape[n++]={x+3.7*std::sin(t),y-1.2-3.7*std::cos(t)};}
        for(int i=12;i>=0;--i){double t=turn*(.75+i/24.);shape[n++]={x+2.1*std::sin(t),y-1.2-2.1*std::cos(t)};}
        const int col=plate?red.day:int(red);
        s.polygon(shape.data(),n,col,false);
        rounded(s,{x-4.5,y-1.5,9,7},1.5,col);
    }
    // The hint beside the pointer. It is drawn apart from the map, so that a window can move it over a finished picture.
    struct Tip{string path,amount,note,lock;double w=0,h=0;};
    Tip tip;
    // Write the hint about what is under the pointer. Without anything to tell its width is zero.
    template<class Surface>void tell(Surface& s){
        tip={};
        if(!session||settingsOpen||operation||!hinted())return;
        const Item* over=nullptr;
        for(auto& e:list)if(Hit{Open,e.id}==hover)over=&e;
        if(!over)for(auto& e:arcs)if(aim(e)==hover){over=&e;break;}
        U kind=over?over->kind:0;B size=over?over->size:0;
        auto word=insteadOfSize(kind);
        tip.amount=word?word:dot(bytes(size),percent(double(size)/shareBase()));
        // A folder also tells its files and what could not be read in it, as soon as the core has counted them.
        // Its line is kept from the start, so that the hint does not change its size under the pointer.
        if(kind==1&&info.spot==hover.id){
            tip.note=tag(T.files,num(info.spotFiles));
        }else if(kind==9)tip.note=sharedMeaning();
        else if(kind==10)tip.note=hover.id==info.root?T.small_show:T.small_open;
        // What the lock on the sector or in the row means: how many entries inside were not read.
        if(kind==1&&(over->extra&4)){
            if(info.spot==hover.id&&info.spotBlocked)tip.lock=dot(tag(T.not_read,num(info.spotBlocked)),"");
            tip.lock+=T.lock_meaning;
        }
        double most=std::min(w-24.,580.);
        tip.path=detail;
        if(extent(s,tip.path,14)>most-26){
            int n=int((most-26)/7);
            do{tip.path=shorten(detail,n);n-=4;}while(n>=8&&extent(s,tip.path,14)>most-26);
        }
        tip.w=std::min(most,std::max({extent(s,tip.path,14),extent(s,tip.amount,16),extent(s,tip.note,13),
            tip.lock.empty()?0.:extent(s,tip.lock,13)+27})+26.);
        tip.h=(kind==1||!tip.note.empty()?84:62)+(tip.lock.empty()?0:26);
    }
    static const char* sharedMeaning(){
#ifdef _WIN32
        return T.shared_meaning;
#else
        return T.shared_meaning_mac;
#endif
    }
    // What stands in the place of the size of an entry that was not read. Nothing for a file and a folder.
    static const char* insteadOfSize(U kind){
        return kind==3?T.no_access:kind==2?T.link:kind==4?T.cloud:kind==5?T.other_volume:kind==6?T.error:kind==7?T.skipped:nullptr;
    }
    // The name of a disk or a folder in the row. The home folder has a name of the language.
    static string called(const Drive& d){return d.folder&&d.label.empty()?T.my_folder:d.label;}
    // The settings as they are before any change. The language, the theme and the look of the window are not among them.
    Prefs usual()const{
        Prefs fresh;
        fresh.language=prefs.language;fresh.theme=prefs.theme;fresh.window=prefs.window;fresh.listHidden=prefs.listHidden;fresh.listWidth=prefs.listWidth;
        return fresh;
    }
    // A scan or a check that is still going on.
    bool scanning()const{return session&&(!ready||!info.state);}
    bool busy()const{return !settingsOpen&&(scanning()||(session&&info.state==1&&(info.retry==1||info.detail.state==1)));}
    // How much of a disk is found, from its occupied space. The whole of a folder is not known before the end: -1.
    double progress()const{
        if(!scanning()||!ready||!info.occupied)return -1;
        return std::min(.99,double(std::max(info.total,info.root?0:info.size))/double(info.occupied));
    }
    // The strip of the work in progress stands at the top of the status bar. It moves between the pictures of the map,
    // so a window draws it by itself. The found part grows smoothly, and an unknown one is a piece that runs along.
    static constexpr double stripHeight=4;
    double stripShown=0,stripAt=0;
    std::pair<double,double> strip(double now){
        double done=progress(),passed=std::clamp(now-stripAt,0.,1000.);
        stripAt=now;
        if(done<0){
            stripShown=0;
            double head=std::fmod(now,1500.)/1500*1.35;
            return {std::clamp(head-.35,0.,1.),std::min(head,1.)};
        }
        stripShown=done<stripShown?done:stripShown+(done-stripShown)*(1-std::exp(-passed/180));
        return {0,stripShown};
    }
    template<class Surface>void paintStrip(Surface& s,demo::Rect at,double now){
        auto [from,to]=strip(now);
        s.box(at,track);
        if(to>from)s.box({at.x+at.w*from,at.y,at.w*(to-from),at.h},blue);
    }
    demo::Rect stripPlace()const{return {0,h-foot,w,stripHeight};}
    demo::Rect tipPlace()const{
        return {std::clamp(pointerX+15.,10.,std::max(10.,w-tip.w-10.)),
            pointerY+23+tip.h<h-8?pointerY+21:pointerY-tip.h-14,tip.w,tip.h};
    }
    template<class Surface>void paintTip(Surface& s,demo::Rect at)const{
        s.box(at,bubble);
        auto line=[&](const string& str,double x,double y,double hh,int sz,int col,bool bold){
            s.text(str,demo::Rect{at.x+x,at.y+y,at.w-x-11,hh},sz,col,bold,0);
        };
        line(tip.path,13,5,24,14,white,true);
        line(tip.amount,13,27,28,16,0xaddaff,true);
        if(!tip.note.empty())line(tip.note,13,54,22,13,0xc5d0e0,false);
        if(!tip.lock.empty()){padlock(s,at.x+22.5,at.y+tip.h-19,true);line(tip.lock,40,tip.h-30,22,13,white,false);}
    }
    // A window that moves the hint and the strip by itself asks for the picture without them.
    template<class Surface>void paint(Surface& s,bool withTip=true){
        zones.clear();
        auto box=[&](double x,double y,double ww,double hh,int col){s.box({x,y,ww,hh},col);};
        auto text=[&](string str,double x,double y,double ww,double hh,int sz,int col,bool bold=false,int al=0){
            s.text(str,demo::Rect{x,y,ww,hh},sz,col,bold,al);
        };
        auto round=[&](double x,double y,double ww,double hh,int col,double radius=7){rounded(s,{x,y,ww,hh},radius,col);};
        // The main button is filled. Any other one is white in a thin frame.
        auto button=[&](string str,double x,double y,double ww,Hit action,bool main=false,bool on=false){
            bool hot=hover==action;
            if(main)round(x,y,ww,32,hot?deepSolid:solid);
            else{round(x,y,ww,32,on?edge:rule);round(x+1,y+1,ww-2,30,hot||on?selected:paper,6);}
            text(str,x+3,y,ww-6,32,13,main?white:on||hot?int(blue):int(ink),true,1);
            zones.push_back({{x,y,ww,32},action});
        };
        box(0,0,w,h,paper);
        auto measure=[&](const string& value,int sz){return extent(s,value,sz);};
        // A name cut in the middle to fit the room. Below eight characters it is not cut any more: the surface ends it.
        auto squeezed=[&](const string& name,int sz,double room){
            string value=name;
            for(int n=int(name.size());n>8&&measure(value,sz)>room;){n=std::max(8,n*3/4);value=shorten(name,n);}
            return value;
        };
        // The width of a button: the usual one, or more for a long word.
        auto buttonWidth=[&](const string& label,double usual){return std::max(usual,std::ceil(measure(label,13))+22);};
        // A note too long for its place loses its last sentences first, then the end of the line.
        auto fitted=[&](string value,int sz,double room){
            for(auto dot=value.rfind(". ");dot!=string::npos&&measure(value,sz)>room;dot=value.rfind(". "))value.erase(dot+1);
            if(measure(value,sz)<=room)return value;
            while(!value.empty()&&measure(value+"…",sz)>room){
                // One character at a time: the bytes that continue it go first.
                while(!value.empty()&&(static_cast<unsigned char>(value.back())&0xc0)==0x80)value.pop_back();
                if(!value.empty())value.pop_back();
            }
            while(!value.empty()&&value.back()==' ')value.pop_back();
            return value+"…";
        };
        if constexpr(fullSurface<Surface>)if(settingsOpen){
            text(fitted(T.settings,18,w-416),20,12,w-416,32,18,ink,true);
            button("×",w-45,12,31,{Settings});
            box(0,56,w,1,rule);
            double cw=std::min(w-32.,640.),x0=std::floor((w-cw)*.5),y=62,control=230;
            bool narrow=cw<500;
            // In a low window the rows stand closer, so that the last one stays above its edge.
            const double source=prefs.start!=FixedSource?0:!prefs.source.empty()&&prefs.source.network?94:58;
            const double pitch=narrow?62:std::clamp(std::floor((h-104-source)/(showMenu?6:5)),49.,62.);
            // A rounded track of the given colour, for the switches.
            auto pill=[&](double px,double py,double pw,double ph,int col){
                if constexpr(requires{ s.polygon((demo::Point*)nullptr,0,0,false); }){
                    demo::Point pts[26];int n=0;double rr=ph*.5;
                    for(int i=0;i<=12;++i){double t=turn*(.25+i/24.);pts[n++]={px+rr+rr*std::cos(t),py+rr+rr*std::sin(t)};}
                    for(int i=0;i<=12;++i){double t=turn*(.75+i/24.);pts[n++]={px+pw-rr+rr*std::cos(t),py+rr+rr*std::sin(t)};}
                    s.polygon(pts,n,col,false);
                }else box(px,py,pw,ph,col);
            };
            auto toggle=[&](double px,double py,bool on,Hit action){
                pill(px,py,36,20,on?solid:idle);
                pill(on?px+19:px+3,py+3,14,14,white);
                zones.push_back({{px-8,py-6,52,32},action});
            };
            auto select=[&](demo::Rect at,string value,Hit action){
                bool hot=hover==action;
                round(at.x,at.y,at.w,at.h,rule);round(at.x+1,at.y+1,at.w-2,at.h-2,hot?selected:paper,6);
                text(squeezed(value,13,at.w-44),at.x+12,at.y,at.w-40,at.h,13,hot?blue:ink,true);
                if constexpr(requires{ s.polygon((demo::Point*)nullptr,0,0,false); }){
                    double mx=at.x+at.w-19,my=at.y+at.h*.5;
                    demo::Point mark[3]={{mx-5,my-3},{mx+5,my-3},{mx,my+3}};
                    s.polygon(mark,3,hot?blue:muted,false);
                }
                zones.push_back({at,action});
            };
            // A row: the name and a hint on the left, the control on the right or below.
            auto line=[&](const string& name,const string& hint,bool tight=false)->demo::Rect{
                if(y>62)box(x0,y,cw,1,rule);
                bool below=narrow&&!tight;
                double room=below?cw:cw-(tight?60:control+16);
                const double top=y+std::floor((pitch-42)*.5);
                text(name,x0,top,room,22,14,ink,true);
                text(fitted(hint,12,room),x0,top+21,room,20,12,muted);
                demo::Rect at=below?demo::Rect{x0,y+58,cw,32}:demo::Rect{x0+cw-control,y+std::floor((pitch-32)*.5),control,32};
                y+=below?100:pitch;
                return at;
            };
            // The language and the theme stand beside the title, so that they are easy to find for one who cannot read the rest.
            const char* themes[]={T.theme_system,T.theme_light,T.theme_dark};
            select({w-385,12,160,32},themes[prefs.theme],{SetTheme});
            select({w-217,12,162,32},prefs.language.empty()?T.system_language:tongueName(prefs.language),{SetLanguage});
            const char* starts[]={T.start_disks,T.start_system,T.start_last,T.start_fixed};
            string hint=T.start_disks_hint;
            if(prefs.start==SystemDisk){
#ifdef _WIN32
                hint=say(T.start_system_hint,{{"disk",shown(systemSource()).substr(0,2)}});
#else
                hint=T.start_system_hint_mac;
#endif
            }else if(prefs.start==LastSource){
                hint=prefs.source.empty()?T.start_last_empty:say(T.start_last_hint,{{"path",shorten(shown(prefs.source.path),40)}});
            }else if(prefs.start==FixedSource){
                hint=prefs.source.empty()?T.start_fixed_empty:
                    prefs.source.network&&!prefs.connect?T.start_fixed_network:T.start_fixed_hint;
            }
            select(line(T.at_start,hint),starts[std::min<U>(prefs.start,FixedSource)],{SetStart});
            if(prefs.start==FixedSource){
                bool net=!prefs.source.empty()&&prefs.source.network;
                double hh=(narrow?84:48)+(net?36:0);
                box(x0,y,cw,hh,pane);
                text(targetFailed?T.target_failed:T.target,x0+12,y+8,narrow?cw-24:cw-control-36,32,13,targetFailed?red:ink);
                string value=fixing?T.checking:prefs.source.empty()?T.choose:shown(prefs.source.path);
                select(narrow?demo::Rect{x0+12,y+44,cw-24,32}:demo::Rect{x0+cw-control-12,y+8,control,32},value,{PickTarget});
                if(net){
                    double ty=y+hh-36;
                    text(T.connect_at_start,x0+12,ty,cw-80,32,13,ink);
                    toggle(x0+cw-48,ty+6,prefs.connect,{SetConnect});
                }
                y+=hh+10;
            }
            select(line(T.load,prefs.low?T.load_low_hint:T.load_auto_hint),prefs.low?T.load_low:T.load_auto,{SetLoad});
            auto at=line(T.live_updates,prefs.refresh?T.live_updates_on:T.live_updates_off,true);
            toggle(x0+cw-38,at.y+6,prefs.refresh,{SetLive});
            select(line(T.size_units,!prefs.otherUnits?unitRule(systemBinary?1024:1000,digits.units)+".":
                        systemBinary?T.units_larger:T.units_smaller),
                   unitName(prefs.otherUnits),{SetUnit});
            constexpr B sample=1549451;
            at=line(T.short_counts,say(prefs.exact?T.short_counts_off:T.short_counts_on,{{"short",brief(sample)},{"full",num(sample)}}),true);
            toggle(x0+cw-38,at.y+6,!prefs.exact,{SetCount});
            if(showMenu){
                at=line(T.folder_menu,T.folder_menu_hint,true);
                toggle(x0+cw-38,at.y+6,menuOn,{SetFolders});
            }
            box(x0,y,cw,1,rule);
            string saved=undo?T.settings_reset:!keptPrefs()?T.settings_temporary:
                prefs.start==FixedSource&&prefs.source.empty()?T.settings_no_target:T.settings_saved;
            string way=undo?T.undo:T.reset_settings;
            double wayWidth=buttonWidth(way,180);
            text(saved,x0,y+8,cw-wayWidth-10,32,12,muted);
            if(undo||!(usual()==prefs)){
                Hit action{undo?UndoPrefs:ResetPrefs};
                text(way,x0+cw-wayWidth,y+8,wayWidth,32,13,hover==action?deep:blue,false,2);
                zones.push_back({{x0+cw-wayWidth,y+8,wayWidth,32},action});
            }
            return;
        }
        bool compactAction=w<670;
        // A square button of the top bar. Returns the colour for a drawn sign.
        auto icon=[&](const string& glyph,double x,Hit action,bool enabled){
            bool hot=enabled&&hover==action;
            if(hot)round(x,10,33,32,selected);
            if(!glyph.empty())text(glyph,x,10,33,32,16,!enabled?faint:hot?blue:ink,false,1);
            if(enabled)zones.push_back({{x,10,33,32},action});
            return hot?blue:ink;
        };
        // Settings: two sliders in the top right corner.
        auto settingsButton=[&]{
            int col=icon("",w-45,{Settings},true);
            box(w-37,20,17,2,col);box(w-37,30,17,2,col);box(w-27,17,3,8,col);box(w-33,27,3,8,col);
        };
        // The sign of a disk or of a folder, fifteen lines wide at the scale of one.
        auto sign=[&](bool folder,double x,double y,double k,int col){
            auto line=[&](double lx,double ly,double lw,double lh){box(x+lx*k,y+ly*k,lw*k,lh*k,col);};
            if(folder){line(0,0,6.5,1.5);line(0,0,1.5,11);line(0,2.5,15,1.5);line(13.5,2.5,1.5,8.5);line(0,9.5,15,1.5);}
            else{
                line(2,0,11,1.5);line(2,0,1.5,4);line(11.5,0,1.5,4);
                line(0,4,15,1.5);line(0,9.5,15,1.5);line(0,4,1.5,7);line(13.5,4,1.5,7);
                line(3,7,2.5,1.5);
            }
        };
        // Disks stand in one row: buttons in the middle of the window before a choice, flat tabs under the path after it.
        // A crowded row first drops the free space, then takes the short names, then hides the disks that do not fit.
        // The row is drawn from `x` and may reach `limit`. Returns where it ends; with `draw` off it only measures.
        auto driveRow=[&](double x,double y,double limit,bool framed,bool draw){
            // The tab of an open disk that has gone is the last one.
            bool gone=session&&!opened.path.empty()&&opened.path==path&&
                std::none_of(drives.begin(),drives.end(),[&](auto& d){return d.path==path;});
            auto at=[&](U i)->const Drive&{return i<drives.size()?drives[i]:opened;};
            auto spare=[&](const Drive& d){
                return d.gone?string("·  ")+T.disk_gone:d.sized&&!d.folder?"·  "+say(T.disk_free,{{"size",bytes(freeOf(d))}}):string();
            };
            auto name=[&](const Drive& d,int level){return level<2||d.brief.empty()?called(d):d.brief;};
            // The button of the disks that did not fit.
            double moreWidth=buttonWidth(T.more_disks,54);
            // A tab holds the sign, the name and, at the first level, the free space.
            // The note of a disk that has gone stays at every level: it is what the tab is kept for.
            auto noted=[&](const Drive& d,int level){return !level||d.gone?spare(d):string();};
            auto width=[&](const Drive& d,int level){
                double ww=measure(name(d,level),13)+43;
                if(auto note=noted(d,level);!note.empty())ww+=std::ceil(measure(note,12)*.97)+7;
                return std::min(ww,level&&!d.gone?190.:300.);
            };
            U count=U(drives.size())+gone,from=0,to=count;
            auto total=[&](int level){double sum=-6;for(U i=0;i<count;++i)sum+=width(at(i),level)+6;return sum;};
            int level=0;
            while(level<2&&x+total(level)>limit)++level;
            if(count&&x+total(level)>limit){
                // The open disk stays in the row with as many neighbours as fit beside the button of the rest.
                for(U i=0;i<count;++i)if(session&&at(i).path==path)from=i;
                double avail=limit-x-moreWidth-6,used=std::min(width(at(from),level),avail)+6;
                to=from+1;
                while(to<count&&used+width(at(to),level)<=avail)used+=width(at(to++),level)+6;
                while(from&&used+width(at(from-1),level)<=avail)used+=width(at(--from),level)+6;
            }
            std::vector<U> hidden;
            for(U i=0;i<count;++i)if(i<from||i>=to)hidden.push_back(i);
            for(U i=from;i<to;++i){
                auto& d=at(i);
                double ww=std::min(width(d,level),limit-x-(hidden.empty()?0:moreWidth+6));
                if(ww<46)break;
                if(draw){
                    // A button has a frame. A tab is flat, and the open one is filled and underlined.
                    Hit tab{DriveBtn,i};
                    bool current=session&&d.path==path,hot=hover==tab,strong=current||framed;
                    if(current&&!d.gone){opened=d;opened.gone=true;}
                    if(framed){round(x,y,ww,32,hot?edge:rule);round(x+1,y+1,ww-2,30,hot?selected:paper,6);}
                    else if(current||hot)round(x,y,ww,32,selected);
                    if(current)box(x+5,y+30,ww-10,2,blue);
                    int col=current||hot?blue:ink;
                    sign(d.folder,x+10,y+11,1,col);
                    string note=noted(d,level);
                    double noteWidth=note.empty()?0:std::ceil(measure(note,12)*.97)+7,nameRoom=ww-43-noteWidth;
                    string label=squeezed(name(d,level),13,nameRoom+1);
                    double labelWidth=std::min(measure(label,13),nameRoom+1);
                    text(label,x+32,y,labelWidth+3,32,13,col,strong);
                    // The measure is of bold text, so a plain name ends a little earlier.
                    if(!note.empty())text(note,x+32+labelWidth*(strong?1:.96)+7,y,noteWidth,32,12,current||hot?blue:muted);
                    zones.push_back({{x,y,ww,32},tab});
                }
                x+=ww+6;
            }
            if(!hidden.empty()){if(draw)button(T.more_disks,x,y,moreWidth,{More});x+=moreWidth+6;}
            if(draw){driveLevel=level;hiddenDrives=std::move(hidden);}
            return x-6;
        };
        // A shortened disk tab tells the rest about itself.
        auto tabHint=[&]{
            if(!driveLevel||hover.cmd!=DriveBtn||hover.id>drives.size())return string();
            if(hover.id==drives.size())return opened.gone&&opened.path==path?dot(called(opened),T.disk_gone):string();
            auto& disk=drives[hover.id];
            return disk.sized&&!disk.folder?dot(disk.label,say(T.disk_free,{{"size",bytes(freeOf(disk))}})):called(disk);
        };
        const string pickLabel=compactAction?T.choose_folder_short:T.choose_folder;
        const double pickWidth=buttonWidth(pickLabel,compactAction?76:136);
        if(!session){
            // Before a choice the disks and the choice of a folder stand in the middle of the window.
            // The bars of the map appear with the first scan.
            settingsButton();
            // Why the source named in the settings did not open by itself. A source that did not open is a failure;
            // a network folder waits for a word; a check in progress and an empty setting only explain.
            struct Note{const char* head;const char* advice;};
            const Note notes[]={
                {"",""},{"",""},{T.note_no_disk,""},{T.note_no_folder,""},{T.note_other_disk,""},
                {T.note_replaced,T.note_replaced_advice},{T.note_no_access,""},
                {T.note_unsure,T.note_unsure_advice},{T.note_network,""},{T.note_no_target,""}};
            auto& told=notes[std::clamp(startNote,0,int(NoTarget))];
            bool checking=bool(lookup),noted=checking||startNote>Same,plain=checking||startNote==NoTarget;
            bool failed=noted&&!plain&&startNote!=AskNetwork;
            string head=checking?T.checking:told.head,advice=checking?"":told.advice;
            string place=noted&&!prefs.source.empty()?shown(prefs.source.path):string();
            Hit act{};string actLabel;double actWidth=0;
            if(noted&&!checking){
                if(startNote==AskNetwork){act={Connect};actLabel=T.connect;actWidth=buttonWidth(actLabel,140);}
                else if(startNote>=NoDisk&&startNote<=NoAccess&&startNote!=Replaced){act={TryAgain};actLabel=T.check_again;actWidth=buttonWidth(actLabel,160);}
            }
            double room=std::max(120.,w-120);
            for(int n=int(place.size());n>=12&&measure(place,13)>room;n-=4)place=shorten(place,n);
            double words=std::min(room,std::max({measure(head,16),place.empty()?0.:measure(place,13),
                advice.empty()?0.:measure(advice,13),actWidth}));
            double lines=24+(place.empty()?0:22)+(advice.empty()?0:22);
            double noteHeight=plain?lines:std::max(40.,lines+(act.cmd?44:0));
            // The row of disks ends with the choice of a folder.
            double rowRoom=w-32-pickWidth-10;
            double tabs=drives.empty()?0:driveRow(0,0,rowRoom,true,false);
            double rowWidth=tabs+(drives.empty()?0:10)+pickWidth;
            double height=131;
#ifndef _WIN32
            height+=85;
#endif
            if(noted)height+=26+noteHeight;
            double y=std::max(52.,std::floor((h-height)*.5)-15);
            text(T.start_question,8,y,w-16,44,26,ink,true,1);
            text(T.start_hint,10,y+45,w-20,30,15,muted,false,1);
            y+=99;
            double x=std::floor((w-rowWidth)*.5);
            if(!drives.empty())x=driveRow(x,y,x+rowRoom,true,true)+10;
            button(pickLabel,x,y,pickWidth,{Pick},true);
            if(auto hint=tabHint();!hint.empty())text(hint,16,y+34,w-32,20,12,muted,false,1);
            y+=32;
#ifndef _WIN32
            // The choice of what a scan may read.
            double part=buttonWidth(T.available_folders,150),all=buttonWidth(T.full_scan,130),access=buttonWidth(T.set_up_access,156);
            double left=std::floor((w-part-all-access-22)*.5);
            y+=23;
            button(T.available_folders,left,y,part,{LimitedMode},false,limitedMode);
            button(T.full_scan,left+part+2,y,all,{FullMode},false,!limitedMode);
            button(T.set_up_access,left+part+all+22,y,access,{Privacy});
            text(limitedMode?T.available_folders_hint:T.full_scan_hint,
                 6,y+34,w-12,26,13,muted,false,1);
            y+=62;
#endif
            if(noted&&plain){
                y+=26;
                text(head,10,y,w-20,24,checking?14:13,checking?ink:muted,checking,1);
                if(!place.empty())text(place,10,y+24,w-20,22,13,muted,false,1);
            }else if(noted){
                // The sign stands at the left of the words, and the two are centred together.
                y+=26;
                double x0=std::floor((w-56-words)*.5),tx=x0+56,ty=y+std::max(0.,(40-lines)*.5);
                if(failed){
                    round(x0,y,40,40,blush,9);
                    box(x0+18.5,y+10,3,13,red);box(x0+18.5,y+26.5,3,3.5,red);
                }else sign(true,x0+2,y+7,2.4,ink);
                text(head,tx,ty,words+4,24,16,failed?red:ink,true);
                if(!place.empty())text(place,tx,ty+24,words+4,22,13,muted);
                if(!advice.empty())text(advice,tx,ty+lines-22,words+4,22,13,ink);
                if(act.cmd)button(actLabel,tx,ty+lines+12,actWidth,act);
            }
            return;
        }
        if constexpr(fullSurface<Surface>){
        // Three bars frame the map: navigation with the path, the disks, and the status at the bottom.
        box(0,0,w,52,pane);box(0,52,w,1,rule);
        bool refine=ready&&!operation&&!waiting&&info.state==1&&info.watch<3&&
            ((title.kind==11&&!title.extra)||(title.kind==8&&!title.extra)
#ifdef _WIN32
            ||title.kind==1
#endif
            );
        const string refineLabel=compactAction?T.refine:T.refine_size;
        double actionSize=buttonWidth(refineLabel,compactAction?88:142);
        bool browsing=info.root!=0||trail.size()>1;
        icon("←",12,{Back},leads(Back));
        icon("→",47,{Forward},leads(Forward));
        icon("↑",82,{Up},browsing);
        box(122,16,1,21,rule);
        settingsButton();
        // Disks, then the choice of a folder at the right edge.
        {
            bool closable=info.state&&!operation;
            double pickX=w-13-(closable?37:0)-pickWidth;
            driveRow(13,59,pickX-10,false,true);
            button(pickLabel,pickX,59,pickWidth,{Pick});
            if(closable)button("×",w-44,59,31,{Close});
        }
        box(0,top-1,w,1,rule);
        bool listSwitch=ready&&title.kind==1;
        if(listSwitch){
            // A window with a side pane. The pane is filled while the list is shown.
            double x=w-81;
            int col=icon("",x,{Details},true);
            box(x+8,19,17,2,col);box(x+8,31,17,2,col);box(x+8,19,2,14,col);box(x+23,19,2,14,col);
            box(x+18,19,side||compactList?7:2,14,col);
        }
        double tx=132;
        bool tooltip=hinted();
        string heading=ready?(!tooltip&&!detail.empty()?detail:title.label):T.reading_folder;
        bool volume=ready&&!info.root&&(info.occupied||info.available);
        bool ofDisk=diskShares();
        B whole=shareBase();
        bool capacityHeader=volume&&(tooltip||detail.empty());
        bool balance=ready&&title.kind==12&&!scope&&info.state==1&&(info.occupied||info.available);
        if(balance)heading=T.disk_balance;
        B value=volume?info.occupied:info.size;
        B hoveredBytes=0;
        U branch=hover.id;
        if(hover.cmd==Open||hover.cmd==Small){
            for(auto& e:arcs)if(aim(e)==hover){
                hoveredBytes=e.size;branch=e.branch?e.branch:e.id;break;
            }
            for(auto& e:list)if(Hit{Open,e.id}==hover)hoveredBytes=e.size;
            if(!tooltip)value=hoveredBytes;
        }
        // The size stands at the right of the path. Its place does not move with the number.
        string sizeText;int sizeFont=14;double sizeWidth=0;
        double rightEdge=w-(listSwitch?91:55);
        if(capacityHeader){
            sizeText=dot(string(T.used)+" "+bytes(info.occupied),string(T.free)+" "+bytes(info.available));sizeFont=13;
            sizeWidth=std::ceil(measure(sizeText,13)*1.08)+12;
            if(rightEdge-tx-sizeWidth<170){sizeText=bytes(info.occupied);sizeFont=14;sizeWidth=100;}
        }else if(ready&&!isReport()&&!(title.kind==8&&title.extra)&&!(title.kind==11&&title.extra)){sizeText=bytes(value);sizeWidth=100;}
        if(!sizeText.empty())text(sizeText,rightEdge-sizeWidth,10,sizeWidth-2,32,sizeFont,blue,true,2);
        double room=rightEdge-tx-sizeWidth-8;
        if(!ready||(!detail.empty()&&!tooltip)||trail.empty())text(shorten(heading,int(room/8.4)),tx+5,10,room-6,32,14,ink,true);
        else{
            size_t end=trail.size()-std::min(trailSkip,trail.size()-1);
            std::vector<double> widths(end);
            auto width=[&](size_t i){
                auto& ww=widths[i];
                // The measure is of bold text. Only the last name is bold, so the others need less room.
                if(!ww)ww=std::min(measure(trail[i].label,14)+(i+1==trail.size()?13:10),room*(trail.size()>1?.55:1.));
                return ww;
            };
            firstVisible=end-1;double used=width(firstVisible);
            while(firstVisible&&used+9+width(firstVisible-1)+(firstVisible>1?46:0)+(trailSkip?38:0)<room){
                used+=9+width(--firstVisible);
            }
            double x=tx;
            if(firstVisible){button("…",x,10,32,{Earlier,0});x+=38;}
            for(size_t i=firstVisible;i<end;++i){
                if(i!=firstVisible){text("›",x,10,9,32,13,muted,false,1);x+=9;}
                bool active=i+1<trail.size();double ww=width(i);
                Hit link{Crumb,U(i)};
                if(active){
                    if(hover==link)round(x,10,ww,32,selected);
                    zones.push_back({{x,10,ww,32},link});
                }
                auto label=trail[i].label;
                if(measure(label,14)>ww-9)label=shorten(label,int(ww/8.4));
                text(label,x+5,10,ww-6,32,14,ink,!active);
                x+=ww;
            }
            if(trailSkip)button("×",x+4,10,32,{Earlier,1});
        }
        bool map=title.kind==1&&(side||!compactList);
        if(!ready){
            text(!waitingShown?T.reading_folder:T.waiting_disk,0,cy-23,w,46,18,muted,true,1);
        }else if(map){
            for(auto& a:arcs){
                if(a.level>levels)continue;
                double ri=ringFrom(a.level),ro=ringTo(a.level)-1,thick=ro-ri+1;
                double gap=std::min(.55/(turn*ri),(a.b-a.a)*.18);
                int n=std::clamp(int(std::ceil((a.b-a.a)*240)),2,242);
                std::array<demo::Point,490> pts;int count=0;
                auto push=[&](double t,double rr){pts[count++]={cx+rr*std::sin(turn*t),cy-rr*std::cos(turn*t)};};
                for(int i=0;i<=n;++i)push(a.a+gap+(a.b-a.a-2*gap)*i/n,ro);
                for(int i=n;i>=0;--i)push(a.a+gap+(a.b-a.a-2*gap)*i/n,ri);
                bool unseen=a.kind==unread;
                int base=unseen?int(blank):a.kind==9?violet.day:a.kind==10?int(crumbs):tone(double(a.size)/whole);
                bool flat=unseen||a.kind==10;
                s.polygon(pts.data(),count,flat?base:blend(paper,base,ringShade(a.level,a.id,false)),aim(a)==hover);
                if(unseen){
                    // Thin slanted stripes mark the space that is not on the map. A stripe is laid out
                    // by radius and angle, cut at the ends of the sector, and only then drawn.
                    double low=ri+1.5,high=ro-1.5,mid=(ri+ro)*.5;
                    double from=(a.a+gap)*turn+1.5/mid,to=(a.b-gap)*turn-1.5/mid;
                    double lean=(high-low)*.67/mid,wide=2/mid,pitch=7/mid;
                    struct Corner{double r,t;};
                    for(double t=from-lean;high>low&&t<to;t+=pitch){
                        std::array<Corner,8> shape{{{low,t},{high,t+lean},{high,t+lean+wide},{low,t+wide}}};
                        int corners=4;
                        for(bool upper:{false,true}){
                            double bound=upper?to:from;
                            std::array<Corner,8> kept{};int m=0;
                            for(int i=0;i<corners;++i){
                                auto& p=shape[i];auto& q=shape[(i+1)%corners];
                                bool in=upper?p.t<=bound:p.t>=bound,next=upper?q.t<=bound:q.t>=bound;
                                if(in)kept[m++]=p;
                                if(in!=next)kept[m++]={p.r+(q.r-p.r)*(bound-p.t)/(q.t-p.t),bound};
                            }
                            shape=kept;corners=m;
                        }
                        if(corners<3)continue;
                        demo::Point stripe[8];
                        for(int i=0;i<corners;++i)stripe[i]={cx+shape[i].r*std::sin(shape[i].t),cy-shape[i].r*std::cos(shape[i].t)};
                        s.polygon(stripe,corners,stripes,false);
                    }
                }
                // A sector of the first ring may carry a lock. The name comes first: the lock takes a place clear of it,
                // and gives way where there is none.
                double mid=(ri+ro)*.5;
                bool locked=a.level==1&&a.kind==1&&(a.extra&4)&&thick>=22&&(a.b-a.a)*turn*mid>=60,named=false;
                LabelArea area{ri,ro,(a.a+gap)*turn,(a.b-gap)*turn};
                auto lockBeside=[&](const LabelBox* name){
                    auto spot=area.mark(9.5,name);
                    if(spot)padlock(s,cx+spot->x,cy+spot->y,true);
                    return bool(spot);
                };
                if constexpr(requires{ s.folderLabel(a.label,LabelArea{},cx,cy,13,false,ink); }){
                    if((a.kind==1||a.kind==0||a.kind==9||unseen)&&thick>=22&&(a.b-a.a)*turn*ro>=24){
                        auto at=a.label.rfind(char(reader::sep));
                        auto name=unseen?a.label:a.kind==9?string(T.shared_files):a.label.substr(at==string::npos?0:at+1);
                        if(name.empty()||name.find_first_of("\r\n\t")!=string::npos){if(locked)lockBeside(nullptr);continue;}
                        if(unseen){s.folderLabel(name,area,cx,cy,12,false,blankName);continue;}
                        int size=thick>=36?14:thick>=29?13:12;
                        // Letters are white on a dark sector and dark on a light one, the same for the whole ring.
                        int letters=luminance(blend(paper,base,ringShade(a.level,a.id,true)))<.205?white:0x101d30;
                        // The whole name, then the whole name in small letters, the same along the radius,
                        // then as much of it as fits.
                        struct Way{int size;bool trim,radial;};
                        const Way ways[]={{size,false,false},{12,false,false},{size,false,true},{12,false,true},{12,true,true}};
                        // With a lock the name stands as usual if the lock finds a place beside it, or moves away from the start.
                        LabelArea after=area;after.begin+=27/mid;
                        if(locked)for(auto& way:ways)for(auto* in:{&area,&after}){
                            if(named)break;
                            in->radial=way.radial;
                            auto placed=s.folderLabel(name,*in,cx,cy,way.size,way.trim,letters,false);
                            if(placed&&lockBeside(&*placed)){s.folderLabel(name,*in,cx,cy,way.size,way.trim,letters);named=true;}
                        }
                        for(auto& way:ways){
                            if(named)break;
                            area.radial=way.radial;
                            named=bool(s.folderLabel(name,area,cx,cy,way.size,way.trim,letters));
                        }
                    }
                }
                if(locked&&!named)lockBeside(nullptr);
            }
            if(auto centre=middle();centre.cmd&&hover==centre){
                std::array<demo::Point,48> disc;
                for(int i=0;i<48;++i)disc[i]={cx+(inner-4)*std::sin(turn*i/48),cy-(inner-4)*std::cos(turn*i/48)};
                s.polygon(disc.data(),48,selected,false);
            }
            if(volume){
                int sz=inner<68?15:18;
                text(T.used,cx-inner,cy-45,inner*2,17,12,muted,true,1);
                text(bytes(info.occupied),cx-inner,cy-29,inner*2,25,sz,ink,true,1);
                box(cx-inner*.52,cy,inner*1.04,1,rule);
                text(T.free,cx-inner,cy+4,inner*2,17,12,muted,true,1);
                text(bytes(info.available),cx-inner,cy+20,inner*2,25,sz,ink,true,1);
            }else{
                // The name of the open folder over its size, as wide as the circle is there.
                double chord=2*std::sqrt(inner*inner-28*28)-10;
                if(!trail.empty())text(squeezed(trail.back().label,13,chord),cx-chord*.5,cy-28,chord,20,13,muted,true,1);
                text(bytes(info.size),cx-inner,cy-9,inner*2,32,inner<64?16:20,ink,true,1);
            }
            if(arcs.empty()&&!volume)text(info.state?T.no_sizes:T.counting,0,cy+55,split,34,14,muted,false,1);
            // The key to the colours stands in the corner under the map, as far as the circle leaves it room:
            // first without its caption, then not at all.
            if(!arcs.empty()){
                string caption=ofDisk?T.share_of_used:T.share_of_folder,least=say(T.percent,{{"n","0"}}),most=say(T.percent,{{"n","100"}});
                double low=std::ceil(measure(least,12)*.97)+7,high=std::ceil(measure(most,12)*.97),bar=64;
                double scale=low+bar+7+high,x=16,y=h-foot-27;
                auto fits=[&](double width,double upper){return std::hypot(std::max(0.,cx-x-width),upper-cy)>=r+8;};
                bool titled=fits(std::max(scale,std::ceil(measure(caption,12)*.97)),y-17);
                if(titled||fits(scale,y)){
                    if(titled)text(caption,x,y-17,split-x-8,17,12,muted);
                    text(least,x,y,low,17,12,muted);
                    // The steps of the scale stand evenly along the bar.
                    for(int i=0;i<32;++i){
                        double at=i/31.*5;int k=std::min(4,int(at));
                        box(x+low+i*2,y+5,2,7,blend(shareTones[k],shareTones[k+1],at-k));
                    }
                    text(most,x+low+bar+7,y,high+4,17,12,muted);
                }
            }
        }
        if(ready&&title.kind==1&&(side||!map||arcs.empty())){
            double l=map&&side?split:0,span=w-l;
            box(l,top,span,h-top-foot,pane);
            bool bar=maxScroll()>0;
            double gutter=bar?12:0;
            double shift=std::clamp(scrollY,page*39.,std::max(page*39.,(page+list.size())*39.-viewport()))-page*39.;
            int first=std::min(int(shift/39),int(list.size()));
            int end=std::min(int(std::ceil((shift+viewport())/39)),int(list.size()));
            const Item* outside=nullptr;
            if(tooltip&&map&&side&&pointerX<split&&branch!=none&&
               std::none_of(list.begin()+first,list.begin()+end,[&](auto& e){return e.id==branch;})){
                for(auto& e:arcs)if(e.id==branch&&e.level==1){outside=&e;break;}
            }
            if(outside){
                box(l,top,span,41,lit);box(l,top,4,41,blue);
                auto name=outside->label.substr(outside->label.rfind(char(reader::sep))+1);
                text(shorten(name,int((span-124)/7.3)),l+16,top,span-118,41,14,ink,true);
                text(bytes(outside->size),w-105,top,88,41,13,ink,true,2);
            }else{
                text(T.in_this_folder,l+16,top,span-118,41,14,ink,true);
                text(num(info.count),w-105,top,88,41,13,muted,false,2);
            }
            span-=gutter;
            if constexpr(requires{s.clip(l,top+41,span,viewport());})s.clip(l,top+41,span,viewport());
            for(int i=first;i<end;++i){
                auto& e=list[i];double y=top+41+i*39-std::round(shift);
                // The row of the pointed sector, or the rows of the small entries of this folder.
                bool hot=hover==Hit{Small,info.root}?page+i>=sectors():(hover.cmd==Open||hover.cmd==Small)&&e.id==branch;
                if(hot){box(l,y,span,39,lit);box(l,y,4,39,blue);}
                auto kind=e.kind;
                int col=kind==9||kind==8||kind==2?violet:kind>=3?amber:ink;
                string tag=kind==1?"›  ":kind==8?"↗  ":kind==2?"↪  ":kind>=3&&kind<=7?"!  ":"";
                string label=e.label.empty()?desc[i].label:e.label;
                // A folder with something unread inside carries the same lock as its sector, right after the name.
                bool locked=kind==1&&(e.extra&4);
                string shown=shorten(tag+label,int((span-(locked?148:124))/7.3));
                text(shown,l+15,y,span-(locked?149:125),32,13,col,kind==1||hot);
                if(locked)padlock(s,std::min(l+15+measure(shown,13),l+span-134)+14,y+16,false);
                auto word=insteadOfSize(kind);
                string amount=word?word:kind==0&&e.extra&&!e.size?T.apfs_clone:bytes(e.size);
                text(amount,w-112-gutter,y,96,32,13,kind>1?col:ink,true,2);
                if(info.size&&e.size&&map&&kind!=8){
                    double part=std::min(1.,double(e.size)/whole);
                    box(l+16,y+32,span-32,3,rule);box(l+16,y+32,(span-32)*part,3,kind==9?col:tone(part));
                }
                double start=std::max(top+41,y),bottom=std::min(top+41+viewport(),y+39);
                if(bottom>start)zones.push_back({{l,start,span,bottom-start},{Open,e.id}});
            }
            if constexpr(requires{s.unclip();})s.unclip();
            if(bar){
                bool active=dragging||hover.cmd==ScrollBar;
                box(w-12,top+41,12,viewport(),groove);
                box(w-(active?11:9),thumbY(),active?10:6,thumbHeight(),active?deepThumb:thumb);
                zones.push_back({{w-15,top+41,15,viewport()},{ScrollBar}});
            }
        }

        if(ready&&title.kind!=1){
            const char* why[]={"","",T.why_links,T.why_no_access,T.why_cloud,T.why_volumes,T.why_errors,
#ifndef _WIN32
                T.why_special_mac,
#else
                T.why_special,
#endif
                T.why_unsure};
            const double copyWidth=buttonWidth(T.copy,100),showWidth=buttonWidth(T.show,88);
            auto paging=[&]{
                if(page||info.count>U(rows)){
                    text(say(T.page,{{"from",num(page+1)},{"to",num(std::min(info.count,page+rows))},{"all",num(info.count)}}),20,h-foot-38,w-142,32,13,muted);
                    if(page)button("↑",w-101,h-foot-37,39,{Prev});
                    if(page+rows<info.count)button("↓",w-55,h-foot-37,39,{Next});
                }
            };
            auto actions=[&](int i,double y,bool allow){
                if(desc[i].label.find("\xef\xbf\xbd")!=string::npos)return;
                button(T.copy,w-20-copyWidth,y+3,copyWidth,{CopyPath,U(i)});
                if(allow&&info.state!=4&&info.state!=5)button(T.show,w-28-copyWidth-showWidth,y+3,showWidth,{Reveal,U(i)});
            };
            if(title.kind==12){
                int start=int(top)+42;
                if(balance){
                    const bool over=info.total>info.occupied;
                    B delta=over?info.total-info.occupied:info.occupied-info.total;
                    double col=(w-44)/3.;
                    string exact;
                    auto metric=[&](int i,const string& key,B val,int color){
                        double x=16+i*(col+6);
                        Hit area{Nothing,U(i)};
                        zones.push_back({{x,top+9,col,62},area});
                        if(hover==area)exact=key+" — "+num(val)+" "+digits.units[0];
                        box(x,top+9,col,62,hover==area?selected:pane);
                        text(key,x+12,top+13,col-20,22,13,muted);
                        text(balanceBytes(val),x+12,top+34,col-20,29,w<630?16:19,color,true);
                    };
                    metric(0,T.used,info.occupied,ink);
                    metric(1,T.on_map,info.total,blue);
                    metric(2,over?T.over_system:T.not_on_map,delta,delta?amber:ink);
                    string note;
                    if(over)note=T.balance_over;
                    else if(!delta)note=T.balance_equal;
                    else note=info.errors?T.balance_short_errors:T.balance_short;
                    if(!exact.empty())note=exact;
                    // A long text of another language takes a smaller size before it is cut.
                    const int noteSize=measure(note,14)>w-40?13:14;
                    text(fitted(note,noteSize,w-40),20,top+74,w-40,24,noteSize,ink);
                    string facts;
                    auto addFact=[&](const string& value){
                        auto next=facts.empty()?value:dot(facts,value);
                        if(measure(next,13)<w-40)facts=next;
                    };
                    if(info.reserve)addFact(say(T.reserve,{{"size",bytes(info.reserve)}}));
                    if(info.snapshots==1)addFact(T.snapshots_none);
                    if(info.snapshots==2)addFact(T.snapshots_some);
                    if(info.snapshots==3)addFact(T.snapshots_unsure);
                    if(info.cloneBytes)addFact(say(T.clones_excluded,{{"size",bytes(info.cloneBytes)}}));
                    if(info.denied)addFact(T.denied_unknown);
                    if(!facts.empty())text(facts,20,top+98,w-40,23,13,muted);
                    start=int(top)+(facts.empty()?105:129);
#ifdef _WIN32
                    if(info.systemFlags){
                        const string absent=string("— ")+T.no_data;
                        string mft=tag(T.ntfs_table,(info.systemFlags&2)?balanceBytes(info.mftAllocated):absent);
                        string vss=tag(T.shadow_copies,(info.systemFlags&4)?
                            say(T.of,{{"part",balanceBytes(info.shadowUsed)},{"all",balanceBytes(info.shadowAllocated)}}):absent);
                        string details=dot(mft,vss);
                        if(measure(details,13)+40<=w){
                            text(details,20,start,w-40,21,13,ink,true);start+=22;
                        }else{
                            text(mft,20,start,w-40,20,13,ink,true);
                            text(vss,20,start+20,w-40,20,13,ink,true);start+=41;
                        }
                        text(T.at_access_check,20,start,w-40,21,13,muted);
                        start+=27;
                    }
#endif
                }else text(T.choose_reason,20,top+1,w-40,40,14,muted);
                int line=std::min(62,int((h-start-foot-(info.checked?41:5))/std::max<U>(1,info.count)));
                for(int i=0;i<int(list.size());++i){
                    auto& e=list[i];double y=start+i*line;
                    bool hot=hover==Hit{Open,e.id};auto k=e.id-filter;
                    int col=k==2?violet:k==4||k==5?blue:amber;
                    box(16,y,w-32,line-3,hot?selected:pane);
                    box(16,y,4,line-3,col);
                    text(e.label,32,y+1,w-168,line>=50?26:line-4,15,ink,true);
                    // The note runs up to the number of paths at the right edge.
                    string count=num(e.extra)+"   ›";
                    double span=w-82-measure(count,15);
                    if(line>=50)text(fitted(why[k],13,span),32,y+24,span+2,line-28,13,muted);
                    text(count,w-156,y,120,line-4,15,col,true,2);
                    zones.push_back({{16,y,w-32,double(line-3)},{Open,e.id}});
                }
                if(info.checked)text(say(T.shared_refined,{{"n",num(info.checked)}}),20,h-foot-45,w-40,37,13,muted);
                if(list.empty())text(T.nothing_skipped,18,start+6,w-36,42,16,ink,true);
            }else{
                bool member=title.kind==8,groups=title.kind==13,filtered=title.kind==14;
                bool denied=filtered&&info.root==filter+3;
                bool single=title.kind==11&&title.extra==3;
                bool access=(denied||single)&&info.state==1&&info.denied;
                auto whyDenied=[](U code)->string{
                    if(!code)return T.denied_refresh;
                    if(code==0xffff0001)return T.denied_changed;
                    if(code==0xffff0002)return T.denied_partly;
                    if(code==0xffff0003)return T.denied_link;
#ifdef _WIN32
                    if(code==5)return T.denied_windows;
                    if(code==2||code==3)return T.denied_gone;
                    if(code==32)return T.denied_busy;
#else
                    if(code==EPERM)return T.denied_macos;
                    if(code==EACCES)return T.denied_rights;
                    if(code==ENOENT)return T.denied_gone;
#endif
                    return say(T.denied_code,{{"n",num(code)}});
                };
                string explanation; // Clone groups have independent file identities.
                if(title.kind==15)explanation=T.clones_meaning;
                else if(groups)explanation=T.choose_entry;
                else if(member){
                    if(title.extra){
                        const char* notes[]={"",T.size_not_counted,T.size_failed,T.access_failed,T.file_changed,T.path_unavailable};
                        explanation=info.state?notes[std::min(5u,title.extra)]:T.size_refining;
                    }else explanation=say(T.one_file_paths,{{"n",num(info.count)},{"folder",ownerName}});
                }else if(denied)explanation=info.count?T.choose_or_check:T.all_available;
                else if(single&&!list.empty())explanation=whyDenied(list.front().extra);
                else if(title.kind==11&&title.extra==15)explanation=T.folder_added;
#ifndef _WIN32
                else if(title.extra==7&&!list.empty()&&list.front().extra==reader::skippedPrivate)
                    explanation=T.skipped_by_mode;
#endif
                else if(filtered)explanation=why[info.root-filter];
                else if(title.extra)explanation=why[std::min(title.extra,8u)];
                else{
                    explanation=dot(say(T.file_size,{{"size",bytes(info.fileLength)}}),say(T.on_disk,{{"size",bytes(info.size)}}));
                    if(info.cloneDetail)explanation=dot(explanation,say(T.shared_data,{{"size",bytes(info.cloneDetail)}}));
                }
                // In a narrow window the commands of access stand under the note.
                bool tall=access&&tallHead();
                double head=tall?76:40,commands=tall?top+40:top+4;
                box(0,top,w,head,pane);
                const string again=denied?T.retry_all:T.retry;
#ifdef _WIN32
                const string allow=denied?T.all_as_admin:T.as_admin;
#else
                const string allow=T.access_settings;
#endif
                double againWidth=buttonWidth(again,134),allowWidth=buttonWidth(allow,184),ownerWidth=buttonWidth(T.to_folder,102);
                double margin=member?ownerWidth+62:access&&!tall?againWidth+allowWidth+62:42;
                text(fitted(explanation,14,w-margin),18,top+1,w-margin,38,14,ink,true);
                if(access){
                    U id=denied?none:info.root;
                    button(again,w-26-allowWidth-againWidth,commands,againWidth,{Retry,id});
                    button(allow,w-18-allowWidth,commands,allowWidth,{Grant,id},true);
                }
                if(member)button(T.to_folder,w-20-ownerWidth,top+4,ownerWidth,{OnMap},false,true);
                const double moreWidth=buttonWidth(T.details,102);
                for(int i=0;i<rows&&i<int(list.size());++i){
                    auto& e=list[i];double y=top+head+1+i*39;
                    auto open=Hit{Open,e.id};bool hot=hover==open;
                    box(16,y,w-32,38,hot?selected:paper);box(16,y+38,w-32,1,rule);
                    bool offered=member||title.kind==15||(!filtered&&!groups&&e.kind==0);
                    double space=groups?w-268:w-65-copyWidth-(offered?showWidth-1:denied?moreWidth+12:0);
                    string label=e.label;
#ifndef _WIN32
                    if(filtered&&e.kind==7&&e.extra==reader::skippedPrivate)label=string(T.access_mode)+" · "+label;
#endif
                    if(groups){
                        label=desc[i].label;
                        auto cut=title.label.rfind(string(" · ")+T.shared_files);
                        if(cut!=string::npos&&label.compare(0,cut,title.label,0,cut)==0){
                            if(cut<label.size()&&(label[cut]=='/'||label[cut]=='\\'))++cut;
                            label.erase(0,cut);
                        }
                    }
                    text(shorten(label,int(space/7.6)),23,y,space,38,13,ink,hot||groups);
                    zones.push_back({{16,y,w-32,38},open});
                    if(groups){
                        text(e.kind==15?T.apfs_clones:tag(T.paths,num(e.extra)),w-223,y,90,38,13,muted);
                        text(bytes(e.size)+"   ›",w-140,y,112,38,14,violet,true,2);
                    }else{
                        if(denied)button(T.details,w-28-copyWidth-moreWidth,y+3,moreWidth,{Open,e.id},false,true);
                        actions(i,y,offered);
                    }
                }
                if(!info.count)text(T.nothing_here,18,top+head+19,w-36,30,15,muted);
                paging();
            }
        }
        box(0,h-foot,w,foot,pane);box(0,h-foot,w,1,rule);
        // The first line of the status bar names the state, the second one gives the numbers and details.
        double found=progress();
        string phrase=!ready||!info.state?(stopping?T.stopping:found<0?T.scanning:dot(T.scanning,say(T.percent,{{"n",num(B(found*100))}}))):
            info.state==1?(took>=500?say(T.done_in,{{"time",lasting(took)}}):T.done):
            info.state==2?T.stopped:info.state==3?T.interrupted:info.state==4?T.source_lost:T.source_failed;
        string status=info.state==4?T.part_shown:info.state||stopping?"":
            info.checking?T.refining_sizes:waitingShown?T.waiting_disk:"";
        if(info.retry&&info.state<=1&&!(stopping&&info.state==0)){
            switch(info.retry){
            case 1:status=waitingShown?T.waiting_access:T.checking_access;break;
            case 2:{
                const string change=info.retryAfter<info.retryBefore?"−"+bytes(info.retryBefore-info.retryAfter):"+"+bytes(info.retryAfter-info.retryBefore);
                const string refused=say(T.new_refusals,{{"n",num(info.newDenied)}});
                const std::initializer_list<std::pair<const char*,string>> done{{"n",num(info.recovered)},{"all",num(info.retryCount)}};
                status=say(T.opened_of,done);
                if(info.newDenied)status=dot(status,refused);
                if(info.recovered)status=dot(status,string(T.on_map)+" "+change);
                if(info.newDenied&&measure(status,13)>w-200)status=say(T.opened_short,done)+"  ·  "+refused+"  ·  "+change;
                break;
            }
            case 3:status=T.request_cancelled;break;
            case 4:status=T.check_interrupted_refresh;break;
            case 5:status=T.check_stopped;break;
            case 6:status=T.needs_refresh;break;
            case 7:status=T.source_changed;break;
            case 8:status=T.check_local;break;
            }
        }
        const auto& d=info.detail;
        if(d.state==1&&!stopping)status=tag(T.checking_files,num(d.checked+d.failed));
        else if(d.scope==info.root&&info.state==1&&d.state){
            if(d.state==5)status=T.data_changed;
            else if(d.state==3)status=say(T.stopped_checked,{{"n",num(d.checked)}});
            else if(d.state==4)status=T.check_interrupted;
            else if(!d.checked&&d.failed)status=T.refine_failed;
#ifdef _WIN32
            else status=dot(say(T.checked,{{"n",num(d.checked)}}),say(T.extra_data,{{"size",bytes(d.extra)}}));
#else
            else status=dot(say(T.without_shared,{{"size",bytes(d.extra)}}),T.may_free_less);
#endif
            if(d.state==2&&d.checked&&d.failed)status=dot(status,string(T.errors)+" "+num(d.failed));
            if(d.state==2&&d.skipped)status=dot(status,tag(T.skipped,num(d.skipped)));
        }
        if(status.empty()&&info.state==1&&info.watch==1&&info.behind)status=T.updating_map;
        if(status.empty()&&info.state==1&&title.kind==1){
#ifdef _WIN32
            if(hover.cmd==Refine)status=T.check_extra;
#else
            if(info.partial)status=T.may_be_shared;
#endif
        }
        if(!notice.empty())status=notice;
        if(info.state==1&&!operation&&notice.empty()){
            if(info.watch==2&&status.empty())status=T.manual_updates;
            if(info.watch>=3)status=info.watch==3?T.changes_missed:T.no_answer;
        }
        const bool showIssues=info.errors||info.root==issues||hasBalance();
        string details=info.root==issues?T.back:(!info.errors?string(T.disk_balance):tag(T.skipped,num(info.errors)))+"   ›";
        double actionWidth=showIssues?measure(details,13)+28:0;
        // Actions stand at the right edge, the main one last.
        double actionY=h-foot+15,limit=w-14;
        auto take=[&](double width){limit-=width;double x=limit;limit-=8;return x;};
        auto put=[&](const string& label,double usual,Hit action){double width=buttonWidth(label,usual);button(label,take(width),actionY,width,action);};
        if(operation){
            if(!applying&&operation->state!=Working)put(T.cancel,120,{CancelCheck});
        }else if(!info.state)put(stopping?T.stopping:T.stop,128,{Stop});
        else put(T.refresh,104,{Again});
        if(refine)put(refineLabel,actionSize,{Refine});
        if(showIssues){
            // Skipped entries stand out in a warm colour.
            double x=take(actionWidth);
            if(info.errors&&info.root!=issues){
                round(x,actionY,actionWidth,32,hover==Hit{Issues}?deepBlush:blush);
                text(details,x+3,actionY,actionWidth-6,32,13,red,true,1);
                zones.push_back({{x,actionY,actionWidth,32},{Issues}});
            }else button(details,x,actionY,actionWidth,{Issues},false,true);
        }
        double space=limit-16;
        // Counts are short, and in full under the pointer or when the settings say so.
        const Hit counts{Nothing,900};
        auto count=[&](B n){return prefs.exact||hover==counts?num(n):brief(n);};
        const string files=tag(T.files,count(info.files));
        string stats=ready?files:"";
        if(ready){
            auto folders=dot(stats,tag(T.folders,count(info.folders)));
            if(measure(folders,13)<=space)stats=folders;
            // How much of the disk is on the map.
            auto shown=dot(stats,tag(T.on_map,info.total<=info.occupied?
                say(T.of,{{"part",bytes(info.total)},{"all",bytes(info.occupied)}}):bytes(info.total)));
            if(info.occupied&&measure(shown,13)<=space)stats=shown;
        }
        if(!status.empty()&&info.state==1&&!operation){
            if(measure(stats+"   ·   "+status,13)>space&&measure(files+"   ·   "+status,13)<=space)stats=files;
        }
        if(!status.empty()){
            auto combined=stats.empty()?status:stats+"   ·   "+status;
            stats=measure(combined,13)<=space?combined:status;
        }
        // The rest about a shortened disk tab takes the place of the numbers.
        if(auto hint=tabHint();!hint.empty())stats=hint;
        double lead=0;
        if(ready&&info.state==1&&!operation){
            // A green mark tells a finished scan from a running one at a glance.
            std::array<demo::Point,24> disc;double mx=24,my=h-foot+20.5;
            for(int i=0;i<24;++i)disc[i]={mx+8*std::sin(turn*i/24),my-8*std::cos(turn*i/24)};
            s.polygon(disc.data(),24,green,false);
            demo::Point tick[]={{mx-4.4,my+.2},{mx-3.1,my-1.1},{mx-1.2,my+.9},{mx+3.2,my-3.5},{mx+4.5,my-2.2},{mx-1.2,my+3.5}};
            s.polygon(tick,6,white,false);
            lead=22;
        }
        text(phrase,16+lead,h-foot+10,space-lead,21,13,scanning()&&!stopping?blue:ink,true);
        if(!stats.empty())text(stats,16,h-foot+31,space,19,12,muted);
        if(ready&&!prefs.exact)zones.push_back({{16,h-foot+29,std::min(space,measure(stats,12)),23},counts});
        if(withTip){
            if(busy())paintStrip(s,stripPlace(),stamp());
            tell(s);if(tip.w)paintTip(s,tipPlace());
        }
        }
    }
};
}
