#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
#include "Contact.hpp"
#include <array>
#include <cstdlib>
#include <vector>
#include <fstream>
#include <iostream>
#include <string>

using namespace orra;
using namespace orra::facet;
static_assert(sizeof(Frame)==40);
namespace {
void require(bool truth,const char* why) {
    if (!truth) throw std::runtime_error(why);
}
void faultTests(const Contact& q) {
    const bool loose=q.frame.owner.second&0x40000000u;
    auto copy=q.frame;
    copy.stock^=1;
    require(!aligned(copy,q.layer,loose),"Changed material");
    copy=q.frame;
    copy.variation^=1;
    require(!aligned(copy,q.layer,loose),"Changed cut");
    copy=q.frame;
    copy.owner.second^=0x20000000u;
    require(!aligned(copy,q.layer,loose),"Changed joint");
    using namespace physics;
    SurfaceHistory h{};
    h.layer=q.layer.id;
    h.material=q.layer.material;
    h.pointCm={q.worldCm.x,q.worldCm.y,q.bedCm};
    require(!joinedPore(q,{}) && !joinedPore(q,h),"Absent record");
    h.pore=PoreContent{0.,2.};
    require(joinedPore(q,h)==0.,"Lost true dry");
    h.pore=PoreContent{1.,2.};
    require(joinedPore(q,h)==.5,"Lost half");
    auto wrong=h;
    wrong.material={};
    require(!joinedPore(q,wrong),"Changed UUID");
    wrong=h;
    wrong.pointCm.z+=.125f;
    require(!joinedPore(q,wrong),"Different bed");
    wrong=h;
    wrong.pointCm.x+=.25f;
    require(!joinedPore(q,wrong),"Other footprint");
    wrong=h;
    wrong.layer^=uint64_t(0x40000000u)<<32;
    require(!joinedPore(q,wrong),"Lost overburden");
    wrong=h;
    wrong.pore->capacityKgM2=0.;
    require(!joinedPore(q,wrong),"Zero capacity");
}
const char* shader=R"(
kernel void cuts(device const float2* p[[buffer(0)]],device orra::facet::Frame* frame[[buffer(1)]],
                     device float4* steps[[buffer(2)]],uint i[[thread_position_in_grid]]) {
    const auto xy=p[i/2u];
    const auto stone=orra::street::course::at(xy);
    const auto lot=orra::fabrication::lot(xy,stone);
    const auto q=orra::facet::map(xy,stone,lot,(i&1u)!=0u);
    frame[i]=q;
    steps[i]=float4(orra::facet::uvStep(q,float2(1,0)),orra::facet::uvStep(q,float2(0,1)));
}
)";
float wrapped(float a,float b) {
    float d=std::abs(a-b);
    return std::min(d,std::abs(1.f-d));
}
void run(const char* header) {
    auto gpu=MTLCreateSystemDefaultDevice();
    auto queue=[gpu newCommandQueue];
    require(gpu && queue,"No native GPU");
    std::string source="#include <metal_stdlib>\nusing namespace metal;\n";
    for(const char* path:{"OrraMetal/StreetBed.h","OrraMetal/Environment/Fabrication.h",
             "OrraMetal/Environment/Coursing.h","OrraMetal/Environment/Laid.h",header}) {
        std::ifstream file(path);
        require(bool(file),path);
        for(std::string line;std::getline(file,line);) if(line!="#pragma once") source+=line+"\n";
        source.push_back('\n');
    }
    source+=shader;
    std::vector<V2> points;
    for(const V2 low:{V2{0,0},V2{10000,0},V2{-10000,10000},V2{-10000,-10000},
              V2{0,-20000},V2{5000,15000},V2{-495000,140000},V2{930000,-690000}}) {
        for(float t: {112.f,-205.f,411.f,-411.f,446.f,-454.f,538.f,-668.f}) {
            for (int j=0;j<31;++j) {
                const float a=t+.8125f*(j%9), b=489.f+j*71.0625f;
                points.push_back(low+V2{a,b});
                points.push_back(low+V2{b,a});
            }
        }
    }
    const size_t count=points.size()*2;
    std::vector<Frame> cpu;
    std::array<unsigned,32> loads={};
    unsigned compact=0,changed=0;
    for (V2 p: points) {
        for (bool loose:{false,true}) {
            auto q=contact(p,loose);
            require(std::isfinite(q.bedCm) && std::abs(q.bedCm)<=3.001f,"Invalid bed");
            ++loads.at(q.frame.stock);
            cpu.push_back(q.frame);
            faultTests(q);
            if(q.frame.compact) {
                ++compact;
                const V2 d{11.625f,-8.875f};
                auto a=street::course::at(p+d);
                auto t=fabrication::lot(p+d,a);
                const auto next=facet::map(p+d,a,t,loose);
                if(next.stock==q.frame.stock &&
                   (next.owner.first!=q.frame.owner.first || next.owner.second!=q.frame.owner.second)) {
                    auto uv=withOffset(q.frame,d);
                    require(wrapped(next.uv.x,uv.x)<2.e-6f && wrapped(next.uv.y,uv.y)<2.e-6f,"New false seam");
                    ++changed;
                }
            }
        }
    }
    require(changed>0 && loads[fabrication::Pointing]>0 && loads[fabrication::Sand]>0,"Missing controls");
    auto coords=[gpu newBufferWithBytes:points.data() length:points.size()*sizeof(V2) options:MTLResourceStorageModeShared];
    auto out=[gpu newBufferWithLength:count*sizeof(Frame) options:MTLResourceStorageModeShared];
    auto steps=[gpu newBufferWithLength:count*sizeof(V4) options:MTLResourceStorageModeShared];
    require(coords && out && steps,"No readback");
    for (int test=0;test<3;++test) {
        NSError* error=nil;
        auto options=[MTLCompileOptions new];
        if (@available(macOS 15.0,*)) {
            options.mathMode=test==0 ? MTLMathModeSafe : test==1 ? MTLMathModeRelaxed:MTLMathModeFast;
        } else throw std::runtime_error("Requires recent Metal math modes");
        auto lib=[gpu newLibraryWithSource:[NSString stringWithUTF8String:source.c_str()] options:options error:&error];
        if(!lib) { NSLog(@"%@",error); throw std::runtime_error("Facet compilation"); }
        auto fn=[lib newFunctionWithName:@"cuts"];
        auto compute=[gpu newComputePipelineStateWithFunction:fn error:&error];
        require(compute!=nil,"Missing kernel");
        auto command=[queue commandBuffer];
        auto encoder=[command computeCommandEncoder];
        [encoder setComputePipelineState:compute];
        [encoder setBuffer:coords offset:0 atIndex:0];
        [encoder setBuffer:out offset:0 atIndex:1];
        [encoder setBuffer:steps offset:0 atIndex:2];
        [encoder dispatchThreads:MTLSizeMake(count,1,1) threadsPerThreadgroup:MTLSizeMake(64,1,1)];
        [encoder endEncoding];
        [command commit];
        [command waitUntilCompleted];
        require(command.status==MTLCommandBufferStatusCompleted,"Readback");
        auto *address=static_cast<const Frame*>(out.contents);
        auto *basis=static_cast<const V4*>(steps.contents);
        float worst=0;
        for(size_t j=0;j<count;++j) {
            const auto a=cpu[j],b=address[j];
            require(a.variation==b.variation && a.owner.first==b.owner.first && a.owner.second==b.owner.second &&
                    a.compact==b.compact && a.stock==b.stock && a.swap==b.swap && simd_all(a.flip==b.flip),
                    "Address mismatch");
            worst=std::max({worst,wrapped(a.uv.x,b.uv.x),wrapped(a.uv.y,b.uv.y)});
            const auto dx=uvStep(a,V2{1,0}),dy=uvStep(a,V2{0,1});
            require(simd_all(dx==basis[j].xy)&&simd_all(dy==basis[j].zw),"UV differential");
            require(std::abs(dx.x*dy.y-dx.y*dy.x)==1.f/1024.f,"Grid fold");
        }
        std::cout<<"Facet "<<test<<" stations "<<count<<" continuous "<<compact<<", owner changes "<<changed
                 <<" maximum error at 4K "<<worst*4096.f<<" pixels\n";
        require(worst*4096.f<.005f,"Different sampling locations");
    }
    for(size_t i=0;i<loads.size();++i) if(loads[i]) std::cout<<i<<'='<<loads[i]<<' ';
    std::cout<<"\nSynthetic pore controls only. No water, motion or visual proof.\n";
}
}
int main(int argc,char** argv) {
    if(argc!=2 || !std::getenv("ORRA_JOB_FD"))return 1;
    @autoreleasepool {
        try { run(argv[1]); }
        catch(const std::exception& e){ std::cerr<<e.what()<<'\n';return 2; }
    }
}
