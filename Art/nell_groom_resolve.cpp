// Offline per-surface sampling of a single render sequence. Reads RGB24
// on stdin and writes RGB24 on stdout. No generation of intermediate poses.
// Both cameras project to pixel centres (0,0 at the upper left) and use
// camera-forward depth in metres. One topology spans the entire sequence.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <deque>
#include <fstream>
#include <numeric>
#include <stdexcept>
#include <string>
#include <vector>
#ifdef __APPLE__
#include <dispatch/dispatch.h>
#endif

namespace {
constexpr int radius=8;
int W=704, H=768, N=W*H;
bool explicitSize=false;
int padX=0,padAbove=0,padBelow=0;
size_t vertexCount=0;
enum Material { Skin, Hair, Pin, Eye, Garment, Fibre };
struct Vertex { float x,y,z; };
struct Triangle { int a,b,c,material; };
struct Fragment { int id=-1; float u=0,v=0,z=10000.f; };
struct Color {
    float r,g,b;
    Color operator*(float k) const {return {r*k,g*k,b*k};}
    Color operator+(Color t) const {return {r+t.r,g+t.g,b+t.b};}
    float y() const {return .2126f*r+.7152f*g+.0722f*b;}
};
struct RGB {
    unsigned char r,g,b;
    Color asFloat() const {return {float(r),float(g),float(b)};}
};
static_assert(sizeof(Vertex)==12 && sizeof(Triangle)==16 && sizeof(RGB)==3);
template<typename T> std::vector<T> read(const std::string& filename) {
    std::ifstream file(filename,std::ios::binary|std::ios::ate);
    if(!file || file.tellg()<=0 || size_t(file.tellg())%sizeof(T)) throw std::runtime_error(filename);
    std::vector<T> data(size_t(file.tellg())/sizeof(T));
    file.seekg(0);
    if(!file.read(reinterpret_cast<char*>(data.data()),data.size()*sizeof(T)))
        throw std::runtime_error("Incomplete "+filename);
    return data;
}
std::vector<Triangle> tris;
// A projection can hit a different lock at nearly the same depth. Build
// ownership from the cage topology once, independent of camera or pose.
std::vector<int> owner;
void labelLocks(size_t count) {
    std::vector<int> root(count);
    std::iota(root.begin(),root.end(),0);
    auto find=[&](int a) {
        while(a!=root[a]) { root[a]=root[root[a]]; a=root[a]; }
        return a;
    };
    for(const auto& t:tris) {
        if(std::min({t.a,t.b,t.c})<0 || size_t(std::max({t.a,t.b,t.c}))>=count)
            throw std::runtime_error("Mismatched topology");
        if(t.material!=Hair && t.material!=Fibre)continue;
        int a=find(t.a);
        root[find(t.b)]=a;
        root[find(t.c)]=a;
    }
    owner.reserve(tris.size());
    for(const auto& t:tris)owner.push_back(find(t.a));
}
int material(const Fragment& p) {return p.id<0 ? -1 : tris[p.id].material;}
struct Frame {
    int number;
    std::vector<Vertex> points;
    std::vector<Fragment> visible;
    std::vector<RGB> pixels;
    int hairL=W,hairR=0,hairT=H,hairB=0;
    int eyeL=W,eyeR=0,eyeT=H,eyeB=0;
    Frame(int n,const std::string& directory):number(n),visible(N),pixels(N) {
        char path[60]; std::snprintf(path,sizeof path,"/projection%04d.bin",n);
        points=read<Vertex>(directory+path);
        if(vertexCount==0) {
            vertexCount=points.size();
            if(explicitSize)labelLocks(vertexCount);
        }
        if(points.size()!=vertexCount)throw std::runtime_error("Vertex count changed in "+directory+path);
        if(explicitSize)for(const auto& v:points) {
            if(!std::isfinite(v.x)||!std::isfinite(v.y)||!std::isfinite(v.z)||
               std::abs(v.x)>1.e9f||std::abs(v.y)>1.e9f||v.z<=0)
                throw std::runtime_error("Invalid camera projection in "+directory+path);
        }
        if(std::fread(pixels.data(),sizeof(RGB),N,stdin)!=size_t(N))
            throw std::runtime_error("Short RGB input at "+std::to_string(n));
        for(int i=0;i<int(tris.size());++i) {
            auto t=tris[i];
            if(unsigned(std::max({t.a,t.b,t.c}))>=points.size()||std::min({t.a,t.b,t.c})<0)
                throw std::runtime_error("Mismatched topology");
            auto a=points[t.a], b=points[t.b], c=points[t.c];
            int left=std::max(0,int(std::ceil(std::min({a.x,b.x,c.x}))));
            int right=std::min(W-1,int(std::floor(std::max({a.x,b.x,c.x}))));
            if(left>right)continue;
            int top=std::max(0,int(std::ceil(std::min({a.y,b.y,c.y}))));
            int bottom=std::min(H-1,int(std::floor(std::max({a.y,b.y,c.y}))));
            if(top>bottom)continue;
            if(t.material==Hair||t.material==Fibre) {
                hairL=std::min(hairL,left);hairR=std::max(hairR,right);
                hairT=std::min(hairT,top);hairB=std::max(hairB,bottom);
            }
            float bx=b.x-a.x,by=b.y-a.y,cx=c.x-a.x,cy=c.y-a.y;
            float det=bx*cy-cx*by;
            if(std::abs(det)<1.e-8f)continue;
            for(int y=top;y<=bottom;y++) for(int x=left;x<=right;x++) {
                float u=((x-a.x)*cy-(y-a.y)*cx)/det;
                float v=((y-a.y)*bx-(x-a.x)*by)/det;
                if(u<0||v<0||u+v>1)continue;
                // Perspective-correct material coordinates, identical in all poses.
                float z=1.f/((1-u-v)/a.z+u/b.z+v/c.z);
                auto& p=visible[y*W+x];
                // A filament occupies a fraction of a pixel. The solid
                // surface under it owns that pixel wherever one exists.
                // Use the strand itself for isolated flyaways and gaps.
                if(z<p.z && (t.material!=Fibre || p.id<0 || material(p)==Fibre))
                    p={i,u*z/b.z,v*z/c.z,z};
                if(t.material==Eye) {
                    eyeL=std::min(eyeL,x);eyeR=std::max(eyeR,x);
                    eyeT=std::min(eyeT,y);eyeB=std::max(eyeB,y);
                }
            }
        }
    }
    bool protectedEye(int x,int y) const {
        // Lashes and eyebrows share the hair material. Keep them on the current pose.
        if(explicitSize)return padX && eyeL<=eyeR && x>=eyeL-padX && x<=eyeR+padX &&
                               y>=eyeT-padAbove && y<=eyeB+padBelow;
        if(W==1368) return x>=eyeL-18 && x<=eyeR+18 && y>=eyeT-128 && y<=eyeB+23;
        return W==704 && x>=eyeL-12 && x<=eyeR+12 && y>=eyeT-42 && y<=eyeB+15;
    }
    Vertex project(Fragment p) const {
        auto t=tris[p.id];
        auto a=points[t.a], b=points[t.b], c=points[t.c];
        float wa=(1-p.u-p.v)*a.z, wb=p.u*b.z, wc=p.v*c.z;
        float z=wa+wb+wc;
        return {(wa*a.x+wb*b.x+wc*c.x)/z,(wa*a.y+wb*b.y+wc*c.y)/z,z};
    }
    // Catmull-Rom at the input resolution. Sample each source once,
    // directly at its projected position to avoid repeated interpolation.
    static Color cubic(Color a, Color b, Color c, Color d,float t) {
        float q=t*t*(3-2*t), r=t*(1-t)*(1-t)*.5f, s=t*t*(1-t)*.5f;
        return a*(-r)+b*(1-q+s)+c*(q+r)+d*(-s);
    }
    Color lookup(float x,float y) const {
        int u=int(x), v=int(y);
        Color col[4];
        for(int j=0;j<4;j++){
            const RGB* a=&pixels[(v+j-1)*W+u-1];
            col[j]=cubic(a[0].asFloat(),a[1].asFloat(),a[2].asFloat(),a[3].asFloat(),x-u);
        }
        return cubic(col[0],col[1],col[2],col[3],y-v);
    }
};
unsigned char channel(float v){return (unsigned char)std::clamp(v+.5f,0.f,255.f);}

struct Stats { int count=0,wisps=0,changed=0; };
struct Work {
    const Frame& ref;
    const std::deque<Frame>& frames;
    std::vector<RGB>& out;
    std::vector<Stats>& stats;
};
constexpr int rows=16;
void sampleRows(void* context,size_t block) {
    const auto& work=*static_cast<Work*>(context);
    const Frame& ref=work.ref;
    const auto& frames=work.frames;
    auto& out=work.out;
    const int begin=3+int(block)*rows;
    Stats s;
    for(int y=begin;y<std::min(H-3,begin+rows);y++)for(int x=3;x<W-3;x++) {
        int i=y*W+x;
        if(ref.protectedEye(x,y))continue;
        // Outer strands can extend a pixel or two beyond the opaque guide
        // silhouette. Carry that pixel offset along with the closest visible
        // guide. Never borrow a trajectory from behind a visible surface.
        Fragment hit=ref.visible[i];
        int ox=0,oy=0;
        if(explicitSize && hit.id<0) {
            if(x<ref.hairL-3||x>ref.hairR+3||y<ref.hairT-3||y>ref.hairB+3)continue;
            int best=10;
            for(int j=-3;j<=3;++j)for(int k=-3;k<=3;++k) {
                const int d=j*j+k*k;
                if(d>=best)continue;
                const auto& near=ref.visible[i+j*W+k];
                if(material(near)==Hair||material(near)==Fibre) {
                    hit=near;
                    ox=k;oy=j;
                    best=d;
                }
            }
        }
        bool wisp=material(hit)==Fibre;
        if(material(hit)!=Hair&&!wisp)continue;
        if(wisp)s.wisps++;
        // A single frame can sample the edge of a lit fibre while all
        // its neighbours see the darker lock behind it. If we centre a
        // colour rejection window on that one sample we preserve the flash.
        // Estimate its centre from the visible, reprojected history instead.
        constexpr int taps=2*radius+1;
        Color values[taps]={ref.pixels[i].asFloat()};
        float weights[taps]={1.f}, luma[taps]={values[0].y()};
        int used=1;
        for(const auto& src:frames) {
            int dt=std::abs(src.number-ref.number);
            if(dt==0)continue;
            auto q=src.project(hit);
            if(q.x<2||q.y<2||q.x>=W-3||q.y>=H-3)continue;
            int sx=int(q.x+.5f),sy=int(q.y+.5f);
            const auto& z=src.visible[sy*W+sx];
            if(material(z)!=material(hit)||src.protectedEye(sx,sy))continue;
            // Reject occlusion and a different lock crossing the sample.
            float dz=std::abs(z.z-q.z);
            if(explicitSize) {
                if(owner[z.id]!=owner[hit.id])continue;
                // A screen-space neighbour near a silhouette can lie on
                // the back of the same lock. Send it to the reference pose.
                // Reject it when the round trip misses the original pixel.
                if(z.id!=hit.id) {
                    const auto back=ref.project(z);
                    const float ex=back.x-(x+ox),ey=back.y-(y+oy);
                    if(ex*ex+ey*ey>1.5625f)continue;
                }
                if(dz>(wisp?.002f:.004f))continue;
            } else if(dz>.012f)continue;
            q.x-=ox; q.y-=oy;
            if(q.x<2||q.y<2||q.x>=W-3||q.y>=H-3)continue;
            if(ox||oy) {
                auto& outer=src.visible[(sy-oy)*W+sx-ox];
                if(outer.id>=0 || src.protectedEye(sx-ox,sy-oy))continue;
            }
            float dx=q.x-x, dy=q.y-y;
            float distance2=dx*dx+dy*dy;
            Color sample=src.lookup(q.x,q.y);
            float a=float(dt)/(radius+1);
            // With spatially supersampled input, coherent travelling
            // filaments should not lose all history just for moving quickly.
            float w=(1-a*a)/(1.f+distance2*(explicitSize?.016f:.056f));
            if(explicitSize && w<.065f)continue;
            values[used]=sample;
            weights[used]=w;
            luma[used++]=sample.y();
        }
        if(explicitSize && used<3) {
            ++s.count;
            continue;
        }
        // Keep sharp occlusion boundaries and the original exposure. An
        // isolated highlight receives little weight, but a highlight that
        // tracks its lock changes the median and is retained.
        int mid=used/2;
        if(explicitSize)std::nth_element(luma,luma+mid,luma+used);
        // Keep the original offline Blender kernel for the archived takes.
        float centre=explicitSize?std::max(0.f,luma[mid]):luma[0];
        float tolerance=explicitSize?17.f+.44f*centre:20.f+.27f*centre;
        Color sum{};
        float total=0;
        for(int j=0;j<used;++j) {
            float err=(values[j].y()-centre)/tolerance;
            if(!explicitSize && std::abs(err)>2.7f)continue;
            float e2=err*err;
            float w=weights[j]/(1.f+(explicitSize?e2:e2*e2));
            sum=sum+values[j]*w;
            total+=w;
        }
        Color c=sum*(1.f/total);
        out[i]={channel(c.r),channel(c.g),channel(c.b)};
        const RGB& src=ref.pixels[i];
        s.changed+=src.r!=out[i].r||src.g!=out[i].g||src.b!=out[i].b;
        s.count++;
    }
    work.stats[block]=s;
}
void resolve(const Frame& ref,const std::deque<Frame>& frames) {
    auto out=ref.pixels;
    std::vector<Stats> stats((H-6+rows-1)/rows);
    Work work{ref,frames,out,stats};
    // Separate rows share immutable source frames and preserve accumulation order.
#ifdef __APPLE__
    if(explicitSize)dispatch_apply_f(stats.size(),DISPATCH_APPLY_AUTO,&work,sampleRows);
    else
#endif
        for(size_t i=0;i<stats.size();++i)sampleRows(&work,i);
    int count=0,wisps=0,changed=0;
    for(auto s:stats){count+=s.count;wisps+=s.wisps;changed+=s.changed;}
    if(explicitSize)
        std::fprintf(stderr,"YARD_RESOLVE %d hair %d free %d changed %d\n",ref.number,count,wisps,changed);
    if(ref.number%24==0||ref.number==97)
        std::fprintf(stderr,"Frame %d   %d hair pixels (%d free)   eye bounds %d %d %d %d\n",
                     ref.number,count,wisps,ref.eyeL,ref.eyeR,ref.eyeT,ref.eyeB);
    if(std::fwrite(out.data(),sizeof(RGB),N,stdout)!=size_t(N)) throw std::runtime_error("Short output");
}
}
int main(int argc, char** argv) try {
    if(argc!=4 && argc!=6)throw std::runtime_error("Expected projection directory, first and last frame [width height]");
    const std::string dir=argv[1];
    int first=std::stoi(argv[2]), last=std::stoi(argv[3]);
    if(first<0 || last<first || last>10000000)throw std::runtime_error("Invalid frame range");
    if(first==129 && last==236){W=768; H=912; N=W*H;}
    if(first==129 && last==180){W=992; H=1120; N=W*H;}
    if(first==140 && last==199){W=1368; H=1284; N=W*H;}
    if(argc==6) {
        explicitSize=true;
        W=std::stoi(argv[4]); H=std::stoi(argv[5]);
        if(W<7 || H<7 || W>16384 || H>16384)throw std::runtime_error("Invalid frame dimensions");
        N=W*H;
        // The Listening detail pass spans 352x384 pixels of the 1008x1288
        // camera, sampled at double density. Window fills the whole frame.
        // The rear Turn takes keep the original unmasked treatment.
        if(std::abs(float(W)/H-1008.f/1288.f)<.002f) {
            padX=std::lround(6.*W/1008);
            padAbove=std::lround(21.*H/1288);
            padBelow=std::lround(7.5*H/1288);
        } else if(W>=H) {
            padX=std::lround(18.*W/1368);
            padAbove=std::lround(128.*H/1284);
            padBelow=std::lround(23.*H/1284);
        }
    }
    tris=read<Triangle>(dir+"/topology.bin");
    for(const auto& t:tris)if(t.material<Skin||t.material>Fibre)
        throw std::runtime_error("Unknown surface in topology.bin");
    std::deque<Frame> frames;
    int next=first;
    for(int f=first;f<=last;f++) {
        while(!frames.empty() && frames.front().number<f-radius)frames.pop_front();
        while(next<=std::min(last,f+radius))frames.emplace_back(next++,dir);
        resolve(frames[f-frames.front().number],frames);
    }
    if(explicitSize && (std::fgetc(stdin)!=EOF || std::ferror(stdin)))
        throw std::runtime_error("Unexpected extra RGB input or stream failure");
    if(std::fflush(stdout)!=0)throw std::runtime_error("Failed to flush RGB output");
    return 0;
} catch(const std::exception& e) {
    std::fprintf(stderr,"%s\n",e.what()); return 1;
}
