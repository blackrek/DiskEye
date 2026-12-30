#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <windowsx.h>
#include <psapi.h>
#include <d2d1.h>
#include <dwrite.h>
#include <wrl/client.h>
#include <wrl/implements.h>
#include "../native/check.hpp"
#include "labels.hpp"
#pragma comment(lib,"d2d1")
#pragma comment(lib,"dwrite")
#pragma comment(lib,"user32")
#pragma comment(lib,"gdi32")
#pragma comment(lib,"ole32")
using namespace demo;
using Microsoft::WRL::ComPtr;

static void checkHR(HRESULT hr){require(SUCCEEDED(hr));}
static D2D1_COLOR_F rgb(int v){return D2D1::ColorF((UINT32)v);}
// Keep DirectWrite and the backing store of the main canvas lazy: the start screen is drawn with GDI.
// A shape or a label is drawn four times larger over a copy of its place and put back reduced,
// so its edges come out smooth on any background. The target is a picture in memory.
struct StartScreen {
    static constexpr bool startOnly=true;
    HDC out;UINT dpi;
    HFONT fonts[2][33]{};
    ~StartScreen(){for(auto& weight:fonts)for(auto font:weight)if(font)DeleteObject(font);}
    int px(double n)const{return int(std::lround(n*dpi/96.));}
    static COLORREF rgbOf(int c){return RGB(c>>16,(c>>8)&255,c&255);}
    int scale()const{return dpi<144?4:3;}
    HFONT font(int size,bool bold){
        auto& f=fonts[bold][std::clamp(size,1,32)];
        if(!f)f=CreateFontW(-MulDiv(size*scale(),dpi,96),0,0,0,bold?FW_SEMIBOLD:FW_NORMAL,
            FALSE,FALSE,FALSE,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,
            NONANTIALIASED_QUALITY,DEFAULT_PITCH,L"Segoe UI");
        return f;
    }
    template<class Draw>void smooth(int x,int y,int width,int height,int k,Draw draw){
        if(width<=0||height<=0)return;
        HDC tmp=CreateCompatibleDC(out);
        auto bitmap=CreateCompatibleBitmap(out,width*k,height*k);
        auto previous=SelectObject(tmp,bitmap);
        SetStretchBltMode(tmp,COLORONCOLOR);
        StretchBlt(tmp,0,0,width*k,height*k,out,x,y,width,height,SRCCOPY);
        draw(tmp,RECT{0,0,width*k,height*k});
        int old=SetStretchBltMode(out,HALFTONE);
        SetBrushOrgEx(out,0,0,nullptr);
        StretchBlt(out,x,y,width,height,tmp,0,0,width*k,height*k,SRCCOPY);
        SetStretchBltMode(out,old);
        SelectObject(tmp,previous);DeleteObject(bitmap);DeleteDC(tmp);
    }
    void box(Rect r,int color){
        RECT rc{px(r.x),px(r.y),px(r.x+r.w),px(r.y+r.h)};
        HBRUSH b=CreateSolidBrush(rgbOf(color));
        FillRect(out,&rc,b);DeleteObject(b);
    }
    // The width of a bold line, as the main canvas measures it.
    double textWidth(const string& v,int size){
        wchar_t buf[512];
        int n=MultiByteToWideChar(CP_UTF8,0,v.data(),int(v.size()),buf,512);
        if(!n)return 0;
        auto old=SelectObject(out,font(size,true));
        SIZE bounds{};GetTextExtentPoint32W(out,buf,n,&bounds);
        SelectObject(out,old);
        return std::ceil(bounds.cx*96./(double(scale())*dpi));
    }
    void text(const string& v,Rect r,int size,int color,bool bold,int align){
        wchar_t buf[512];
        int n=MultiByteToWideChar(CP_UTF8,0,v.data(),int(v.size()),buf,512);
        if(!n)return;
        int k=scale();
        auto face=font(size,bold);
        auto old=SelectObject(out,face);
        SIZE bounds{};GetTextExtentPoint32W(out,buf,n,&bounds);
        SelectObject(out,old);
        // Three pixels at each side keep the smoothed edges of the letters. A line that does not fit ends with dots.
        int full=int(bounds.cx)/k+6,width=std::min(px(r.w)+6,full),height=std::min(px(r.h),int(bounds.cy)/k+2);
        int x=align==0?px(r.x)-3:align==2?px(r.x+r.w)-width+3:px(r.x+r.w*.5)-width/2;
        smooth(x,px(r.y+r.h*.5)-height/2,width,height,k,[&](HDC tmp,RECT rc){
            auto previous=SelectObject(tmp,face);
            SetBkMode(tmp,TRANSPARENT);SetTextColor(tmp,rgbOf(color));
            DrawTextW(tmp,buf,n,&rc,DT_SINGLELINE|DT_NOPREFIX|DT_END_ELLIPSIS|DT_CENTER|DT_VCENTER);
            SelectObject(tmp,previous);
        });
    }
    void round(Rect r,double radius,int color){
        int k=4,corner=px(radius*2)*k;
        smooth(px(r.x),px(r.y),px(r.w),px(r.h),k,[&](HDC tmp,RECT rc){
            auto fill=CreateSolidBrush(rgbOf(color));
            auto oldBrush=SelectObject(tmp,fill);auto oldPen=SelectObject(tmp,GetStockObject(NULL_PEN));
            RoundRect(tmp,0,0,rc.right+1,rc.bottom+1,corner,corner);
            SelectObject(tmp,oldPen);SelectObject(tmp,oldBrush);DeleteObject(fill);
        });
    }
};
// A small picture for the hint, which moves over the finished picture of the map.
struct Layer {
    HDC dc=CreateCompatibleDC(nullptr);
    HBITMAP bitmap=nullptr,old=nullptr;
    int w=0,h=0;
    ~Layer(){
        if(old)SelectObject(dc,old);
        if(bitmap)DeleteObject(bitmap);
        DeleteDC(dc);
    }
    void resize(int width,int height){
        if(w==width&&h==height)return;
        BITMAPINFO info{};
        info.bmiHeader={sizeof(BITMAPINFOHEADER),width,-height,1,32,BI_RGB};
        auto next=CreateDIBSection(dc,&info,DIB_RGB_COLORS,nullptr,nullptr,0);
        require(next!=nullptr);
        auto previous=(HBITMAP)SelectObject(dc,next);
        if(!bitmap)old=previous;else DeleteObject(previous);
        bitmap=next;w=width;h=height;
    }
};
struct Canvas {
    HDC dc=CreateCompatibleDC(nullptr);
    HBITMAP bitmap=nullptr,old=nullptr;
    void* pixels=nullptr;
    int w=0,h=0;
    ComPtr<ID2D1Factory> factory;
    ComPtr<ID2D1DCRenderTarget> target;
    ComPtr<ID2D1SolidColorBrush> brush;
    ComPtr<IDWriteFactory> fonts;
    ComPtr<IDWriteTextFormat> formats[33][2][3];
    void init(){
        checkHR(D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED,factory.GetAddressOf()));
        checkHR(DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED,__uuidof(IDWriteFactory),
            reinterpret_cast<IUnknown**>(fonts.GetAddressOf())));
    }
    ~Canvas(){
        if(old)SelectObject(dc,old);
        if(bitmap)DeleteObject(bitmap);
        DeleteDC(dc);
    }
    void prepare(int width,int height,UINT dpi){
        if(!factory)init();
        if(!target){
            auto prop=D2D1::RenderTargetProperties(D2D1_RENDER_TARGET_TYPE_SOFTWARE,
                D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM,D2D1_ALPHA_MODE_IGNORE));
            checkHR(factory->CreateDCRenderTarget(&prop,&target));
            checkHR(target->CreateSolidColorBrush(rgb(ink),&brush));
            w=0;
        }
        if(w!=width||h!=height){
            w=width;h=height;
            BITMAPINFO info{};
            info.bmiHeader={sizeof(BITMAPINFOHEADER),w,-h,1,32,BI_RGB};
            auto next=CreateDIBSection(dc,&info,DIB_RGB_COLORS,&pixels,nullptr,0);
            require(next!=nullptr);
            auto previous=(HBITMAP)SelectObject(dc,next);
            if(!bitmap)old=previous;else DeleteObject(previous);
            bitmap=next;
            aim(dc,w,h);
        }
        target->SetDpi(float(dpi),float(dpi));
        target->BeginDraw();
    }
    void aim(HDC out,int width,int height){
        RECT r{0,0,width,height};
        checkHR(target->BindDC(out,&r));
    }
    // End a picture. When the device is lost, the target is made again with the next one.
    bool finish(){
        HRESULT hr=target->EndDraw();
        if(hr==D2DERR_RECREATE_TARGET){target.Reset();brush.Reset();return false;}
        checkHR(hr);return true;
    }
    void box(Rect r,int c){
        brush->SetColor(rgb(c));
        target->FillRectangle(D2D1::RectF(float(r.x),float(r.y),float(r.x+r.w),float(r.y+r.h)),brush.Get());
    }
    void round(Rect r,double radius,int c){
        brush->SetColor(rgb(c));
        target->FillRoundedRectangle(D2D1::RoundedRect(
            D2D1::RectF(float(r.x),float(r.y),float(r.x+r.w),float(r.y+r.h)),float(radius),float(radius)),brush.Get());
    }
    void clip(double x,double y,double width,double height){
        target->PushAxisAlignedClip(D2D1::RectF(float(x),float(y),float(x+width),float(y+height)),D2D1_ANTIALIAS_MODE_ALIASED);
    }
    void unclip(){target->PopAxisAlignedClip();}
    IDWriteTextFormat* format(int size,bool bold,int align){
        auto& f=formats[size][bold][align];
        if(!f){
            checkHR(fonts->CreateTextFormat(L"Segoe UI",nullptr,bold?DWRITE_FONT_WEIGHT_SEMI_BOLD:DWRITE_FONT_WEIGHT_NORMAL,
                DWRITE_FONT_STYLE_NORMAL,DWRITE_FONT_STRETCH_NORMAL,float(size),L"ru-RU",&f));
            f->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
            f->SetTextAlignment(align==0?DWRITE_TEXT_ALIGNMENT_LEADING:align==1?DWRITE_TEXT_ALIGNMENT_CENTER:DWRITE_TEXT_ALIGNMENT_TRAILING);
            f->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
        }
        return f.Get();
    }
    double textWidth(const string& v,int size){
        if(v.empty())return 0;
        wchar_t buf[2048];
        int n=MultiByteToWideChar(CP_UTF8,0,v.data(),int(v.size()),buf,2048);
        ComPtr<IDWriteTextLayout> layout;
        DWRITE_TEXT_METRICS metrics{};
        if(!n||FAILED(fonts->CreateTextLayout(buf,n,format(size,true,0),65536,64,&layout))||
           FAILED(layout->GetMetrics(&metrics)))return 65536;
        return std::ceil(metrics.widthIncludingTrailingWhitespace);
    }
    void text(const string& v,Rect r,int size,int c,bool bold,int align){
        wchar_t buf[2048];
        int n=MultiByteToWideChar(CP_UTF8,0,v.data(),int(v.size()),buf,2048);
        brush->SetColor(rgb(c));
        target->DrawText(buf,n,format(size,bold,align),D2D1::RectF(float(r.x),float(r.y),float(r.x+r.w),float(r.y+r.h)),
            brush.Get(),D2D1_DRAW_TEXT_OPTIONS_CLIP);
    }
    ComPtr<IDWriteTextFormat> labels[3];
    ComPtr<IDWriteInlineObject> dots[3];
    // The place of a name in a sector, or nothing where it does not fit. Without `draw` the place is only found.
    std::optional<live::LabelBox> folderLabel(const string& name,const live::LabelArea& area,double cx,double cy,int size,bool trim,int color,bool draw=true){
        wchar_t buf[2048];
        int n=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,name.data(),int(name.size()),buf,2048);
        if(!n)return {};
        auto& font=labels[size-12];
        auto& ellipsis=dots[size-12];
        if(!font){
            checkHR(fonts->CreateTextFormat(L"Segoe UI",nullptr,DWRITE_FONT_WEIGHT_SEMI_BOLD,
                DWRITE_FONT_STYLE_NORMAL,DWRITE_FONT_STRETCH_NORMAL,float(size),L"ru-RU",&font));
            font->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
            font->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
            font->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
            checkHR(fonts->CreateEllipsisTrimmingSign(font.Get(),&ellipsis));
        }
        ComPtr<IDWriteTextLayout> layout;
        DWRITE_TEXT_METRICS m{};
        if(FAILED(fonts->CreateTextLayout(buf,n,font.Get(),65536,256,&layout))||
           FAILED(layout->GetMetrics(&m))||m.lineCount!=1)return {};
        auto b=area.layout(m.widthIncludingTrailingWhitespace,m.height,trim);
        if(!b||!draw)return b;
        if(trim){
            DWRITE_TRIMMING trimming{DWRITE_TRIMMING_GRANULARITY_CHARACTER,0,0};
            if(FAILED(layout->SetTrimming(&trimming,ellipsis.Get())))return {};
        }
        layout->SetMaxWidth(float(b->width));layout->SetMaxHeight(float(b->height));
        D2D1_MATRIX_3X2_F prev;
        target->GetTransform(&prev);
        float c=float(std::cos(b->angle)),s=float(std::sin(b->angle));
        target->SetTransform(D2D1::Matrix3x2F(c,s,-s,c,float(cx+b->x),float(cy+b->y)));
        brush->SetColor(rgb(color));
        target->DrawTextLayout(D2D1::Point2F(float(-b->width*.5),float(-b->height*.5)),
            layout.Get(),brush.Get(),D2D1_DRAW_TEXT_OPTIONS_CLIP);
        target->SetTransform(prev);
        return b;
    }
    void polygon(Point* p,int count,int c,bool outline){
        ComPtr<ID2D1PathGeometry> path;ComPtr<ID2D1GeometrySink> sink;
        checkHR(factory->CreatePathGeometry(&path));checkHR(path->Open(&sink));
        sink->BeginFigure({float(p[0].x),float(p[0].y)},D2D1_FIGURE_BEGIN_FILLED);
        for(int i=1;i<count;++i)sink->AddLine({float(p[i].x),float(p[i].y)});
        sink->EndFigure(D2D1_FIGURE_END_CLOSED);checkHR(sink->Close());
        brush->SetColor(rgb(c));target->FillGeometry(path.Get(),brush.Get());
        if(outline){brush->SetColor(rgb(ink));target->DrawGeometry(path.Get(),brush.Get(),2);}
    }
};

