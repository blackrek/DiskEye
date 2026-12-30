#include "labels.hpp"
#include <cassert>
#include <cstdio>
int main(){
    using live::LabelArea;
    constexpr double tau=LabelArea::pi*2;
    for(auto a:{LabelArea{90,171,3.01,6.21},LabelArea{172,253,.04,3.33}}){
        auto box=a.layout(70,17,false);
        assert(box&&std::abs(box->angle)<=tau/8);
        assert(std::abs(std::atan2(box->x,-box->y)+((box->x<0)?tau:0)-(a.begin+a.end)*.5)<tau/12);
    }
    int draws=0,cases=0,marks=0,radial=0;
    // The mark lies inside the sector and does not touch the name.
    auto clear=[&](const LabelArea& area,const live::LabelBox* name){
        auto p=area.mark(9.5,name);
        if(!p)return false;
        ++marks;
        for(int i=0;i<24;++i){
            double x=p->x+9.5*std::cos(tau*i/24),y=p->y+9.5*std::sin(tau*i/24);
            double t=std::atan2(x,-y);if(t<area.begin-1e-9)t+=tau;
            assert(t>area.begin&&t<area.end&&std::hypot(x,y)>area.ri&&std::hypot(x,y)<area.ro);
            assert(!name||name->distance({x,y})>2.9);
        }
        return true;
    };
    for(double radius:{146.,180.,232.,340.,512.}){
        double inner=std::clamp(radius*.325,58.,90.);
        double step=(radius-inner)/4;
        for(int i=0;i!=4;i++)for(int start=0;start<50;++start)
            for(double span:{.001,.01,.035,.06,.10,.17,.35,.59,.84,1.})
                for(double width:{8.,28.,43.,66.,93.,132.,280.,1300.}){
                    double a=start/50.*tau,b=std::min(a+span*tau,tau);
                    double ri=inner+i*step;
                    LabelArea area{ri,ri+step-1,a,b};
                    auto box=area.layout(width,17,false);
                    // Along the radius only what has no other place, and never upside down.
                    bool along=false;
                    if(!box){
                        area.radial=true;
                        box=area.layout(width,17,false);
                        along=bool(box);radial+=along;
                        if(!box)box=area.layout(width,17,true);
                        along|=box&&std::abs(box->angle)>tau/8;
                    }
                    ++cases;
                    if(b-a<tau*.99)clear(area,box?&*box:nullptr);
                    if(!box)continue;
                    ++draws;
                    assert(std::abs(box->angle)<=(along?tau/4+1e-9:tau/8));
                    for(int j=-4;j<=4;j++)for(int k=-2;k<=2;k++){
                        double u=j*box->width/8,v=k*box->height/4;
                        double x=box->x+u*std::cos(box->angle)-v*std::sin(box->angle);
                        double y=box->y+u*std::sin(box->angle)+v*std::cos(box->angle);
                        double t=std::atan2(x,-y);if(t<0)t+=tau;
                        assert(t>a&&t<b);
                        assert(std::hypot(x,y)>ri&&std::hypot(x,y)<area.ro);
                    }
                }
    }
    assert(draws>10000&&draws<cases);
    assert((LabelArea{75,113,2,5}.layout(54,17,false)->angle==0));
    assert((!LabelArea{75,113,1,1.05}.layout(120,17,true)));
    // In a wide ring a short name and the mark stand together wherever the name fits, and it fits nearly everywhere.
    int named=0,places=0;
    for(double width:{48.,62.})for(double at=0;at<tau*.87;at+=.05){
        LabelArea wide{92,163,at,at+tau*.13};
        auto name=wide.layout(width,17,false);
        ++places;
        if(name){++named;assert(clear(wide,&*name));}
    }
    assert(named>places*.95);
    assert(marks>10000&&radial>100);
    // A sector narrower than a name is long still shows it, whichever way it points.
    for(double at=0;at<tau*.92;at+=.05){
        LabelArea narrow{89,159,at,at+tau*.074};
        narrow.radial=true;
        assert(narrow.layout(56,17,false));
    }
    std::printf("%d cases, %d labels (%d along the radius) and %d marks inside their sectors\n",cases,draws,radial,marks);
}
