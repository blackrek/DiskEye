#import <AppKit/AppKit.h>
#include <mach/mach.h>
#include "../native/check.hpp"
#include "labels.hpp"
using namespace demo;

struct Canvas {
    CGContextRef ctx;
    void fill(int c){
        CGContextSetRGBFillColor(ctx,((c>>16)&255)/255.,((c>>8)&255)/255.,(c&255)/255.,1);
    }
    void box(demo::Rect r,int c) {
        fill(c);CGContextFillRect(ctx,CGRectMake(r.x,r.y,r.w,r.h));
    }
    void round(demo::Rect r,double radius,int c){
        fill(c);
        radius=std::min({radius,r.w*.5,r.h*.5});
        CGPathRef path=CGPathCreateWithRoundedRect(CGRectMake(r.x,r.y,r.w,r.h),radius,radius,nullptr);
        CGContextAddPath(ctx,path);CGContextFillPath(ctx);CGPathRelease(path);
    }
    void clip(double x,double y,double w,double h){
        CGContextSaveGState(ctx);CGContextClipToRect(ctx,CGRectMake(x,y,w,h));
    }
    void unclip(){CGContextRestoreGState(ctx);}
    double textWidth(const string& v,int size){
        NSString* str=[NSString stringWithUTF8String:v.c_str()];
        NSFont* font=[NSFont systemFontOfSize:size weight:NSFontWeightSemibold];
        return std::ceil([str sizeWithAttributes:@{NSFontAttributeName:font}].width);
    }
    void text(const string& v,demo::Rect r,int size,int c,bool bold,int align){
        NSString* str=[NSString stringWithUTF8String:v.c_str()];
        NSColor* color=[NSColor colorWithSRGBRed:((c>>16)&255)/255. green:((c>>8)&255)/255. blue:(c&255)/255. alpha:1];
        NSFont* font=[NSFont systemFontOfSize:size weight:bold?NSFontWeightSemibold:NSFontWeightRegular];
        NSMutableParagraphStyle* style=[NSMutableParagraphStyle new];
        style.alignment=align==0?NSTextAlignmentLeft:align==1?NSTextAlignmentCenter:NSTextAlignmentRight;
        style.lineBreakMode=NSLineBreakByTruncatingMiddle;
        NSDictionary* attrs=@{NSForegroundColorAttributeName:color,NSFontAttributeName:font,NSParagraphStyleAttributeName:style};
        double h=std::ceil([str sizeWithAttributes:attrs].height);
        [str drawInRect:NSMakeRect(r.x,r.y+std::floor((r.h-h)/2),r.w,h+1) withAttributes:attrs];
    }
    // The place of a name in a sector, or nothing where it does not fit. Without `draw` the place is only found.
    std::optional<live::LabelBox> folderLabel(const string& name,const live::LabelArea& area,double cx,double cy,int size,bool trim,int c,bool draw=true){
        NSString* str=[NSString stringWithUTF8String:name.c_str()];
        if(!str||[str rangeOfCharacterFromSet:NSCharacterSet.newlineCharacterSet].location!=NSNotFound)return {};
        NSFont* font=[NSFont systemFontOfSize:size weight:NSFontWeightSemibold];
        NSSize extent=[str sizeWithAttributes:@{NSFontAttributeName:font}];
        auto b=area.layout(extent.width,extent.height,trim);
        if(!b||!draw)return b;
        NSMutableParagraphStyle* style=[NSMutableParagraphStyle new];
        style.alignment=NSTextAlignmentCenter;style.lineBreakMode=NSLineBreakByTruncatingTail;
        NSColor* ink=[NSColor colorWithSRGBRed:((c>>16)&255)/255. green:((c>>8)&255)/255. blue:(c&255)/255. alpha:1];
        NSDictionary* attrs=@{NSFontAttributeName:font,NSForegroundColorAttributeName:ink,NSParagraphStyleAttributeName:style};
        CGContextSaveGState(ctx);
        CGContextTranslateCTM(ctx,cx+b->x,cy+b->y);
        CGContextRotateCTM(ctx,b->angle);
        [str drawInRect:NSMakeRect(-b->width*.5,-b->height*.5,b->width,b->height) withAttributes:attrs];
        CGContextRestoreGState(ctx);
        return b;
    }
    void polygon(demo::Point* pts,int count,int c,bool outline){
        CGContextBeginPath(ctx);
        CGContextMoveToPoint(ctx,pts[0].x,pts[0].y);
        for(int i=1;i<count;i++)CGContextAddLineToPoint(ctx,pts[i].x,pts[i].y);
        CGContextClosePath(ctx);
        fill(c);
        if(outline){
            const int c=ink;
            CGContextSetRGBStrokeColor(ctx,((c>>16)&255)/255.,((c>>8)&255)/255.,(c&255)/255.,1);
            CGContextSetLineWidth(ctx,2);
        }
        CGContextDrawPath(ctx,outline?kCGPathFillStroke:kCGPathFill);
    }
};


