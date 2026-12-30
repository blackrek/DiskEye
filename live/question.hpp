#pragma once
// A question of the program: before a deletion or before asking for administrator rights.
// The system window for this looks out of place and has its buttons in the language of the system,
// so on Windows the question has a window of its own with the colours and the language of the program.
#include "ui.hpp"
namespace live {
// Breaks a text into lines, after the character `at` where possible. A longer piece is cut between any two letters.
template<class Surface>std::vector<string> wrapped(Surface& s,string text,int size,double width,char at){
    std::vector<string> lines;
    while(!text.empty()){
        size_t fit=0,good=0;
        for(size_t i=1;i<=text.size();++i){
            if(i<text.size()&&(text[i]&0xC0)==0x80)continue;
            if(fit&&UI::extent(s,text.substr(0,i),size)>width)break;
            fit=i;
            if(i==text.size()||text[i-1]==at)good=i;
        }
        size_t cut=good?good:fit;
        lines.push_back(text.substr(0,cut));
        text.erase(0,cut);
    }
    return lines;
}
struct Question {
    enum Answer {None=-1,Cancel=0,Agree=1};
    // `object` is what the question is about, usually a full path. `warning` stands last, in red.
    string title,object,warning,action;
    std::vector<string> facts;
    bool danger=false;
    // The answer of the Enter key, the button under the pointer and the pressed one.
    int chosen=Cancel,hover=None,down=None;
    double w=0,h=0;
    demo::Rect buttons[2]{};
    struct Line{string text;double y;int size,color;bool bold;};
    std::vector<Line> lines;

    static Question deletion(const FileAction& job){
        Question q;
        q.title=job.permanent?T.ask_erase:T.ask_trash;q.action=job.permanent?T.button_erase:T.button_trash;
        q.danger=job.permanent;
        q.tell(job.explanation());
        q.object=std::move(q.facts.front());q.facts.erase(q.facts.begin());
        if(job.permanent){q.warning=std::move(q.facts.back());q.facts.pop_back();}
        return q;
    }
    static Question rights(const string& scope){
        Question q;
        q.title=T.ask_admin_title;q.action=T.as_admin;
        q.tell(scope+"\n"+T.ask_admin);
        q.object=std::move(q.facts.front());q.facts.erase(q.facts.begin());
        return q;
    }
    // Every line of the text that is not empty becomes a fact.
    void tell(const string& text){
        for(size_t from=0;from<=text.size();){
            auto to=std::min(text.find('\n',from),text.size());
            if(to>from)facts.push_back(text.substr(from,to-from));
            from=to+1;
        }
    }
    static constexpr double side=24,strip=64,tall=34;
    template<class Surface>void arrange(Surface& s){
        auto wide=[&](const string& v){return std::max(96.,UI::extent(s,v,13)+32);};
        double yes=wide(action),no=wide(T.cancel);
        w=std::max(460.,yes+no+10+side*2);
        double room=w-side*2,y=20;
        lines.clear();
        auto add=[&](const string& text,int size,double step,int color,bool bold,char at){
            for(auto& part:wrapped(s,text,size,room,at)){lines.push_back({part,y,size,color,bold});y+=step;}
        };
        add(title,18,28,ink,true,' ');y+=6;
        // The end of a long path matters as much as its beginning: the middle is left out.
        add(shorten(object,260),13,20,ink,true,char(reader::sep));y+=10;
        for(auto& fact:facts)add(fact,13,21,ink,false,' ');
        if(!warning.empty()){y+=8;add(warning,13,21,red,true,' ');}
        h=y+18+strip;
        double top=h-strip+(strip-tall)*.5;
        buttons[Cancel]={w-side-no,top,no,tall};
        buttons[Agree]={w-side-no-10-yes,top,yes,tall};
    }
    template<class Surface>void paint(Surface& s,bool framed)const{
        // At a scale of 125 or 150 percent the window is a part of a pixel larger than the picture.
        s.box({0,0,w+1,h+1},paper);
        for(auto& l:lines)s.text(l.text,demo::Rect{side,l.y,w-side*2+4,double(l.size)+8},l.size,l.color,l.bold,0);
        s.box({0,h-strip,w+1,strip+1},pane);s.box({0,h-strip,w+1,1},rule);
        if(framed)for(auto r:{demo::Rect{0,0,w+1,1},demo::Rect{0,h-1,w+1,2},demo::Rect{0,0,1,h},demo::Rect{w-1,0,2,h}})s.box(r,edge);
        for(int i:{Agree,Cancel}){
            auto b=buttons[i];
            auto ring=[&](double by,double radius,int color){UI::rounded(s,{b.x-by,b.y-by,b.w+by*2,b.h+by*2},radius,color);};
            // The button that Enter presses has a ring.
            if(chosen==i){ring(4,11,blue);ring(2,9,pane);}
            bool hot=hover==i;
            if(i==Agree)ring(0,7,danger?hot?deepDanger:demo::danger:hot?deepSolid:solid);
            else{ring(0,7,hot?blue:edge);ring(-1,6,hot?selected:paper);}
            s.text(i==Agree?action:string(T.cancel),b,13,i==Agree?white:int(ink),true,1);
        }
    }
    int hit(double x,double y)const{
        for(int i:{Cancel,Agree}){auto& b=buttons[i];if(x>=b.x&&x<b.x+b.w&&y>=b.y&&y<b.y+b.h)return i;}
        return None;
    }
};
}
