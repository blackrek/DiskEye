#pragma once
// The small windows of the program on Windows: a question and a menu. Included by win.cpp after the main surface.
#include "menu.hpp"
#include "question.hpp"
// What both of them share. The picture is drawn anew with every paint: it is small and changes with the pointer.
struct Popup {
    Canvas canvas;HWND hwnd{},owner{};UINT dpi=96;bool done=false,tracking=false,framed=true;
    // The answering part is gone by now, so the window lets go of it before it closes.
    virtual ~Popup(){if(hwnd){SetWindowLongPtrW(hwnd,GWLP_USERDATA,0);DestroyWindow(hwnd);}}
    virtual void picture()=0;
    virtual LRESULT handle(UINT msg,WPARAM wp,LPARAM lp)=0;
    int px(double v)const{return int(std::ceil(v*dpi/96));}
    double x(LPARAM lp)const{return GET_X_LPARAM(lp)*96./dpi;}
    double y(LPARAM lp)const{return GET_Y_LPARAM(lp)*96./dpi;}
    void redraw(){InvalidateRect(hwnd,nullptr,FALSE);}
    void watchPointer(){
        if(tracking)return;
        TRACKMOUSEEVENT t{sizeof(t),TME_LEAVE,hwnd,0};tracking=TrackMouseEvent(&t);
    }
    void paint(){
        PAINTSTRUCT p;auto dc=BeginPaint(hwnd,&p);
        RECT r;GetClientRect(hwnd,&r);
        if(r.right>0&&r.bottom>0){
            canvas.prepare(r.right,r.bottom,dpi);picture();
            if(canvas.finish())BitBlt(dc,0,0,r.right,r.bottom,canvas.dc,0,0,SRCCOPY);else redraw();
        }
        EndPaint(hwnd,&p);
    }
    static LRESULT CALLBACK dispatch(HWND hwnd,UINT msg,WPARAM wp,LPARAM lp){
        if(msg==WM_NCCREATE)SetWindowLongPtrW(hwnd,GWLP_USERDATA,(LONG_PTR)((CREATESTRUCTW*)lp)->lpCreateParams);
        auto self=(Popup*)GetWindowLongPtrW(hwnd,GWLP_USERDATA);
        if(!self||!self->hwnd)return DefWindowProcW(hwnd,msg,wp,lp);
        if(msg==WM_ERASEBKGND)return 1;
        if(msg==WM_PAINT){self->paint();return 0;}
        if(msg==WM_NCDESTROY){self->hwnd=nullptr;self->done=true;}
        return self->handle(msg,wp,lp);
    }
    bool create(const wchar_t* name,UINT look,DWORD style,DWORD exStyle,RECT at){
        WNDCLASSW cls{};cls.style=look;cls.hInstance=GetModuleHandleW(nullptr);cls.lpfnWndProc=dispatch;cls.lpszClassName=name;
        cls.hCursor=LoadCursorW(nullptr,IDC_ARROW);RegisterClassW(&cls);
        hwnd=CreateWindowExW(exStyle,name,L"DiskEye",style,at.left,at.top,at.right-at.left,at.bottom-at.top,owner,nullptr,cls.hInstance,this);
        return hwnd!=nullptr;
    }
    // Windows 11 rounds the corners and draws the frame. Windows 10 refuses both, there the frame is a part of the picture.
    void dress(DWM_WINDOW_CORNER_PREFERENCE corner){
        const COLORREF line=RGB(edge>>16,edge>>8&255,edge&255);
        framed=FAILED(DwmSetWindowAttribute(hwnd,DWMWA_WINDOW_CORNER_PREFERENCE,&corner,sizeof(corner)))||
            FAILED(DwmSetWindowAttribute(hwnd,DWMWA_BORDER_COLOR,&line,sizeof(line)));
    }
    static RECT screenOf(POINT p){
        MONITORINFO screen{sizeof(screen)};GetMonitorInfoW(MonitorFromPoint(p,MONITOR_DEFAULTTONEAREST),&screen);
        return screen.rcWork;
    }
    // Runs until there is an answer. The program goes on with its own work meanwhile. `taken` keeps a message from the windows.
    template<class Taken>void loop(Taken taken){
        MSG msg;
        while(!done){
            int got=GetMessageW(&msg,nullptr,0,0);
            if(got<=0){if(!got)PostQuitMessage(int(msg.wParam));break;}
            if(taken(msg))continue;
            TranslateMessage(&msg);DispatchMessageW(&msg);
        }
    }
};
struct Asker final:Popup {
    Question q;bool yes=false;
    void answer(bool agreed){yes=agreed;done=true;}
    void picture()override{q.paint(canvas,framed);}
    void point(int button){if(q.hover!=button){q.hover=button;redraw();}}
    LRESULT handle(UINT msg,WPARAM wp,LPARAM lp)override{
        switch(msg){
        case WM_CLOSE:answer(false);return 0;
        // The window has no title bar: it is moved by any place but its buttons.
        case WM_NCHITTEST:{
            POINT p{GET_X_LPARAM(lp),GET_Y_LPARAM(lp)};ScreenToClient(hwnd,&p);
            return q.hit(p.x*96./dpi,p.y*96./dpi)==Question::None?HTCAPTION:HTCLIENT;}
        case WM_MOUSEMOVE:watchPointer();point(q.hit(x(lp),y(lp)));return 0;
        case WM_MOUSELEAVE:tracking=false;point(Question::None);return 0;
        case WM_LBUTTONDOWN:q.down=q.hit(x(lp),y(lp));return 0;
        case WM_LBUTTONUP:{
            int pressed=q.down;q.down=Question::None;
            if(pressed!=Question::None&&pressed==q.hit(x(lp),y(lp)))answer(pressed==Question::Agree);
            return 0;}
        case WM_KEYDOWN:
            // A key that is held since before the question does not answer it.
            if(wp==VK_ESCAPE)answer(false);
            else if((wp==VK_RETURN||wp==VK_SPACE)&&!(lp&1<<30))answer(q.chosen==Question::Agree);
            else if(wp==VK_TAB||wp==VK_LEFT||wp==VK_RIGHT){q.chosen=q.chosen==Question::Agree?Question::Cancel:Question::Agree;redraw();}
            return 0;
        case WM_DPICHANGED:{
            dpi=HIWORD(wp);auto r=(RECT*)lp;
            SetWindowPos(hwnd,nullptr,r->left,r->top,px(q.w),px(q.h),SWP_NOZORDER|SWP_NOACTIVATE);redraw();return 0;}
        }
        return DefWindowProcW(hwnd,msg,wp,lp);
    }
    // In the middle of the main window, but whole on its screen.
    bool open(HWND over,Question question){
        owner=over;q=std::move(question);dpi=GetDpiForWindow(owner);
        canvas.init();q.arrange(canvas);
        const int width=px(q.w),height=px(q.h);RECT o;GetWindowRect(owner,&o);
        auto work=screenOf({(o.left+o.right)/2,(o.top+o.bottom)/2});
        int left=std::clamp<int>((o.left+o.right-width)/2,work.left,std::max<int>(work.left,work.right-width));
        int top=std::clamp<int>((o.top+o.bottom-height)/2,work.top,std::max<int>(work.top,work.bottom-height));
        if(!create(L"DiskEyeQuestion",CS_DROPSHADOW,WS_POPUP,0,{left,top,left+width,top+height}))return false;
        dress(DWMWCP_ROUND);return true;
    }
    static bool ask(HWND over,Question question){
        Asker a;
        if(!a.open(over,std::move(question)))return false;
        EnableWindow(over,FALSE);ShowWindow(a.hwnd,SW_SHOW);SetFocus(a.hwnd);
        a.loop([](const MSG&){return false;});
        // The main window gets the focus back only when it is enabled before this one goes.
        EnableWindow(over,TRUE);
        return a.yes;
    }
};
// The menu does not take the focus: the main window stays active, and the keys are taken on their way to it.
struct Picker final:Popup {
    Menu m;int got=-1;bool down=false;
    void picture()override{m.paint(canvas,framed);}
    void point(int row){if(m.chosen!=row){m.chosen=row;redraw();}}
    void take(int row){if(row>=0&&m.rows[row].enabled){got=m.rows[row].id;done=true;}}
    void key(WPARAM wp){
        if(wp==VK_ESCAPE)done=true;
        else if(wp==VK_RETURN||wp==VK_SPACE)take(m.chosen);
        else if(wp==VK_UP||wp==VK_DOWN){m.move(wp==VK_UP?-1:1);redraw();}
        else if(wp==VK_HOME||wp==VK_END){m.chosen=-1;m.move(wp==VK_END?-1:1);redraw();}
    }
    LRESULT handle(UINT msg,WPARAM wp,LPARAM lp)override{
        int row=m.hit(x(lp),y(lp));
        switch(msg){
        case WM_MOUSEACTIVATE:return MA_NOACTIVATE;
        case WM_MOUSEMOVE:SetCursor(LoadCursorW(nullptr,IDC_ARROW));point(row);return 0;
        case WM_LBUTTONDOWN:case WM_RBUTTONDOWN:{
            POINT p{GET_X_LPARAM(lp),GET_Y_LPARAM(lp)};RECT r;GetClientRect(hwnd,&r);
            down=PtInRect(&r,p);
            if(down)return 0;
            // A press outside closes the menu. The right button opens the menu of what is under it at once.
            done=true;
            if(msg==WM_RBUTTONDOWN){
                MapWindowPoints(hwnd,owner,&p,1);GetClientRect(owner,&r);
                if(PtInRect(&r,p))PostMessageW(owner,msg,wp,MAKELPARAM(p.x,p.y));
            }
            return 0;}
        case WM_LBUTTONUP:case WM_RBUTTONUP:if(down)take(row);down=false;return 0;
        case WM_CAPTURECHANGED:done=true;return 0;
        // Another program came to the front.
        case WM_TIMER:{auto front=GetForegroundWindow();if(front&&front!=owner)done=true;return 0;}
        }
        return DefWindowProcW(hwnd,msg,wp,lp);
    }
    // Opens to the right and down of the point, or to the other side where there is no room.
    bool open(HWND over,Menu menu,POINT p){
        owner=over;m=std::move(menu);dpi=GetDpiForWindow(owner);
        auto work=screenOf(p);
        canvas.init();m.arrange(canvas,(work.bottom-work.top)*96./dpi);
        int width=px(m.w),height=px(m.h);
        int left=std::max<int>(work.left,p.x+width>work.right?p.x-width:p.x);
        int top=std::max<int>(work.top,p.y+height>work.bottom?p.y-height:p.y);
        if(!create(L"DiskEyeMenu",CS_DROPSHADOW,WS_POPUP,WS_EX_TOOLWINDOW|WS_EX_TOPMOST|WS_EX_NOACTIVATE,{left,top,left+width,top+height}))return false;
        dress(DWMWCP_ROUNDSMALL);
        return true;
    }
    // The id of the chosen row, or -1.
    static int ask(HWND over,Menu menu,POINT p){
        Picker a;
        if(!a.open(over,std::move(menu),p))return -1;
        ShowWindow(a.hwnd,SW_SHOWNOACTIVATE);SetCapture(a.hwnd);SetTimer(a.hwnd,1,100,nullptr);
        a.loop([&](const MSG& msg){
            if(msg.message==WM_KEYDOWN)a.key(msg.wParam);
            else if(msg.message==WM_SYSKEYDOWN)a.done=true;
            return (msg.message>=WM_KEYFIRST&&msg.message<=WM_KEYLAST)||msg.message==WM_MOUSEWHEEL||msg.message==WM_MOUSEHWHEEL;
        });
        if(GetCapture()==a.hwnd)ReleaseCapture();
        return a.got;
    }
};