#include "access.hpp"
#include "watch.hpp"
#include "probe.hpp"
using namespace live;
static bool hiddenTest;
// Disks the Finder shows, under their names and with their free space, then the home folder.
// The startup disk is `/`: the system volume together with its data volume.
static std::vector<Drive> listedDisks(){
    std::vector<Drive> found;
    @autoreleasepool{
        for(NSURL* url in [NSFileManager.defaultManager mountedVolumeURLsIncludingResourceValuesForKeys:@[NSURLVolumeLocalizedNameKey,NSURLVolumeIsLocalKey]
                                                                                          options:NSVolumeEnumerationSkipHiddenVolumes]){
            NSString* name=nil;
            if(!url.fileSystemRepresentation||![url getResourceValue:&name forKey:NSURLVolumeLocalizedNameKey error:nil]||!name.length)continue;
            Drive d{url.fileSystemRepresentation,name.UTF8String};
            // Free space is asked only of local disks: a network one may answer slowly or not at all.
            NSNumber* local=nil;
            struct statfs fs{};
            if([url getResourceValue:&local forKey:NSURLVolumeIsLocalKey error:nil]&&local.boolValue&&!statfs(d.path.c_str(),&fs)){
                d.free=B(fs.f_bavail)*fs.f_bsize;d.sized=true;
                B stats[6]{};
                reader::space(d.path,stats);
                if(stats[2]){d.used=stats[2];d.free=stats[3];}
            }
            found.push_back(std::move(d));
        }
        // The home folder is named by the window, in its language.
        Drive home{NSHomeDirectory().fileSystemRepresentation,""};
        home.folder=true;
        found.push_back(std::move(home));
    }
    return found;
}
static NSString* words(const char* text){return [NSString stringWithUTF8String:text];}
static void programMenu();
static void privacySettings(){
    [NSWorkspace.sharedWorkspace openURL:[NSURL URLWithString:@"x-apple.systempreferences:com.apple.preference.security?Privacy_AllFiles"]];
}
static bool broadSource(Path path, const Path& home){
    while(path.size()>1&&path.back()=='/')path.pop_back();
    const Path data="/System/Volumes/Data";
    if(path.starts_with(data+"/"))path.erase(0,data.size());
    return path==data||path=="/"||path=="/Users"||path==home||path==home+"/Library"||
        path=="/Library"||(path.starts_with("/Users/")&&path.find('/',7)==Path::npos);
}
static Path initial,other;
static const NSSize mapSize=NSMakeSize(960,660);
static const NSSize mapMinimum=NSMakeSize(560,490);
// The hint beside the pointer. As a view of its own it moves without a new picture of the map.
@interface TipView:NSView {
@public
    UI* ui;
}
@end
@implementation TipView
-(BOOL)isFlipped{return YES;}
-(BOOL)isOpaque{return YES;}
-(NSView*)hitTest:(NSPoint)point{return nil;}
-(void)drawRect:(NSRect)r{
    Canvas s{NSGraphicsContext.currentContext.CGContext};
    ui->paintTip(s,{0,0,self.bounds.size.width,self.bounds.size.height});
}
@end
// The strip of a scan in progress. It moves between the pictures of the map.
@interface StripView:TipView
@end
@implementation StripView
-(void)drawRect:(NSRect)r{
    Canvas s{NSGraphicsContext.currentContext.CGContext};
    ui->paintStrip(s,{0,0,self.bounds.size.width,self.bounds.size.height},stamp());
}
@end
// The arrow that follows two fingers to the previous or the next view.
@interface ArrowView:TipView {
@public
    double way;
}
@end
@implementation ArrowView
-(BOOL)isOpaque{return NO;}
-(void)drawRect:(NSRect)r{
    Canvas s{NSGraphicsContext.currentContext.CGContext};
    double a=self.bounds.size.width;
    s.round({0,0,a,a},a*.5,solid);
    s.text(way>0?"←":"→",{0,0,a,a},20,white,true,1);
}
@end
@interface DiskView:NSView<NSWindowDelegate> {
    UI u;
    Stroke stroke;
    ArrowView* arrowView;
    TipView* tipView;
    StripView* stripView;
    int contextChoice,listChoice;
    Probe probe;
    NSTrackingArea* tracking;
    CGContextRef ctx;
    NSTimer* pulse;
}
-(void)start;
-(void)step:(NSTimer*)timer;
-(void)pick;
-(void)openSettings:(id)sender;
-(void)listDisks:(NSNotification*)note;
-(void)finish;
@end
@implementation DiskView
-(BOOL)windowShouldClose:(NSWindow*)window{return !u.operation||u.operation->state!=Working;}
-(BOOL)isFlipped{return YES;}
-(BOOL)isOpaque{return YES;}
-(BOOL)acceptsFirstResponder{return YES;}
// A change that leaves the window waiting for the core brings the next step closer.
-(void)setNeedsDisplay:(BOOL)flag{
    [super setNeedsDisplay:flag];
    if(flag&&pulse&&u.eager()&&pulse.fireDate.timeIntervalSinceNow>.016)pulse.fireDate=NSDate.date;
}
-(void)placeTip {
    auto at=u.tipPlace();
    [tipView setFrameOrigin:[self backingAlignedRect:NSMakeRect(at.x,at.y,at.w,at.h) options:NSAlignAllEdgesNearest].origin];
}
// The hint is written before the map is drawn: a view must not change its subviews while it draws.
-(void)viewWillDraw {
    auto sz=self.bounds.size;u.layout(sz.width,sz.height);
    Canvas s{nullptr};u.tell(s);
    tipView.hidden=!u.tip.w;
    if(u.tip.w){
        [tipView setFrameSize:NSMakeSize(std::ceil(u.tip.w),u.tip.h)];
        [self placeTip];tipView.needsDisplay=YES;
    }
    stripView.hidden=!u.busy();
    if(!stripView.hidden){
        auto at=u.stripPlace();
        stripView.frame=NSMakeRect(at.x,at.y,at.w,at.h);stripView.needsDisplay=YES;
    }
    [super viewWillDraw];
}
-(void)drawRect:(NSRect)r {
    Canvas s{NSGraphicsContext.currentContext.CGContext};u.paint(s,false);
}
// The system became dark or light, or the settings follow it again.
-(void)viewDidChangeEffectiveAppearance {
    [super viewDidChangeEffectiveAppearance];
    if(hiddenTest||u.prefs.theme!=SystemTheme)return;
    u.systemDark=[[NSApp.effectiveAppearance bestMatchFromAppearancesWithNames:@[NSAppearanceNameAqua,NSAppearanceNameDarkAqua]]
        isEqualToString:NSAppearanceNameDarkAqua];
    u.wear();self.needsDisplay=YES;
}
-(void)render {
    [NSGraphicsContext saveGraphicsState];
    NSGraphicsContext.currentContext=[NSGraphicsContext graphicsContextWithCGContext:ctx flipped:YES];
    Canvas s{ctx};u.layout(960,660);u.paint(s);CGContextFlush(ctx);
    [NSGraphicsContext restoreGraphicsState];
}
-(void)copy:(id)sender {
    if(!u.ready)return;
    u.copyPath(u.copyText());
}
-(void)pick {
    NSOpenPanel* p=NSOpenPanel.openPanel;
    p.canChooseFiles=NO;p.canChooseDirectories=YES;p.allowsMultipleSelection=NO;
    p.canCreateDirectories=NO;p.prompt=words(T.pick_button);
    [p beginSheetModalForWindow:self.window completionHandler:^(NSModalResponse result){
        if(result==NSModalResponseOK&&p.URL.fileSystemRepresentation){
            self->u.start(p.URL.fileSystemRepresentation,true);self.needsDisplay=YES;
        }
    }];
}
-(void)openSettings:(id)sender{
    if(!u.settingsOpen)u.activate({Settings});
    self.needsDisplay=YES;
}
-(void)chooseLine:(NSMenuItem*)sender{listChoice=int(sender.tag);}
// The last change of the settings reaches the disk before the application exits.
-(void)finish{if(u.store)u.store->flush(1000);}
// A disk that answers slowly must not hold the window, so the disks are read on another thread.
-(void)listDisks:(NSNotification*)note {
    dispatch_async(dispatch_get_global_queue(QOS_CLASS_USER_INITIATED,0),^{
        auto found=std::make_shared<std::vector<Drive>>(listedDisks());
        dispatch_async(dispatch_get_main_queue(),^{
            auto& known=self->u.drives;
            auto same=[](const Drive& a,const Drive& b){
                return a.path==b.path&&a.label==b.label&&a.free==b.free&&a.used==b.used&&a.sized==b.sized&&a.folder==b.folder;
            };
            bool changed=!std::equal(found->begin(),found->end(),known.begin(),known.end(),same);
            known=*found;self->u.measured();
            if(changed)self.needsDisplay=YES;
        });
    });
}
-(void)start {
    __weak DiskView* weak=self;
    stripView=[[StripView alloc] initWithFrame:NSZeroRect];
    stripView->ui=&u;stripView.hidden=YES;
    [self addSubview:stripView];
    tipView=[[TipView alloc] initWithFrame:NSZeroRect];
    tipView->ui=&u;tipView.hidden=YES;
    [self addSubview:tipView];
    arrowView=[[ArrowView alloc] initWithFrame:NSMakeRect(0,0,44,44)];
    arrowView->ui=&u;arrowView.hidden=YES;
    [self addSubview:arrowView];
    u.pick=[weak]{[weak pick];};
    if(!hiddenTest){
        u.broad=[](const Path& p){return broadSource(p,NSHomeDirectory().fileSystemRepresentation);};
        u.limitedMode=![NSUserDefaults.standardUserDefaults boolForKey:@"FullScan"];
        u.rememberMode=[](bool limited){
            [NSUserDefaults.standardUserDefaults setBool:!limited forKey:@"FullScan"];
        };
        u.settings=[] {privacySettings();};
        u.renamed=[]{programMenu();};
        // The title bar, the menus and the dialogs take the theme from the application.
        u.dressed=[weak]{
            DiskView* view=weak;if(!view)return;
            const U theme=view->u.prefs.theme;
            NSApp.appearance=theme==SystemTheme?nil:[NSAppearance appearanceNamed:theme==DarkTheme?NSAppearanceNameDarkAqua:NSAppearanceNameAqua];
            view.needsDisplay=YES;
        };
        [self viewDidChangeEffectiveAppearance];
        // The settings are read on their own thread and arrive with a timer step.
        u.store=std::make_unique<Store>(settingsFile());u.autostart=initial.empty();
    }
    u.choice=[weak](const std::vector<string>& items,int current,double x,double y){
        DiskView* view=weak;if(!view)return -1;
        NSMenu* menu=[NSMenu new];menu.autoenablesItems=NO;
        for(size_t i=0;i<items.size();++i){
            NSMenuItem* item=[menu addItemWithTitle:[NSString stringWithUTF8String:items[i].c_str()]
                action:@selector(chooseLine:) keyEquivalent:@""];
            item.target=view;item.tag=NSInteger(i);
            item.state=int(i)==current?NSControlStateValueOn:NSControlStateValueOff;
        }
        // The list runs its own event loop: timer steps wait for the answer.
        view->listChoice=-1;view->u.pressed=true;
        [menu popUpMenuPositioningItem:nil atLocation:NSMakePoint(x,y) inView:view];
        view->u.pressed=false;return view->listChoice;
    };
    u.pickSource=[](Path& out){
        NSOpenPanel* p=NSOpenPanel.openPanel;
        p.canChooseFiles=NO;p.canChooseDirectories=YES;p.allowsMultipleSelection=NO;
        p.canCreateDirectories=NO;p.prompt=words(T.pick_button);
        if([p runModal]!=NSModalResponseOK||!p.URL.fileSystemRepresentation)return false;
        out=p.URL.fileSystemRepresentation;return true;
    };
    u.confirm=[](const FileAction& job)->bool{
        NSAlert* alert=[NSAlert new];
        alert.alertStyle=NSAlertStyleWarning;
        alert.messageText=words(job.permanent?T.ask_erase:T.ask_trash);
        alert.informativeText=[NSString stringWithUTF8String:job.explanation().c_str()];
        [alert addButtonWithTitle:words(T.cancel)];
        [alert addButtonWithTitle:words(job.permanent?T.button_erase:T.button_trash)];
        return [alert runModal]==NSAlertSecondButtonReturn;
    };
    u.grant=[](const string&){
        NSAlert* alert=[NSAlert new];
        alert.messageText=words(T.ask_privacy);
        alert.informativeText=words(T.ask_privacy_text);
        [alert addButtonWithTitle:words(T.settings)];[alert addButtonWithTitle:words(T.cancel)];
        if([alert runModal]==NSAlertFirstButtonReturn)privacySettings();
        return false;
    };
    u.copyPath=[](const string& s){
        if(s.empty())return;
        auto pb=NSPasteboard.generalPasteboard;
        [pb clearContents];[pb setString:[NSString stringWithUTF8String:s.c_str()] forType:NSPasteboardTypeString];
    };
    u.reveal=[](const string& s){
        NSURL* url=[NSURL fileURLWithPath:[NSString stringWithUTF8String:s.c_str()] isDirectory:NO];
        [NSWorkspace.sharedWorkspace activateFileViewerSelectingURLs:@[url]];
    };
    // The startup disk and the home folder are known at once, the other disks follow.
    NSString* disk=nil;
    [[NSURL fileURLWithPath:@"/" isDirectory:YES] getResourceValue:&disk forKey:NSURLVolumeLocalizedNameKey error:nil];
    u.drives.push_back({"/",disk.length?disk.UTF8String:"/"});
    Drive home{NSHomeDirectory().fileSystemRepresentation,""};
    home.folder=true;
    u.drives.push_back(std::move(home));
    if(!hiddenTest){
        auto center=NSWorkspace.sharedWorkspace.notificationCenter;
        for(NSNotificationName name in @[NSWorkspaceDidMountNotification,NSWorkspaceDidUnmountNotification,NSWorkspaceDidRenameVolumeNotification])
            [center addObserver:self selector:@selector(listDisks:) name:name object:nil];
        // Free space is read again when the user comes back to the window and after the map changes.
        [NSNotificationCenter.defaultCenter addObserver:self selector:@selector(listDisks:) name:NSApplicationDidBecomeActiveNotification object:nil];
        u.sizeDisks=[weak]{[weak listDisks:nil];};
        [self listDisks:nil];
    }
    [self registerForDraggedTypes:@[NSPasteboardTypeFileURL]];
    if(hiddenTest){
        probe.enabled=true;if(other=="--cancel")probe.cancelTest=true;else probe.second=other;
        auto space=CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
        ctx=CGBitmapContextCreate(nullptr,960,660,8,3840,space,uint32_t(kCGImageAlphaNoneSkipFirst)|uint32_t(kCGBitmapByteOrder32Little));
        CGColorSpaceRelease(space);
        CGContextTranslateCTM(ctx,0,660);CGContextScaleCTM(ctx,1,-1);
        [self render];probe.init();
    }
    if(!initial.empty())u.start(initial);
    pulse=[NSTimer timerWithTimeInterval:.016 target:self selector:@selector(step:) userInfo:nil repeats:YES];
    [NSRunLoop.mainRunLoop addTimer:pulse forMode:NSRunLoopCommonModes];
}
// A folder dropped into the window is a choice of the user: the settings can open it at the next start.
// A folder from the menu of the Finder, or dropped on the icon of the program, is opened once.
-(void)open:(NSURL*)url chosen:(BOOL)chosen{
    if(!url.isFileURL||!url.fileSystemRepresentation)return;
    if(!pulse){initial=url.fileSystemRepresentation;return;}
    u.start(url.fileSystemRepresentation,chosen);self.needsDisplay=YES;
}
-(NSDragOperation)draggingEntered:(id<NSDraggingInfo>)sender{return NSDragOperationCopy;}
-(BOOL)performDragOperation:(id<NSDraggingInfo>)sender{
    NSURL* url=[sender.draggingPasteboard readObjectsForClasses:@[NSURL.class] options:@{NSPasteboardURLReadingFileURLsOnlyKey:@YES}].firstObject;
    [self open:url chosen:YES];return url!=nil;
}
-(void)step:(NSTimer*)timer {
    double woke=stamp();
    bool changed=u.tick();
    double ticked=stamp();
    if(!hiddenTest&&!u.eager()&&!u.busy()&&(!u.session||u.info.state))
        timer.fireDate=[NSDate dateWithTimeIntervalSinceNow:.18];
    if(hiddenTest){
        if(changed)[self render];
        probe.spent(woke,ticked,stamp());
        if(probe.step(u,[self]{[self render];},[self]{
            if(getenv("DISK_STUDY_FRAME")){
                auto f=fopen("frame.bgra","wb");
                if(f){fwrite(CGBitmapContextGetData(self->ctx),4,960*660,f);fclose(f);}
            }
        })){u.close();std::exit(0);}
    }else if(changed||(u.session&&!u.info.state&&stamp()-u.updated>1500&&stamp()-u.updated<1550))self.needsDisplay=YES;
    else if(u.busy())stripView.needsDisplay=YES;
}
-(void)updateTrackingAreas{
    [super updateTrackingAreas];if(tracking)[self removeTrackingArea:tracking];
    tracking=[[NSTrackingArea alloc] initWithRect:NSZeroRect
       options:NSTrackingInVisibleRect|NSTrackingActiveInKeyWindow|NSTrackingMouseEnteredAndExited|NSTrackingMouseMoved owner:self userInfo:nil];
    [self addTrackingArea:tracking];
}
-(Hit)targetAt:(NSEvent*)e{NSPoint p=[self convertPoint:e.locationInWindow fromView:nil];return u.hit(p.x,p.y);}
-(void)mouseMoved:(NSEvent*)e{auto hit=[self targetAt:e];NSPoint p=[self convertPoint:e.locationInWindow fromView:nil];
    auto asked=u.point(p.x,p.y);
    if(asked==UI::Changed)self.needsDisplay=YES;else if(asked==UI::TipMoved)[self placeTip];
    [(hit.cmd?NSCursor.pointingHandCursor:NSCursor.arrowCursor) set];}