#include <shobjidl.h>
#include <dwmapi.h>
#include <shlobj.h>
#include <sherrors.h>
#include <shellapi.h>
#include "access.hpp"
#include "win-space.hpp"
#include "watch.hpp"
#include "folder-menu.hpp"
#include "probe.hpp"
#pragma comment(lib,"shell32")
#pragma comment(lib,"uuid")
#pragma comment(lib,"dwmapi")
using namespace live;
// Names and free space of the given disks. Network disks are left alone: nothing connects
// before the user asks. A drive without a disk in it keeps its letter and stays unmeasured.
static std::vector<Drive> measureDisks(const std::vector<Path>& roots){
    DWORD mode=0;
    SetThreadErrorMode(SEM_FAILCRITICALERRORS|SEM_NOOPENFILEERRORBOX,&mode);
    std::vector<Drive> found;
    for(auto& root:roots){
        Drive d;d.path=root;d.brief=string(1,char(root[0]))+":";d.label=d.brief;
        UINT type=GetDriveTypeW(root.c_str());
        if(type==DRIVE_FIXED||type==DRIVE_REMOVABLE||type==DRIVE_CDROM||type==DRIVE_RAMDISK){
            wchar_t name[MAX_PATH+1]{};
            if(GetVolumeInformationW(root.c_str(),name,MAX_PATH+1,nullptr,nullptr,nullptr,nullptr,0)&&name[0])
                d.label=UI::shown(name)+" ("+d.brief+")";
            ULARGE_INTEGER callerFree{};
            if(GetDiskFreeSpaceExW(root.c_str(),&callerFree,nullptr,nullptr)){
                d.free=callerFree.QuadPart;d.sized=true;
                B stats[6]{};
                reader::space(root,stats);
                if(stats[2]){d.used=stats[2];d.free=stats[3];d.reserve=stats[4];}
            }
        }
        found.push_back(std::move(d));
    }
    SetThreadErrorMode(mode,nullptr);
    return found;
}
// Whether the applications are dark in the settings of Windows.
static bool darkSystem(){
    DWORD light=1,size=sizeof(light);
    RegGetValueW(HKEY_CURRENT_USER,L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",
        L"AppsUseLightTheme",RRF_RT_REG_DWORD,nullptr,&light,&size);
    return !light;
}
// The title bar and the menus follow the theme of the window. The menus have no documented call for it: this one has
// been in Windows since version 1903 under a number without a name. Where it is missing, the menus stay light.
static void dressWindow(HWND hwnd){
    BOOL on=dark;
    DwmSetWindowAttribute(hwnd,DWMWA_USE_IMMERSIVE_DARK_MODE,&on,sizeof(on));
    OSVERSIONINFOW version{sizeof(version)};
    using Version=LONG(WINAPI*)(OSVERSIONINFOW*);
    auto ask=(Version)GetProcAddress(GetModuleHandleW(L"ntdll.dll"),"RtlGetVersion");
    if(!ask||ask(&version)||version.dwBuildNumber<18362)return;
    static HMODULE themes=LoadLibraryExW(L"uxtheme.dll",nullptr,LOAD_LIBRARY_SEARCH_SYSTEM32);
    if(!themes)return;
    using Mode=int(WINAPI*)(int);using Flush=void(WINAPI*)();
    enum{ForceDark=2,ForceLight=3};
    if(auto mode=(Mode)GetProcAddress(themes,MAKEINTRESOURCEA(135)))mode(on?ForceDark:ForceLight);
    if(auto flush=(Flush)GetProcAddress(themes,MAKEINTRESOURCEA(136)))flush();
}
struct Main {
    UINT interval=16;
    UI u;Probe probe;Canvas canvas;HWND hwnd{};int w=960,h=660;UINT dpi=96;
    // The picture in memory is the map without the hint. `stale` asks for a new one with the next paint.
    Layer hint;RECT hintShown{};bool stale=true;
    void redraw(){stale=true;InvalidateRect(hwnd,nullptr,FALSE);}
    RECT hintRect()const{
        if(!u.tip.w)return {};
        auto at=u.tipPlace();
        int x=int(std::lround(at.x*dpi/96.)),y=int(std::lround(at.y*dpi/96.));
        return {x,y,x+hint.w,y+hint.h};
    }
    void moveHint(){
        RECT next=hintRect();
        InvalidateRect(hwnd,&hintShown,FALSE);InvalidateRect(hwnd,&next,FALSE);
        hintShown=next;
    }
    bool drawHint(){
        u.tell(canvas);
        if(!u.tip.w)return true;
        double k=dpi/96.;
        hint.resize(int(std::ceil(u.tip.w*k)),int(std::ceil(u.tip.h*k)));
        canvas.aim(hint.dc,hint.w,hint.h);
        canvas.target->BeginDraw();
        u.paintTip(canvas,{0,0,hint.w/k,hint.h/k});
        if(!canvas.finish())return false;
        canvas.aim(canvas.dc,canvas.w,canvas.h);
        return true;
    }
    RECT stripRect()const{
        auto at=u.stripPlace();int y=int(std::lround(at.y*dpi/96.));
        return {0,y,w,y+int(std::lround(at.h*dpi/96.))};
    }
    void moveStrip(){auto at=stripRect();InvalidateRect(hwnd,&at,FALSE);}
    void drawStrip(HDC dc){
        auto at=stripRect();auto [from,to]=u.strip(stamp());
        int a=int(std::lround(w*from)),b=std::max(a,int(std::lround(w*to)));
        auto fill=[&](int x,int end,int color){
            RECT r{x,at.top,end,at.bottom};auto brush=CreateSolidBrush(RGB(color>>16,color>>8&255,color&255));
            if(end>x)FillRect(dc,&r,brush);
            DeleteObject(brush);
        };
        fill(0,a,track);fill(a,b,blue);fill(b,w,track);
        ExcludeClipRect(dc,at.left,at.top,at.right,at.bottom);
    }
    // Every pixel is written once, so the hint and the strip move without flicker.
    void show(HDC dc,const RECT& part){
        hintShown=hintRect();
        if(!IsRectEmpty(&hintShown)){
            BitBlt(dc,hintShown.left,hintShown.top,hint.w,hint.h,hint.dc,0,0,SRCCOPY);
            ExcludeClipRect(dc,hintShown.left,hintShown.top,hintShown.right,hintShown.bottom);
        }
        if(u.busy())drawStrip(dc);
        BitBlt(dc,part.left,part.top,part.right-part.left,part.bottom-part.top,canvas.dc,part.left,part.top,SRCCOPY);
    }
    void paint(HDC dc,const RECT& part){
        if(stale||(!u.session&&!u.settingsOpen))draw(dc);else show(dc,part);
    }
    // Without a screen to draw on, the whole picture with the hint stays in memory.
    void draw(HDC dc=nullptr){
        u.layout(w*96./dpi,h*96./dpi);
        if(!u.session&&!u.settingsOpen){
            // The hidden test window reads its picture from the canvas.
            if(probe.enabled&&canvas.bitmap){StartScreen start{canvas.dc,dpi};u.paint(start);GdiFlush();return;}
            HDC out=dc?dc:GetDC(hwnd);
            HDC memory=CreateCompatibleDC(out);
            auto picture=CreateCompatibleBitmap(out,w,h);
            auto old=SelectObject(memory,picture);
            {StartScreen start{memory,dpi};u.paint(start);}
            BitBlt(out,0,0,w,h,memory,0,0,SRCCOPY);
            SelectObject(memory,old);DeleteObject(picture);DeleteDC(memory);
            if(!dc)ReleaseDC(hwnd,out);
            return;
        }
        canvas.prepare(w,h,dpi);
        u.paint(canvas,!dc);
        if(!canvas.finish()||(dc&&!drawHint())){redraw();return;}
        if(!dc)return;
        stale=false;
        show(dc,{0,0,w,h});
    }
    bool chooseFolder(Path& out,const char* title){
        ComPtr<IFileOpenDialog> dialog;
        if(FAILED(CoCreateInstance(CLSID_FileOpenDialog,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&dialog))))return false;
        DWORD flags=0;dialog->GetOptions(&flags);
        dialog->SetOptions(flags|FOS_PICKFOLDERS|FOS_FORCEFILESYSTEM|FOS_DONTADDTORECENT);
        dialog->SetTitle(wide(title).c_str());
        if(FAILED(dialog->Show(hwnd)))return false;
        ComPtr<IShellItem> file;PWSTR name=nullptr;
        if(FAILED(dialog->GetResult(&file))||FAILED(file->GetDisplayName(SIGDN_FILESYSPATH,&name)))return false;
        out=name;CoTaskMemFree(name);return true;
    }
    void select(){
        Path chosen;
        if(chooseFolder(chosen,T.pick_scan))u.start(chosen,true);
    }
    // The settings remember where the window stood and whether it was maximized.
    void keepPlace(){
        WINDOWPLACEMENT at{sizeof(at)};
        if(!u.store||u.store->loading()||!GetWindowPlacement(hwnd,&at))return;
        auto& r=at.rcNormalPosition;
        Placement now{r.left,r.top,r.right-r.left,r.bottom-r.top,at.showCmd==SW_SHOWMAXIMIZED};
        if(now.valid()&&!(now==u.prefs.window)){u.prefs.window=now;u.store->save(u.prefs);}
    }
    // Put the window back if its place is still on a connected monitor.
    bool restorePlace(){
        auto& p=u.prefs.window;
        RECT r{p.x,p.y,p.x+p.w,p.y+p.h};
        if(!p.valid()||!MonitorFromRect(&r,MONITOR_DEFAULTTONULL))return false;
        WINDOWPLACEMENT at{sizeof(at)};at.rcNormalPosition=r;at.showCmd=SW_HIDE;
        return SetWindowPlacement(hwnd,&at)&&p.zoomed;
    }
    void save(){
        if(!GetEnvironmentVariableW(L"DISK_STUDY_FRAME",nullptr,0))return;
        FILE* f=nullptr;if(!fopen_s(&f,"frame.bgra","wb")){fwrite(canvas.pixels,4,960*660,f);fclose(f);}
    }
    // The letters are known at once. Names and free space are read on another thread, because a
    // sleeping disk must not hold the window.
    static constexpr UINT disksMeasured=WM_APP+1;
    bool measuring=false,measureAgain=false;
    double measuredAt=0;
    void drives(){
        auto mask=GetLogicalDrives();
        std::vector<Drive> next;
        for(int i=0;i<26;++i)if(mask&(1u<<i)){
            Drive d{Path(1,wchar_t('A'+i))+L":\\",string(1,char('A'+i))+":"};
            d.brief=d.label;
            // What is known about a disk stays until the fresh answer comes.
            for(auto& old:u.drives)if(old.path==d.path){d.label=old.label;d.free=old.free;d.sized=old.sized;d.used=old.used;d.reserve=old.reserve;}
            next.push_back(std::move(d));
        }
        u.drives=std::move(next);
        measure(true);
    }
    // A change of the disks is always read. Other askers are skipped while an answer is on its way or fresh.
    void measure(bool changed=false){
        if(probe.enabled||!hwnd)return;
        if(measuring){measureAgain|=changed;return;}
        if(!changed&&stamp()-measuredAt<2000)return;
        measuring=true;measureAgain=false;
        std::vector<Path> roots;
        for(auto& d:u.drives)roots.push_back(d.path);
        std::thread([window=hwnd,roots=std::move(roots)]{
            auto found=std::make_unique<std::vector<Drive>>(measureDisks(roots));
            if(PostMessageW(window,disksMeasured,0,(LPARAM)found.get()))found.release();
        }).detach();
    }
    // The answer is applied to the disks that are still listed. Returns whether the row changed.
    bool measured(std::vector<Drive>* answer){
        std::unique_ptr<std::vector<Drive>> found(answer);
        measuring=false;measuredAt=stamp();
        bool changed=false;
        for(auto& f:*found)for(auto& d:u.drives)if(d.path==f.path){
            changed|=d.label!=f.label||d.free!=f.free||d.sized!=f.sized;
            d.label=f.label;d.free=f.free;d.sized=f.sized;d.used=f.used;d.reserve=f.reserve;
        }
        u.measured();
        if(measureAgain)measure(true);
        return changed;
    }
};
// A picture for a line of a menu, out of an icon of the system or of the program. A command that is not available is pale.
static HBITMAP menuSign(const Path& file,int index,UINT dpi,bool enabled){
    int size=GetSystemMetricsForDpi(SM_CXSMICON,dpi);
    HICON icon=nullptr;
    if(SHDefExtractIconW(file.c_str(),index,0,&icon,nullptr,UINT(size))!=S_OK||!icon)return nullptr;
    BITMAPINFO info{};
    info.bmiHeader={sizeof(BITMAPINFOHEADER),size,-size,1,32,BI_RGB};
    void* pixels=nullptr;
    HDC dc=CreateCompatibleDC(nullptr);
    auto picture=CreateDIBSection(dc,&info,DIB_RGB_COLORS,&pixels,nullptr,0);
    if(picture){
        auto old=SelectObject(dc,picture);
        // Over an empty picture the colours come out multiplied by the opacity, as a menu takes them.
        DrawIconEx(dc,0,0,icon,size,size,0,nullptr,DI_NORMAL);
        GdiFlush();
        if(!enabled)for(auto p=static_cast<DWORD*>(pixels),end=p+size*size;p<end;++p){
            DWORD grey=((*p>>16&255)*3+(*p>>8&255)*6+(*p&255))/10*2/5;
            *p=(*p>>24)*2/5<<24|grey<<16|grey<<8|grey;
        }
        SelectObject(dc,old);
    }
    DeleteDC(dc);DestroyIcon(icon);return picture;
}
// The menu of a folder or of a file. The signs belong to the caller and outlive the menu.
// A command has the icon that Windows gives to the same command of its own. Without such an icon the line stays plain.
static HMENU contextMenu(const Target& t,bool open,UINT dpi,std::vector<HBITMAP>& signs){
    auto menu=CreatePopupMenu();if(!menu)return nullptr;
    // The signs stand where a check mark would.
    MENUINFO look{sizeof(look),MIM_STYLE,MNS_CHECKORBMP};SetMenuInfo(menu,&look);
    wchar_t system[MAX_PATH]{},windows[MAX_PATH]{},own[32768]{};
    GetSystemDirectoryW(system,MAX_PATH);GetWindowsDirectoryW(windows,MAX_PATH);GetModuleFileNameW(nullptr,own,32768);
    const Path images=Path(system)+L"\\imageres.dll",shell=Path(system)+L"\\shell32.dll";
    auto add=[&](UINT id,const Path& file,int index,const char* label,bool enabled=true){
        AppendMenuW(menu,MF_STRING|(enabled?MF_ENABLED:MF_GRAYED),id,wide(label).c_str());
        auto sign=menuSign(file,index,dpi,enabled);
        if(!sign)return;
        signs.push_back(sign);
        MENUITEMINFOW row{sizeof(row),MIIM_BITMAP};row.hbmpItem=sign;
        SetMenuItemInfoW(menu,id,FALSE,&row);
    };
    if(t.item.kind==1)add(Inspect,own,0,T.menu_open,!open);
    else add(Inspect,images,-81,T.menu_details,!open);
    if(!t.item.label.empty()){
        add(ShowInFolder,Path(windows)+L"\\explorer.exe",0,T.menu_show);
        add(CopyName,images,-5302,T.menu_copy);
        AppendMenuW(menu,MF_SEPARATOR,0,nullptr);
        add(Trash,images,-5305,T.menu_trash,t.writable);
        add(Erase,shell,-240,T.menu_erase,t.writable);
    }
    return menu;
}
LRESULT CALLBACK dispatchLive(HWND hwnd,UINT msg,WPARAM wp,LPARAM lp){
    auto a=(Main*)GetWindowLongPtrW(hwnd,GWLP_USERDATA);
    if(msg==WM_NCCREATE){a=(Main*)((CREATESTRUCTW*)lp)->lpCreateParams;a->hwnd=hwnd;SetWindowLongPtrW(hwnd,GWLP_USERDATA,LONG_PTR(a));}
    if(!a)return DefWindowProcW(hwnd,msg,wp,lp);
    auto& u=a->u;
    auto hit=[&]{return u.hit(GET_X_LPARAM(lp)*96./a->dpi,GET_Y_LPARAM(lp)*96./a->dpi);};
    auto redraw=[&]{
        if(u.eager()&&a->interval!=16){a->interval=16;SetTimer(hwnd,1,16,nullptr);}
        a->redraw();
    };
    switch(msg){
    case WM_GETMINMAXINFO:((MINMAXINFO*)lp)->ptMinTrackSize={MulDiv(560,GetDpiForWindow(hwnd),96),MulDiv(530,GetDpiForWindow(hwnd),96)};return 0;
    case WM_DPICHANGED:{
        auto b=*(RECT*)lp;a->dpi=HIWORD(wp);
        SetWindowPos(hwnd,nullptr,b.left,b.top,b.right-b.left,b.bottom-b.top,SWP_NOZORDER|SWP_NOACTIVATE);return 0;}
    case WM_SIZE:if(!a->probe.enabled&&wp!=SIZE_MINIMIZED){a->dpi=GetDpiForWindow(hwnd);a->w=LOWORD(lp);a->h=HIWORD(lp);redraw();}return 0;
    case WM_TIMER:{
        double woke=stamp();
        bool changed=u.tick();
        double ticked=stamp();
        UINT wanted=a->probe.enabled||u.eager()||u.busy()||(u.session&&!u.info.state)?16:180;
        if(wanted!=a->interval){a->interval=wanted;SetTimer(hwnd,1,wanted,nullptr);}
        if(a->probe.enabled){
            if(changed)a->draw();
            a->probe.spent(woke,ticked,stamp());
            if(a->probe.step(u,[&]{a->draw();},[&]{a->save();}))PostQuitMessage(0);
        }else if(changed||(u.session&&!u.info.state&&stamp()-u.updated>1500&&wp==2))redraw();
        else if(u.busy())a->moveStrip();
        return 0;
    }
    case WM_SETTINGCHANGE:
        if(lp&&!wcscmp((const wchar_t*)lp,L"ImmersiveColorSet")){u.systemDark=darkSystem();u.wear();redraw();}
        break;
    case WM_DEVICECHANGE:a->drives();redraw();break;
    case Main::disksMeasured:if(a->measured((std::vector<Drive>*)lp))redraw();return 0;
    case WM_ACTIVATEAPP:if(wp)a->measure();break;
    case WM_PAINT:{
        PAINTSTRUCT ps;auto dc=BeginPaint(hwnd,&ps);if(a->w>0&&a->h>0)a->paint(dc,ps.rcPaint);EndPaint(hwnd,&ps);return 0;}
    case WM_MOUSEMOVE:{
        TRACKMOUSEEVENT t{sizeof(t),TME_LEAVE,hwnd,0};TrackMouseEvent(&t);
        auto point=hit();SetCursor(LoadCursorW(nullptr,point.cmd?IDC_HAND:IDC_ARROW));
        auto asked=u.point(GET_X_LPARAM(lp)*96./a->dpi,GET_Y_LPARAM(lp)*96./a->dpi);
        if(asked==UI::Changed)redraw();else if(asked==UI::TipMoved)a->moveHint();
        return 0;}
    case WM_MOUSELEAVE:if(u.focus({}))redraw();return 0;
    case WM_RBUTTONDOWN:
    case WM_LBUTTONDOWN:
        if(msg==WM_LBUTTONDOWN&&hit().cmd==ScrollBar){
            u.grabBar(GET_Y_LPARAM(lp)*96./a->dpi);
            if(u.dragging)SetCapture(hwnd);
            redraw();return 0;
        }
        u.pressed=true;u.down=hit();SetCapture(hwnd);return 0;
    case WM_LBUTTONUP:{
        if(u.dragging){u.dragging=false;ReleaseCapture();redraw();return 0;}
        auto point=hit();bool ok=u.pressed&&point==u.down;u.pressed=false;ReleaseCapture();if(ok)u.activate(point);redraw();return 0;}
    case WM_CAPTURECHANGED:u.dragging=u.pressed=false;return 0;
    case WM_XBUTTONUP:
        u.activate({GET_XBUTTON_WPARAM(wp)==XBUTTON1?Back:Forward});redraw();return TRUE;
    case WM_RBUTTONUP:{
        auto point=hit();bool ok=u.pressed&&point==u.down;
        u.pressed=false;ReleaseCapture();if(!ok)return 0;
        auto t=u.context(point);if(!t)return 0;
        std::vector<HBITMAP> signs;
        auto menu=contextMenu(*t,t->item.id==u.info.root,a->dpi,signs);if(!menu)return 0;
        POINT p{GET_X_LPARAM(lp),GET_Y_LPARAM(lp)};ClientToScreen(hwnd,&p);
        u.pressed=true;u.pointing=false;redraw();UpdateWindow(hwnd);
        auto choice=TrackPopupMenu(menu,TPM_RETURNCMD|TPM_RIGHTBUTTON|TPM_NONOTIFY,p.x,p.y,0,hwnd,nullptr);
        DestroyMenu(menu);for(auto sign:signs)DeleteObject(sign);
        u.pressed=false;u.focus({});u.invoke(choice,*t);redraw();return 0;
    }
    case WM_MOUSEWHEEL:{
        UINT lines=3;SystemParametersInfoW(SPI_GETWHEELSCROLLLINES,0,&lines,0);
        double step=lines==WHEEL_PAGESCROLL?u.viewport():lines*39.;
        if(u.wheel(-double(GET_WHEEL_DELTA_WPARAM(wp))*step/WHEEL_DELTA))redraw();
        return 0;
    }
    case WM_KEYDOWN:
        if(wp==VK_HOME)u.scrollTo(0);
        else if(wp==VK_END)u.scrollTo(u.maxScroll());
        else if(wp==VK_NEXT||wp==VK_PRIOR)u.wheel(wp==VK_NEXT?u.viewport():-u.viewport());
        else if(wp==VK_BACK)u.key(0);else if(wp==VK_ESCAPE)u.key(u.session&&!u.info.state?4:0);
        else if(wp==VK_RETURN)u.key(2);else if(wp==VK_UP||wp==VK_DOWN)u.key(wp==VK_UP?-1:1);
        else if(wp=='O'&&GetKeyState(VK_CONTROL)<0)u.key(3);
        else if(wp==VK_OEM_COMMA&&GetKeyState(VK_CONTROL)<0)u.activate({Settings});
        else if(wp=='C'&&GetKeyState(VK_CONTROL)<0&&u.ready)u.copyPath(u.copyText());
        else if(wp==VK_F5)u.activate({Again});redraw();return 0;
    case WM_DROPFILES:{
        auto drop=(HDROP)wp;wchar_t p[32768]{};
        if(DragQueryFileW(drop,0,p,32768))u.start(p,true);DragFinish(drop);redraw();return 0;}
    case WM_CLOSE:
        if(u.operation&&u.operation->state==Working)return 0;
        break;
    case WM_DESTROY:a->keepPlace();PostQuitMessage(0);return 0;
    }
    return DefWindowProcW(hwnd,msg,wp,lp);
}
int WINAPI wWinMain(HINSTANCE inst,HINSTANCE,PWSTR,int show){
    int argc=0;auto argv=CommandLineToArgvW(GetCommandLineW(),&argc);
    if(argc==2&&Path(argv[1])==L"--request-access")return reader::requestAccess();
    if(argc==5&&Path(argv[1])==L"--access-worker")return reader::accessWorker(argv,volume_report::counters);
    if(argc==2&&Path(argv[1])==L"--retry")return reader::retry();
    if(argc>=3&&Path(argv[1])==L"--details")return reader::verify(argv[2],true);
    if(argc>=3&&Path(argv[1])==L"--verify")return reader::verify(argv[2]);
    if(argc>=3&&Path(argv[1])==L"--reader")return reader::run(argv[2]);
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    checkHR(CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED));
    Main a;a.probe.enabled=argc>=3&&Path(argv[1])==L"--probe";
    if(!a.probe.enabled)preferred=systemTongues();
    speak("");
    a.u.pick=[&]{a.select();};
    a.u.pickSource=[&](Path& out){return a.chooseFolder(out,T.start_hint);};
    a.u.choice=[&](const std::vector<string>& items,int current,double x,double y){
        auto menu=CreatePopupMenu();if(!menu)return -1;
        for(size_t i=0;i<items.size();++i)AppendMenuW(menu,MF_STRING,UINT(i+1),wide(items[i]).c_str());
        if(current>=0&&current<int(items.size()))CheckMenuRadioItem(menu,1,UINT(items.size()),UINT(current+1),MF_BYCOMMAND);
        POINT p{LONG(x*a.dpi/96),LONG(y*a.dpi/96)};ClientToScreen(a.hwnd,&p);
        // The list runs its own message loop: ticks wait for the answer.
        a.u.pressed=true;
        int got=TrackPopupMenu(menu,TPM_RETURNCMD|TPM_NONOTIFY,p.x,p.y,0,a.hwnd,nullptr);
        DestroyMenu(menu);a.u.pressed=false;return got-1;
    };
    a.u.menuShown=folder_menu::on;
    a.u.showMenu=[](bool on){if(on)folder_menu::add(wide(T.open_in));else folder_menu::off();};
    a.u.renamed=[]{folder_menu::refresh(wide(T.open_in));};
    // The settings are read on their own thread while the window is created.
    if(!a.probe.enabled){a.u.store=std::make_unique<Store>(settingsFile());a.u.autostart=argc<=1;}
    a.u.confirm=[&](const FileAction& job){
        return MessageBoxW(a.hwnd,wide(job.explanation()).c_str(),
            wide(job.permanent?T.ask_erase:T.ask_trash).c_str(),
            MB_YESNO|MB_DEFBUTTON2|MB_ICONWARNING)==IDYES;
    };
    a.u.grant=[&](const string& scope){
        int n=MultiByteToWideChar(CP_UTF8,0,scope.c_str(),-1,nullptr,0);
        if(n<=0)return false;
        Path p(n,0);MultiByteToWideChar(CP_UTF8,0,scope.c_str(),-1,p.data(),n);p.pop_back();
        auto body=p+L"\n\n"+wide(T.ask_admin);
        return MessageBoxW(a.hwnd,body.c_str(),wide(T.ask_admin_title).c_str(),MB_YESNO|MB_DEFBUTTON2|MB_ICONQUESTION)==IDYES;
    };
    a.u.copyPath=[&](const string& s){
        if(s.empty())return;
        int n=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,s.c_str(),-1,nullptr,0);
        if(n>0&&OpenClipboard(a.hwnd)){
            HGLOBAL block=GlobalAlloc(GMEM_MOVEABLE,n*sizeof(wchar_t));
            if(block){
                if(auto p=GlobalLock(block)){
                    MultiByteToWideChar(CP_UTF8,0,s.c_str(),-1,(wchar_t*)p,n);GlobalUnlock(block);
                    EmptyClipboard();if(!SetClipboardData(CF_UNICODETEXT,block))GlobalFree(block);
                }else GlobalFree(block);
            }
            CloseClipboard();
        }
    };
    a.u.reveal=[](string s){
        std::thread([s=std::move(s)]{
            if(FAILED(CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED)))return;
            int n=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,s.data(),int(s.size()),nullptr,0);
            Path p(n,0);if(n>0)MultiByteToWideChar(CP_UTF8,0,s.data(),int(s.size()),p.data(),n);
            auto location=n?ILCreateFromPathW(p.c_str()):nullptr;
            if(location){SHOpenFolderAndSelectItems(location,0,nullptr,0);ILFree(location);}
            CoUninitialize();
        }).detach();
    };
    WNDCLASSW cls{};cls.hInstance=inst;cls.lpfnWndProc=dispatchLive;cls.lpszClassName=L"DiskEye";
    cls.hCursor=LoadCursorW(nullptr,IDC_ARROW);cls.hIcon=LoadIconW(inst,MAKEINTRESOURCEW(1));RegisterClassW(&cls);
    UINT dpi=GetDpiForSystem();RECT rect{0,0,MulDiv(960,dpi,96),MulDiv(660,dpi,96)};
    AdjustWindowRectExForDpi(&rect,WS_OVERLAPPEDWINDOW,FALSE,0,dpi);
    auto hwnd=CreateWindowW(cls.lpszClassName,L"DiskEye",WS_OVERLAPPEDWINDOW,
        CW_USEDEFAULT,CW_USEDEFAULT,rect.right-rect.left,rect.bottom-rect.top,nullptr,nullptr,inst,&a);
    if(!hwnd)return 3;
    if(!a.probe.enabled){
        a.u.dressed=[&]{dressWindow(a.hwnd);};
        a.u.systemDark=darkSystem();a.u.wear();
    }
    a.u.sizeDisks=[&]{a.measure();};
    a.drives();DragAcceptFiles(hwnd,TRUE);
    if(a.probe.enabled){
        if(argc>=4){if(Path(argv[3])==L"--cancel")a.probe.cancelTest=true;else a.probe.second=argv[3];}
        a.draw();a.probe.init();a.u.start(argv[2]);
    }else{
        if(argc>1)a.u.start(folder_menu::argument(argv[1]).c_str());
        // A slow profile folder does not hold the window: it opens with the usual frame.
        if(a.u.adoptPrefs(60)&&a.restorePlace()&&(show==SW_SHOWNORMAL||show==SW_SHOWDEFAULT))show=SW_SHOWMAXIMIZED;
        ShowWindow(hwnd,show);UpdateWindow(hwnd);SetTimer(hwnd,2,650,nullptr);
    }
    LocalFree(argv);SetTimer(hwnd,1,16,nullptr);
    MSG msg;
    while(GetMessageW(&msg,nullptr,0,0)>0){TranslateMessage(&msg);DispatchMessageW(&msg);}
    a.u.close();
    if(a.u.store)a.u.store->flush(1000);
    return 0;
}
