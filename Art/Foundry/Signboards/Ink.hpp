#pragma once
// Printed layers are charted in centimetres. A path is a closed polyline
// read from a Maya outline, in the local frame of its backing solid.
#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstdint>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>
namespace orra::sign {
using std::abs;
using std::min;
using std::max;
using std::sqrt;
using std::floor;
using std::sin;
using std::cos;
using std::vector;
using U=uint32_t;
struct Point { float x,y; };
struct RGB { float r,g,b; };
inline RGB operator+(RGB a,RGB b){return {a.r+b.r,a.g+b.g,a.b+b.b};}
inline RGB operator-(RGB a,RGB b){return {a.r-b.r,a.g-b.g,a.b-b.b};}
inline RGB operator*(RGB a,float v){return {a.r*v,a.g*v,a.b*v};}
inline RGB operator*(RGB a,RGB b){return {a.r*b.r,a.g*b.g,a.b*b.b};}
template<class T> inline T mix(T a,T b,float t){return a+(b-a)*t;}
inline float clip(float v){return max(0.f,min(v,1.f));}
inline float smooth(float t){return t*t*(3.f-2.f*t);}
inline float ease(float l,float r,float v){return smooth(clip((v-l)/(r-l)));}
inline U hash(U x){
    x ^=x>>16; x*=0x7feb352du;x^=x>>15;x*=0x846ca68bu;
    return x^(x>>16);
}
inline float grain(U seed){return float(hash(seed)>>8)*(1.f/16777216.f);}
inline float hash2(U seed,int x,int y){return grain(seed^((U(x)*0x159a55e5u)^(U(y)*0x931e887bu)));}
inline float field(U seed,float x,float y){
    const int ix=int(floor(x)),iy=int(floor(y));
    const float u=smooth(x-ix),v=smooth(y-iy);
    const float a=mix(hash2(seed,ix,iy),hash2(seed,ix+1,iy),u);
    const float b=mix(hash2(seed,ix,iy+1),hash2(seed,ix+1,iy+1),u);
    return mix(a,b,v);
}
inline float bed(U seed,float x,float y){
    const float q=.813f*x-.582f*y,r=.582f*x+.813f*y;
    return field(seed,x,y)*.536f + field(seed+904u,2.23f*q,2.23f*r)*.288f+
           field(seed^142113u,5.04f*x,5.04f*y)*.176f;
}
inline float small(float x){return x-floor(x);}
inline float line(float distance,float width){return 1.f-ease(.19f*width,width,abs(distance));}
inline float length(float x,float y){return sqrt(x*x+y*y);}
inline void require(bool value,const char* message){if(!value)throw std::runtime_error(message);}
struct Stroke { bool cut=false;vector<Point> line; };
struct Mask {
    int width=0,height=0;
    vector<uint8_t> values;
    vector<float> border;
    void registerMask(int w,int h,float wcm,float hcm,const vector<Stroke>& paths,float rangeCm) {
        if(paths.empty())return;
        width=w;height=h;
        const float scaleX=w/wcm,scaleY=h/hcm;
        const size_t size=size_t(w)*size_t(h);
        values.resize(size);
        // Intersect cross sections in the actual material chart. Collect
        // overdraw per stroke and subtract intentional, independent counters.
        struct Segment {float x,y,dx,stop;int rank;};
        vector<vector<Segment>> table(h);
        for(auto& p:paths){
            double area=0.;
            for(size_t i=0;i<p.line.size();i++){
                auto a=p.line[i],b=p.line[(i+1)%p.line.size()];
                area+=double(a.x)*b.y-double(a.y)*b.x;
            }
            require(std::isfinite(area)&&abs(area)>1.e-9,"Zero area ink");
            for(size_t i=0;i<p.line.size();i++){
                auto a=p.line[i],b=p.line[(i+1)%p.line.size()];
                const bool up=a.y<b.y;
                if(!up)std::swap(a,b);
                const float lo=(a.y+.5f*hcm)*scaleY,hi=(b.y+.5f*hcm)*scaleY;
                if(hi-lo<1.e-5f||hi<0.f||lo>=h)continue;
                const float x=(a.x+.5f*wcm)*scaleX;
                const int sign=(area>0. ? -1:1)*(up?1:-1);
                table[max(0,int(floor(lo)))].push_back({x,lo,(b.x-a.x)*scaleX/(hi-lo),hi,sign*(p.cut ? 65536 : 1)});
            }
        }
        vector<Segment> active;
        vector<std::pair<float,int>> events;
        vector<float> running(w+1);
        for(int y=0;y<h;++y){
            active.erase(std::remove_if(active.begin(),active.end(),[&](const Segment& s){return s.stop<=y;}),active.end());
            active.insert(active.end(),table[y].begin(),table[y].end());
            std::fill(running.begin(),running.end(),0.f);
            if(active.empty())continue;
            constexpr int bands=4;
            for(int j=0;j<bands;++j){
                float at=y+(j+.5f)/bands;
                events.clear();
                for(auto& s: active)if(at>=s.y&&at<s.stop)events.emplace_back(s.x+(at-s.y)*s.dx,s.rank);
                std::sort(events.begin(),events.end());
                int record=0;float start=0;
                for(auto [end,d]:events){
                    if(record>0 && record<65536){
                        float l=std::clamp(start,0.f,float(w)),r=std::clamp(end,0.f,float(w));
                        int i=int(l),k=int(r);
                        if(i==k)running[i]+=r-l;
                        else{
                            running[i]+=float(i+1)-l;
                            for(int m=i+1;m<k;m++)running[m]+=1.f;
                            running[k]+=r-k;
                        }
                    }
                    record+=d;start=end;
                }
                require(record==0,"Open sign contour");
            }
            for(int x=0;x<w;x++)values[size_t(y)*w+x]=uint8_t(std::round(255.f*clip(running[x]/bands)));
        }
        if(rangeCm<=0)return;
        border.assign(size,rangeCm);
        const float horizontal=wcm/w,vertical=hcm/h,diagonal=length(horizontal,vertical);
        for(int k=0;k<h;k++)for(int x=0;x<w;x++){
            const int j=k*w+x;
            bool a=values[j]>=128;
            if((x && a!=(values[j-1]>=128))||(k&&a!=(values[j-w]>=128))||
               (x+1<w&&a!=(values[j+1]>=128))||(k+1<h&&a!=(values[j+w]>=128))||
               (values[j]>0&&values[j]<255))border[j]=0.f;
        }
        for(int pass:{1,-1})for(int k=0;k<h;k++){
            const int y=pass==1?k:h-1-k;
            for(int i=0;i<w;i++){
                const int x=pass==1?i:w-1-i;
                int j=y*w+x;
                float d=border[j];
                if(i)d=min(d,border[j-pass]+horizontal);
                if(k){
                    d=min(d,border[j-pass*w]+vertical);
                    if(x>0)d=min(d,border[j-pass*w-1]+diagonal);
                    if(x+1<w)d=min(d,border[j-pass*w+1]+diagonal);
                }
                border[j]=d;
            }
        }
    }
    float coverage(int x,int y)const{
        if(!width)return 0;
        return values[size_t(y)*width+x]*(1.f/255.f);
    }
    float distance(int x,int y,float fallback=1.f)const {
        return border.empty()?fallback:border[size_t(y)*width+x];
    }
};
enum Pass{Former,CastShadow,Lining,GroundInk,Decoration,NumberOfPasses};
enum class Support:int {Planed,Sawn,Slate,CastIron,Copper,Brass,Enamel,Glass,Paper,Oak,Freestone,Porcelain};
struct Fixing {float x,y,radius;int metal;};
struct Leaf {
    float left,bottom,right,top;
    U key;
    int grain,quarters;
    vector<Point> lower,upper;
    static float edge(const vector<Point>& p,float x,float base){
        if(p.empty())return base;
        if(x<p.front().x)return p.front().y;
        for(size_t n=1;n<p.size();n++){
            if(p[n].x>=x)return mix(p[n-1].y,p[n].y,(x-p[n-1].x)/max(.0001f,p[n].x-p[n-1].x));
        }
        return p.back().y;
    }
    float gap(float x,float y)const{
        return min(min(y-edge(lower,x,bottom),edge(upper,x,top)-y),min(x-left,right-x));
    }
};
struct Finish {
    U seed;
    float weather,handling,smoke,tool,maintenance,wetting;
    float faceUp;
    int support,ink,alloy;
    bool relettered;
    RGB base,under,shade,keyline,legend,ornament;
};
struct Study {
    int w,h;float width,height;
    vector<Leaf> pieces;
    vector<Fixing> iron;
    std::array<Mask,NumberOfPasses> masks;
    Finish finish{};
};
} // namespace orra::sign
