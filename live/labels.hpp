#pragma once
#include <cmath>
#include <algorithm>
#include <optional>

namespace live {
struct Spot {double x,y;};
struct LabelBox {
    double x,y,angle,width,height;
    // How far a point is from the box. Inside it is zero.
    double distance(Spot p)const{
        double dx=p.x-x,dy=p.y-y,c=std::cos(angle),s=std::sin(angle);
        return std::hypot(std::max(std::abs(dx*c+dy*s)-width*.5,0.),std::max(std::abs(dy*c-dx*s)-height*.5,0.));
    }
};
struct LabelArea {
    double ri,ro,begin,end;
    bool radial=false; // A name that fits in no other way may run along the radius.
    static constexpr double pi=3.141592653589793;
    // Work in the local radial/tangential frame. The entire padded box must
    // clear both circles and both edges, even after hover warps the angles.
    std::optional<LabelBox> place(double w,double h)const{
        // No diagonal of the box can exceed the longest chord that clears the hub.
        double span=(ro+ri)*(ro-ri-3);
        if((w+6)*(w+6)+(h+4)*(h+4)>4*span)return {};
        double mid=(begin+end)*.5;
        auto fit=[&](double t,double angle)->std::optional<LabelBox>{
            double c=std::abs(std::cos(t-angle)),s=std::abs(std::sin(t-angle));
            double u=(w*.5+3)*c+(h*.5+2)*s;
            double v=(w*.5+3)*s+(h*.5+2)*c;
            double outer=ro-1.5;
            if(outer<=u)return {};
            double lower=ri+1.5+v,upper=std::sqrt(outer*outer-u*u)-v;
            if(upper<lower)return {};
            double r=(lower+upper)*.5;
            double half=std::atan2(u,r-v);
            if(t-half<begin||t+half>end)return {};
            return LabelBox{std::sin(t)*r,-std::cos(t)*r,angle,w,h};
        };
        if(auto b=fit(mid,0))return b;
        // Prefer a horizontal baseline at the top or bottom of broad sectors.
        double axis=std::round(mid/pi)*pi;
        if(std::abs(mid-axis)<=(end-begin)*.4)
            if(auto b=fit(axis,0))return b;
        // Keep the baseline readable near three and nine o'clock. A small
        // shift along a wide sector costs less than turning the text upright.
        constexpr double deg=pi/180;
        double tangent=std::remainder(mid,pi);
        double sign=tangent<0?-1.:1.;
        // Choose a consistent slope when a growing sector crosses the side.
        if(std::abs(tangent)>=78*deg)sign=mid<pi?-1.:1.;
        double travel=std::min(45*deg,(end-begin)*.4);
        // First try shallow slopes in a narrow band around the midpoint.
        // Only let long labels travel farther if no central placement fits.
        for(int first:{0,20}){
            if(first*deg>travel)break;
            for(double tilt:{15.,30.,37.5,45.}){
                for(int shift=first;shift<=(first?45:15)&&shift*deg<=travel;shift+=5){
                    for(double slope:{sign,-sign}){
                        if(slope!=sign&&std::abs(tangent)<78*deg)break;
                        double t=mid-slope*shift*deg;
                        double angle=std::min(tilt*deg,std::abs(std::remainder(t,pi)));
                        if(auto b=fit(t,slope*angle))return b;
                    }
                }
                if(tilt*deg>=std::abs(tangent)&&std::abs(tangent)<78*deg)break;
            }
        }
        if(!radial)return {};
        // A narrow sector of a wide ring has room along the radius only. The least turn that fits is taken.
        double turned=std::remainder(mid-pi*.5,pi);
        for(double tilt=15*deg;tilt<std::abs(turned);tilt+=15*deg)
            if(auto b=fit(mid,std::copysign(tilt,turned)))return b;
        return fit(mid,turned);
    }
    // A place for a round mark beside the name, clear of the edges of the sector and of the name.
    // The nearest to the start of the sector is taken: in the middle of the ring first, then at its outer and inner side.
    std::optional<Spot> mark(double radius,const LabelBox* name)const{
        if(ro-ri<radius*2)return {};
        double mid=(ri+ro)*.5,inset=std::min(radius+5.5,(ro-ri)*.5);
        for(double along=0;;along+=4){
            bool inside=false;
            for(double r:{mid,ro-inset,ri+inset}){
                double side=std::asin(std::min(1.,(radius+4)/r)),t=begin+side+along/mid;
                if(t+side>end)continue;
                inside=true;
                Spot p{std::sin(t)*r,-std::cos(t)*r};
                if(!name||name->distance(p)>=radius+3)return p;
            }
            if(!inside)return {};
        }
    }
    std::optional<LabelBox> layout(double width,double height,bool trim)const{
        double w=std::ceil(width)+2,h=std::ceil(height)+1;
        if(!trim)return place(w,h);
        // Suppress indistinguishable fragments. The native layout engine
        // chooses the last complete text cluster before the ellipsis.
        double lo=49,hi=std::min(w,ro*2);
        if(hi<=lo)return {};
        auto best=place(lo,h);
        if(!best)return {};
        while(hi-lo>1){
            double test=std::floor((lo+hi)*.5);
            if(auto box=place(test,h)){best=box;lo=test;}else hi=test;
        }
        return best;
    }
};
}
