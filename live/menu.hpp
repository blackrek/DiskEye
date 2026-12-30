#pragma once
// A menu of the program: the commands for a folder or a file, and the choices of a setting.
// Windows shows it in a window of its own, with the colours of the program. A Mac shows the menus of the system.
#include "ui.hpp"
namespace live {
struct Menu {
    // The signs are letters of Segoe MDL2 Assets, a font of Windows 10 and 11.
    enum Sign {Plain=0,Tick=0xE73E,Pie=0xEB05,Info=0xE946,Folder=0xED25,Copy=0xE8C8,Bin=0xE74D,Cross=0xE711};
    // A row without a label is a line between two groups.
    struct Row{int id;string label;int sign;Tint color;bool enabled;double y=0;};
    std::vector<Row> rows;
    int chosen=-1;
    double w=0,h=0,step=0;

    static Menu commands(const Target& t,bool open){
        Menu m;
        bool folder=t.item.kind==1;
        m.rows.push_back({Inspect,folder?T.menu_open:T.menu_details,folder?Pie:Info,blue,!open});
        if(!t.item.label.empty()){
            m.rows.push_back({ShowInFolder,T.menu_show,Folder,amber,true});
            m.rows.push_back({CopyName,T.menu_copy,Copy,violet,true});
            m.rows.push_back({0,"",Plain,rule,false});
            m.rows.push_back({Trash,T.menu_trash,Bin,muted,t.writable});
            m.rows.push_back({Erase,T.menu_erase,Cross,red,t.writable});
        }
        return m;
    }
    // The answer is the place in the list.
    static Menu choices(const std::vector<string>& items,int current){
        Menu m;m.chosen=current;
        for(auto& item:items){int i=int(m.rows.size());m.rows.push_back({i,item,i==current?Tick:Plain,blue,true});}
        return m;
    }
    static constexpr double pad=5,gap=9;
    // A long list gets lower rows, so that it is not higher than `most`.
    template<class Surface>void arrange(Surface& s,double most){
        double widest=0,lines=0,gaps=0;
        bool signs=false;
        for(auto& r:rows){
            if(r.label.empty()){++gaps;continue;}
            ++lines;widest=std::max(widest,UI::extent(s,r.label,13));signs|=r.sign!=Plain;
        }
        left=signs?42:16;
        w=std::max(150.,left+widest+22);
        step=std::clamp((most-pad*2-gaps*gap)/std::max(1.,lines),18.,30.);
        double y=pad;
        for(auto& r:rows){r.y=y;y+=r.label.empty()?gap:step;}
        h=std::ceil(y+pad);
    }
    template<class Surface>void paint(Surface& s,bool framed)const{
        // At a scale of 125 or 150 percent the window is a part of a pixel larger than the picture.
        s.box({0,0,w+1,h+1},framed?edge:paper);
        if(framed)s.box({1,1,w-2,h-2},paper);
        for(int i=0;i<int(rows.size());++i){
            auto& r=rows[i];
            if(r.label.empty()){s.box({pad+6,r.y+gap*.5-.5,w-pad*2-12,1},rule);continue;}
            if(i==chosen&&r.enabled)UI::rounded(s,{pad,r.y,w-pad*2,step},5,selected);
            if(r.sign!=Plain)s.sign(wchar_t(r.sign),{pad+4,r.y,30,step},15,r.enabled?r.color:faint);
            s.text(r.label,demo::Rect{left,r.y,w-left-pad,step},13,r.enabled?ink:faint,false,0);
        }
    }
    int hit(double x,double y)const{
        if(x>=0&&x<w)for(int i=0;i<int(rows.size());++i)if(rows[i].enabled&&y>=rows[i].y&&y<rows[i].y+step)return i;
        return -1;
    }
    // The arrow keys pass over the rows that cannot be chosen, and go round.
    void move(int way){
        int n=int(rows.size()),at=chosen<0?(way>0?-1:n):chosen;
        for(int i=0;i<n;++i){at=(at+way+n)%n;if(rows[at].enabled){chosen=at;return;}}
    }
private:
    double left=0;
};
}
