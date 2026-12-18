#pragma once

// A diagnostic on actual submitted triangles. A positive maximum is the
// translation required to put all of A on the +Y side of B along every line
// parallel to Y. It is not a tissue depth or a proposed animation correction.
#include "tests/FacingTest.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <stdexcept>
#include <vector>

namespace orra::profileStudy {
using Face = facingTest::Triangle;
using Stream = SurfaceProbe::Sample;
struct FaceId {
    unsigned at, label, layer;
};

struct Bounds {
    V3 lo{}, hi{};
    bool sharesXZ(const Bounds& other) const {
        return hi.x>=other.lo.x && hi.z>=other.lo.z && lo.x<=other.hi.x && lo.z<=other.hi.z;
    }
    bool nearY(const Bounds& other,double shift) const {
        return double(hi.y)+shift>=other.lo.y && double(lo.y)+shift<=other.hi.y;
    }
    double distance(const Bounds& other) const {return double(other.hi.y)-lo.y;}
};
struct Corner {
    double x,y,z;
    explicit Corner(V3 v):x(v.x),y(v.y),z(v.z){}
    Corner(double a=0.,double b=0.,double c=0.):x(a),y(b),z(c){}
    Corner operator+(Corner b)const{return {x+b.x,y+b.y,z+b.z};}
    Corner operator-(Corner b)const{return {x-b.x,y-b.y,z-b.z};}
    Corner operator*(double a)const{return {x*a,y*a,z*a};}
    double wedge(Corner b)const{return x*b.z-z*b.x;}
};
struct Gap {
    double out=-1.e9;
    Corner from{},to{};
    FaceId moving{},occupied{};
    unsigned cuts=0, under=0, over=0;
    void point(Corner a,Corner b,FaceId t,FaceId p) {
        if(b.y-a.y<=out)return;
        from=a;to=b;moving=t;occupied=p;out=b.y-a.y;
    }
    // The difference between two ordinary triangles is affine on their
    // projected intersection. Its extrema occur at a projected vertex, or
    // at the intersection of two edges. Retain the two material points.
    void compare(const Face& tool,const Face& panel,FaceId t,FaceId p){
        const Corner a[]={Corner(tool.p[0]),Corner(tool.p[1]),Corner(tool.p[2])};
        const Corner b[]={Corner(panel.p[0]),Corner(panel.p[1]),Corner(panel.p[2])};
        auto inset=[&](const Corner* q,const Corner* w,bool swap){
            auto edge=w[1]-w[0],side=w[2]-w[0];
            auto area=edge.wedge(side);
            if(area==0.)return;
            for(int i=0;i<3;++i){
                auto ab=q[i]-w[0];
                const double u=ab.wedge(side)/area,v=edge.wedge(ab)/area;
                if(u<0||v<0||u+v>1.)continue;
                const auto site=w[0]+edge*u+side*v;
                if(swap)point(site,q[i],t,p);else point(q[i],site,t,p);
            }
        };
        inset(a,b,false);inset(b,a,true);
        for(unsigned i=0;i<3;++i){
            const auto u=a[(i+1)%3]-a[i];
            for(unsigned j=0;j<3;++j){
                const auto v=b[(j+1)%3]-b[j];
                const double area=u.wedge(v);
                if(area==0.)continue;
                const auto ab=b[j]-a[i];
                const double f=ab.wedge(v)/area,g=ab.wedge(u)/area;
                if(f>=0.&&g>=0.&&f<=1.&&g<=1.)point(a[i]+u*f,b[j]+v*g,t,p);
            }
        }
    }
};

struct Branch : Bounds {
    unsigned start=0,end=0,left=0,right=0;
};
class Pieces {
public:
    std::vector<FaceId> ids;
    std::vector<Branch> nodes;
    std::vector<Face> faces;
    unsigned divide(const Mesh& mesh,unsigned first,unsigned end){
        unsigned k=unsigned(nodes.size());
        nodes.emplace_back();
        nodes[k].start=first;nodes[k].end=end;
        if(end-first<=5)return k;
        auto centre=[&](FaceId id)->V3{
            const auto* j=mesh.indices.data()+id.at;
            const auto& v=mesh.vertices;
            return v[j[0]].p.xyz+v[j[1]].p.xyz+v[j[2]].p.xyz;
        };
        V3 lo=centre(ids[first]),hi=lo;
        for(unsigned i=first+1;i<end;++i){
            auto p=centre(ids[i]);lo=simd_min(lo,p);hi=simd_max(hi,p);
        }
        const auto size=hi-lo;
        unsigned axis=size.x>size.z?0u:2u;
        if(size.y>size[axis])axis=1;
        unsigned mid=first+(end-first)/2;
        std::nth_element(ids.begin()+first,ids.begin()+mid,ids.begin()+end,[&](FaceId a,FaceId b){
            const V3 x=centre(a),y=centre(b);
            return x[axis]<y[axis] || (x[axis]==y[axis]&&a.at<b.at);
        });
        const auto left=divide(mesh,first,mid),right=divide(mesh,mid,end);
        nodes[k].left=left;nodes[k].right=right;
        return k;
    }
    void prepare(const Mesh& mesh){
        if(ids.empty())throw std::runtime_error("empty measurement shell");
        faces.reserve(ids.size());
        divide(mesh,0,unsigned(ids.size()));
    }
    void fit(const Mesh& m,const Stream* v){
        faces.clear();
        for(auto t:ids){
            const auto* j=m.indices.data()+t.at;
            faces.emplace_back(v[j[0]].pos.xyz,v[j[1]].pos.xyz,v[j[2]].pos.xyz);
        }
        for(auto n=nodes.rbegin();n!=nodes.rend();++n){
            if(n->left){
                n->hi=simd_max(nodes[n->left].hi,nodes[n->right].hi);
                n->lo=simd_min(nodes[n->left].lo,nodes[n->right].lo);
            }else{
                n->lo=faces[n->start].lo;n->hi=faces[n->start].hi;
                for(unsigned i=n->start+1;i<n->end;++i){
                    n->lo=simd_min(n->lo,faces[i].lo);n->hi=simd_max(n->hi,faces[i].hi);
                }
            }
        }
    }
};
struct Sweep {
    const Pieces& item;
    const Pieces& surface;
    Gap& gap;
    template<bool bracket=false>
    void check(unsigned i=0,unsigned j=0)const{
        const auto& a=item.nodes[i];
        const auto& b=surface.nodes[j];
        if(!a.sharesXZ(b))return;
        // First traversal counts every genuine strict intersection and finds
        // the outboard bound. The second examines both sides of that bound.
        if constexpr(bracket){
            if(a.distance(b)<gap.out-.025 || double(b.lo.y)-a.hi.y>gap.out+.025)return;
        }else if(!a.nearY(b,0.) && a.distance(b)<=gap.out)return;
        if(a.left && (!b.left || a.end-a.start > b.end-b.start)){
            const bool first=item.nodes[a.left].lo.y<=item.nodes[a.right].lo.y;
            check<bracket>(first?a.left:a.right,j);check<bracket>(first?a.right:a.left,j);
        }else if(b.left){
            const bool first=surface.nodes[b.left].hi.y>=surface.nodes[b.right].hi.y;
            check<bracket>(i,first?b.left:b.right);check<bracket>(i,first?b.right:b.left);
        }else{
            for(unsigned u=a.start;u<a.end;++u)
                for(unsigned w=b.start;w<b.end;++w){
                    const auto& q=item.faces[u];
                    const auto& p=surface.faces[w];
                    Bounds x{q.lo,q.hi},y{p.lo,p.hi};
                    if(!x.sharesXZ(y))continue;
                    auto crosses=[&](const Face& t) {
                        return t.overlaps(p.lo,p.hi)&&(t.cuts(p)||p.cuts(t));
                    };
                    if constexpr(bracket){
                        if(x.distance(y)<gap.out-.025)continue;
                        auto at=[&](float dy) {
                            const V3 v{0.f,dy,0.f};
                            return crosses(Face(q.p[0]+v,q.p[1]+v,q.p[2]+v));
                        };
                        gap.under+=at(float(gap.out-.02));
                        gap.over+=at(float(gap.out+.02));
                    }else{
                        gap.cuts+=crosses(q);
                        if(x.distance(y)>gap.out)gap.compare(q,p,item.ids[u],surface.ids[w]);
                    }
                }
        }
    }
};
inline void selftest(){
    Gap g;
    const Face bar(V3{-2,3,-.2f},V3{2,3,-.2f},V3{2,3,.2f});
    const Face cross(V3{-.2f,5,-2},V3{.2f,5,2},V3{-.2f,5,2});
    g.compare(bar,cross,{},{});
    if(std::abs(g.out-2.)>.0001)throw std::logic_error("edge crossing missed");
    const Face small(V3{.2f,6,-.16f},V3{.3f,7,-.15f},V3{.3f,8,-.12f});
    g.compare(bar,small,{},{});
    if(std::abs(g.out-5.)>.0001)throw std::logic_error("contained point missed");
    Gap reverse;reverse.compare(cross,bar,{},{});
    if(std::abs(reverse.out+2.)>.0001)throw std::logic_error("wrong separation sign");
    Gap empty;const Face edge(V3{4,3,0},V3{6,8,0},V3{4,7,2});
    empty.compare(bar,edge,{},{});
    if(empty.out> -1.e6)throw std::logic_error("phantom overlap");
}
} // namespace orra::profileStudy