-(void)mouseEntered:(NSEvent*)e{[self mouseMoved:e];}
-(void)mouseExited:(NSEvent*)e{if(u.focus({}))self.needsDisplay=YES;}
-(void)mouseDown:(NSEvent*)e{
    if(e.modifierFlags&NSEventModifierFlagControl){[self rightMouseDown:e];return;}
    u.down=[self targetAt:e];
    if(u.down.cmd==ScrollBar){u.grabBar([self convertPoint:e.locationInWindow fromView:nil].y);self.needsDisplay=YES;return;}
    u.pressed=true;
}
-(void)mouseDragged:(NSEvent*)e{
    if(u.dragBar([self convertPoint:e.locationInWindow fromView:nil].y))self.needsDisplay=YES;
}
-(void)mouseUp:(NSEvent*)e{
    if(u.dragging){u.dragging=false;self.needsDisplay=YES;return;}
    auto h=[self targetAt:e];bool ok=u.pressed&&h==u.down;u.pressed=false;if(ok)u.activate(h);self.needsDisplay=YES;
}
-(void)scrollWheel:(NSEvent*)e{
    double step=e.scrollingDeltaY*(e.hasPreciseScrollingDeltas?1.:39.);
    if(e.phase||e.momentumPhase){
        if(e.phase&(NSEventPhaseMayBegin|NSEventPhaseBegan))stroke={};
        bool open=stroke.axis==Stroke::Unknown;
        step=stroke.move(e.scrollingDeltaX,step);
        if(open&&stroke.axis==Stroke::Across&&(e.phase&(NSEventPhaseBegan|NSEventPhaseChanged)))[self swipe:e];
    }
    if(u.wheel(-step))self.needsDisplay=YES;
}
// "Swipe between pages" of the system settings, with two fingers. The system follows the gesture and decides
// whether it went far enough.
-(void)swipe:(NSEvent*)e{
    if(!NSEvent.isSwipeTrackingFromScrollEventsEnabled||u.pressed)return;
    double back=u.leads(Back),ahead=u.leads(Forward);
    if(!back&&!ahead)return;
    __weak DiskView* weak=self;
    [e trackSwipeEventWithOptions:NSEventSwipeTrackingLockDirection|NSEventSwipeTrackingClampGestureAmount
        dampenAmountThresholdMin:-ahead max:back usingHandler:^(CGFloat amount,NSEventPhase phase,BOOL complete,BOOL* stop){
        DiskView* view=weak;
        if(!view){*stop=YES;return;}
        bool over=complete||(phase&(NSEventPhaseEnded|NSEventPhaseCancelled));
        [view showArrow:over?0:amount];
        if(phase==NSEventPhaseEnded)[view turn:amount>0?Back:Forward];
        if(over)*stop=YES;
    }];
}
-(void)showArrow:(double)way{
    arrowView.hidden=!way;
    if(!way)return;
    if((way>0)!=(arrowView->way>0))arrowView.needsDisplay=YES;
    arrowView->way=way;
    double side=arrowView.bounds.size.width,far=std::min(1.,std::abs(way)*2),x=(side+16)*far-side;
    arrowView.alphaValue=.3+.7*far;
    [arrowView setFrameOrigin:NSMakePoint(way>0?x:self.bounds.size.width-side-x,std::floor(u.cy-side*.5))];
}
-(void)turn:(Cmd)way{
    if(u.leads(way)&&!u.pressed){u.activate({way});self.needsDisplay=YES;}
}
// The same setting with three fingers.
-(void)swipeWithEvent:(NSEvent*)e{
    if(e.deltaX)[self turn:e.deltaX>0?Back:Forward];
}
-(void)otherMouseUp:(NSEvent*)e{
    if(e.buttonNumber==3||e.buttonNumber==4){u.activate({e.buttonNumber==3?Back:Forward});self.needsDisplay=YES;}
    else [super otherMouseUp:e];
}
// The symbols are those of the same commands in the Finder. Two of them are missing
// before macOS 26 and macOS 15, there an older symbol with the same meaning stands in.
-(NSMenu*)menuFor:(const Target&)t{
    NSMenu* menu=[NSMenu new];menu.autoenablesItems=NO;
    auto add=[&](int tag,NSString* sign,const char* label,bool enabled=true){
        NSMenuItem* row=[menu addItemWithTitle:words(label) action:@selector(chooseContext:) keyEquivalent:@""];
        row.tag=tag;row.target=self;row.enabled=enabled;
        row.image=[NSImage imageWithSystemSymbolName:sign accessibilityDescription:nil];
        NSString* older=@{@"finder":@"folder",@"document.on.document":@"doc.on.doc"}[sign];
        if(!row.image&&older)row.image=[NSImage imageWithSystemSymbolName:older accessibilityDescription:nil];
    };
    bool folder=t.item.kind==1;
    add(Inspect,folder?@"chart.pie":@"info.circle",folder?T.menu_open:T.menu_details,t.item.id!=u.info.root);
    if(!t.item.label.empty()){
        add(ShowInFolder,@"finder",T.menu_show_mac);
        add(CopyName,@"document.on.document",T.menu_copy);
        [menu addItem:NSMenuItem.separatorItem];
        add(Trash,@"trash",T.menu_trash,t.writable);
        add(Erase,@"xmark",T.menu_erase,t.writable);
    }
    return menu;
}
-(void)chooseContext:(NSMenuItem*)sender{contextChoice=int(sender.tag);}
-(void)rightMouseDown:(NSEvent*)e{
    auto t=u.context([self targetAt:e]);if(!t)return;
    NSMenu* menu=[self menuFor:*t];
    contextChoice=0;u.pressed=true;u.pointing=false;self.needsDisplay=YES;
    [NSMenu popUpContextMenu:menu withEvent:e forView:self];
    u.pressed=false;u.focus({});u.invoke(contextChoice,*t);self.needsDisplay=YES;
}
-(void)keyDown:(NSEvent*)e{
    switch(e.keyCode){
        case 115:u.scrollTo(0);break;
        case 119:u.scrollTo(u.maxScroll());break;
        case 116:u.wheel(-u.viewport());break;
        case 121:u.wheel(u.viewport());break;
        case 53:u.key(u.session&&!u.info.state?4:0);break;
        case 51:u.key(0);break;
        case 36:u.key(2);break;
        case 126:u.key(-1);break;
        case 125:u.key(1);break;
        default:[super keyDown:e];return;
    } self.needsDisplay=YES;
}
@end
// The menu of the program. It is made anew when the language changes.
static void programMenu(){
    NSMenu* menu=[NSMenu new];NSMenuItem* item=[NSMenuItem new];[menu addItem:item];item.submenu=[NSMenu new];
    auto add=[&](const string& label,SEL action,NSString* key){[item.submenu addItemWithTitle:words(label.c_str()) action:action keyEquivalent:key];};
    add(string(T.settings)+"…",@selector(openSettings:),@",");
    [item.submenu addItem:NSMenuItem.separatorItem];
    add(string(T.choose_folder)+"…",@selector(pick),@"o");
    add(T.menu_copy,@selector(copy:),@"c");
    add(T.close,@selector(performClose:),@"w");
    add(T.quit,@selector(terminate:),@"q");
    NSApp.mainMenu=menu;
}
@interface DiskDelegate:NSObject<NSApplicationDelegate>
@property(nonatomic,strong) NSWindow* window;
@end
@implementation DiskDelegate
-(NSApplicationTerminateReply)applicationShouldTerminate:(NSApplication*)sender{
    return [(DiskView*)self.window.contentView windowShouldClose:self.window]?NSTerminateNow:NSTerminateCancel;
}
// A folder that starts the program arrives before the window exists.
-(void)application:(NSApplication*)sender openURLs:(NSArray<NSURL*>*)urls{
    if(self.window){[(DiskView*)self.window.contentView open:urls.firstObject chosen:NO];[self.window makeKeyAndOrderFront:nil];}
    else if(urls.firstObject.fileSystemRepresentation)initial=urls.firstObject.fileSystemRepresentation;
}
// The command in the menu of a folder in the Finder, declared as a service in Info.plist.
-(void)openFolder:(NSPasteboard*)pasteboard userData:(NSString*)data error:(NSString**)error{
    NSArray* urls=[pasteboard readObjectsForClasses:@[NSURL.class] options:@{NSPasteboardURLReadingFileURLsOnlyKey:@YES}];
    if(urls.count){[self application:NSApp openURLs:urls];[NSApp activate];}
}
-(BOOL)applicationShouldTerminateAfterLastWindowClosed:(NSApplication*)sender{return YES;}
-(void)applicationWillTerminate:(NSNotification*)notification{[(DiskView*)self.window.contentView finish];}
-(void)applicationDidFinishLaunching:(NSNotification*)notification{
    auto frame=NSMakeRect(0,0,mapSize.width,mapSize.height);
    self.window=[[NSWindow alloc]initWithContentRect:frame styleMask:NSWindowStyleMaskTitled|NSWindowStyleMaskClosable|
      NSWindowStyleMaskResizable|NSWindowStyleMaskMiniaturizable backing:NSBackingStoreBuffered defer:NO];
    self.window.title=@"DiskEye";self.window.contentMinSize=mapMinimum;
    self.window.releasedWhenClosed=NO;
    DiskView* view=[[DiskView alloc]initWithFrame:frame];self.window.contentView=view;self.window.delegate=view;
    [self.window makeFirstResponder:view];self.window.acceptsMouseMovedEvents=YES;
    if(hiddenTest){dispatch_async(dispatch_get_main_queue(),^{[view start];});return;}
    programMenu();NSApp.servicesProvider=self;
    [view start];[self.window center];[self.window makeKeyAndOrderFront:nil];[NSApp activate];
}
@end
int main(int argc,char** argv){
    if(argc>=2&&Path(argv[1])=="--retry")return reader::retry(nullptr,argc==3&&Path(argv[2])=="--limited");
    if(argc>2&&Path(argv[1])=="--details")return reader::verify(argv[2],true);
    if(argc>2&&Path(argv[1])=="--verify")return reader::verify(argv[2]);
    if(argc>2&&Path(argv[1])=="--reader")return reader::run(argv[2],argc==4&&Path(argv[3])=="--limited");
    hiddenTest=argc>2&&Path(argv[1])=="--probe";
    if(hiddenTest){initial=argv[2];if(argc>3)other=argv[3];}
    else if(argc>1&&argv[1][0]=='/')initial=argv[1];
    if(!hiddenTest)preferred=systemTongues();
    speak("");
    @autoreleasepool{
        [NSApplication sharedApplication];
        [NSApp setActivationPolicy:hiddenTest?NSApplicationActivationPolicyProhibited:NSApplicationActivationPolicyRegular];
        __attribute__((objc_precise_lifetime)) DiskDelegate* d=[DiskDelegate new];
        NSApp.delegate=d;[NSApp run];(void)d;
    }return 0;
}
