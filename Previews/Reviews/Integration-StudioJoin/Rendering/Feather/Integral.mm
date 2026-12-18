// Alias test for the actual issued-surface and deposition shaders. Use distinct
// pigment, section and scattering standards for the two physical substrates.
// The survey, orientation, chart, normal and final composition are production code.
#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
#include <simd/simd.h>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <cstdint>

using F4=simd_float4;
struct Entry { MTLResourceID handle; unsigned level,tail,mips,w,h,generation; };
static_assert(sizeof(Entry)==32);
int main(int argc,char** argv) {
    if(argc!=4)return 2;
    @autoreleasepool {
        auto dev=MTLCreateSystemDefaultDevice();
        if(!dev)return 2;
        NSError* err=nil;
        auto source=[NSMutableString string];
        if(atoi(argv[3]))[source appendString:@"#define EXPLICIT_BED 1\n"];
        for(NSString* file in @[
            @"Game/Runtime/Shared.h", @"Game/Graphs/Generated/GroundFilm.metal", @"Game/Lighting/Weather/Shelter.h",
            @"Game/City/StreetBed.h", @"Game/Environment/Fabrication.h", @"Environment/Coursing.h",
            @"Game/Environment/Laid.h", @"Engine/Materials/GrainCover.h", @"Engine/Materials/Meniscus.h",
            @"Game/Environment/Installed.h", @"Engine/Materials/Frontier/ProceduralMicrostructure.h",
            @"Game/Environment/CrystalFinish.h", @"Game/Environment/Stock/Page.h", @"Game/Environment/SurfaceStream.metal",
            @"Game/City/Paving.metal", @"Game/Graphs/Generated/BuildingSkin.metal", @"Game/Graphs/Generated/Boatyard.metal",
            @"Game/City/Joiner.h", @"Game/City/Quarry.metal", @"Game/Physics/StreetFilm.h",
            @"Engine/Render/WaveOptics/Interface.h", @"Game/Lighting/Transport.h", @"Game/Lighting/Weather/Pond.h", @"Game/Lighting/Weather/Deposit.metal"
        ]) {
            const bool local=[file isEqualToString:@"Game/City/Paving.metal"]||
                             [file isEqualToString:@"Game/Lighting/Weather/Deposit.metal"];
            NSString* root=[NSString stringWithUTF8String:argv[local?2:1]];
            auto path=[root stringByAppendingPathComponent:file];
            auto part=[NSString stringWithContentsOfFile:path encoding:NSUTF8StringEncoding error:&err];
            if(!part){ NSLog(@"Missing required shader %@ %@",path,err);return 2; }
            [source appendString:[part stringByReplacingOccurrencesOfString:@"#pragma once" withString:@""]];
            [source appendString:@"\n"];
        }
        [source appendString:[NSString stringWithUTF8String:R"metal(
kernel void setup(device orra::stockroom::SurfacePage& page[[buffer(0)]],uint i[[thread_position_in_grid]]){
    const bool fill=i==orra::fabrication::Pointing||i==orra::fabrication::Sand;
    page.plates[i]={fill?2u:0u,fill?3u:1u,32.f,32.f,.115f};
    page.finish[i]={};
    page.facets[i]={};
    if(i==0){page.maxAnisotropy=4.f;page.detail={1.f,1.f};}
}
kernel void survey(constant orra::stockroom::SurfacePage& page[[buffer(0)]],
                   device const orra::stockroom::Resident* pool[[buffer(1)]],
                   device const float4* dry[[buffer(2)]],device float4* result[[buffer(3)]],
                   uint i[[thread_position_in_grid]]){
    constexpr sampler filterChart(filter::linear,mip_filter::linear,address::repeat);
    const uint station=i%32768;
    const uint group=i/32768;
    const bool fitted=group>0;
    const float weight=float(max(group,1u)-1u)*.25f;
    const float2 p=float2(-1742.f+float(station%256)*13.77f,-310.65f+float(station/256)*4.9f);
    const float pitch=15.f;
    const float2 dx=float2(0,pitch),dy=float2(-pitch/8.f,0);
    auto b=street::paving(p,pitch);
    result[i]=float4(0.f);
    if(!b.carriage||b.missing==0.f||b.unresolved<.01f)return;
    if(fitted){
#ifdef EXPLICIT_BED
        street::fit(b,weight);
#else
        street::fit(b);
#endif
    }
    float3 n=float3(0,0,1),c=float3(.25f);
    float rough=.73f;
    const auto centre=b;
    const float3 q=paintedCourse(dry,float3(p,0),dx,dy,1.333f,false,b,n,c,rough,page,pool,filterChart);
    // Independent strip integral. An empty centre has no near boundary.
    const float f=centre.unresolved/3.f;
    const float2 stepCm=dx/3.f,sx=mix(dx,stepCm,centre.unresolved);
    float2 sum=0.f;
    float3 rgb=0.f;
    float variance=0.f;
    bool crosses=false;
    for(int t=-1;t<=1;++t){
        float2 x=p+float(t)*stepCm;
        auto site=street::paving(x,pitch,false);
        if(!site.carriage){
            // This strip never enters production's difference sum.
            // Its share of the footprint stays on the centre sample.
            x=p;site=street::paving(p,pitch,false);
        }
        if(t!=0&&site.missing==0.f&&length(site.slope)>.001f)crosses=true;
        site.slope*=1.f-weight;
        float3 ns=float3(0,0,1);
        float rs=.73f;
        const float3 colour=paintedSite(dry,float3(x,0),sx,dy,1.333f,false,site,ns,c,rs,page,pool,filterChart);
        const float w=t==0?1.f-2.f*f:f;
        sum+=w*ns.xy/max(1.e-4f,ns.z);
        rgb+=w*colour;
        variance+=w*rs*rs*rs*rs;
    }
    if(!crosses)return;
    result[i]=float4(1.f,length(n-normalize(float3(sum,1.f))),length(q-rgb),abs(rough-sqrt(sqrt(variance))));
}
)metal"]];
        auto opts=[MTLCompileOptions new];
        opts.mathMode=MTLMathModeSafe;
        auto lib=[dev newLibraryWithSource:source options:opts error:&err];
        if(!lib){ NSLog(@"%@",err);return 3; }
        auto setup=[dev newComputePipelineStateWithFunction:[lib newFunctionWithName:@"setup"] error:&err];
        auto survey=[dev newComputePipelineStateWithFunction:[lib newFunctionWithName:@"survey"] error:&err];
        if(!setup||!survey){ NSLog(@"%@",err);return 3; }
        constexpr unsigned total=6*32768;
        auto buffer=[&](size_t bytes){return [dev newBufferWithLength:bytes options:MTLResourceStorageModeShared];};
        auto page=buffer(2572),dry=buffer(16),out=buffer(total*sizeof(F4)),pool=buffer(4*sizeof(Entry));
        if(!page||!dry||!out||!pool)return 4;
        *(F4*)dry.contents=F4{};
        auto desc=[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatRGBA8Unorm width:4 height:4 mipmapped:NO];
        desc.storageMode=MTLStorageModeShared;
        desc.usage=MTLTextureUsageShaderRead;
        NSMutableArray<id<MTLTexture>>* tex=[NSMutableArray array];
        for(unsigned i=0;i<4;++i){
            auto t=[dev newTextureWithDescriptor:desc];
            if(!t)return 4;
            uint8_t pixels[64]={};
            for(unsigned k=0;k<16;++k){
                auto* b=pixels+4*k;
                if(i%2){ b[0]=uint8_t(16+56*(i==1?k%4:k/4));b[2]=i==1?96:212;b[3]=128; }
                else { b[0]=i==0?168:12;b[1]=i==0?12:168;b[2]=8;b[3]=255; }
            }
            [t replaceRegion:MTLRegionMake2D(0,0,4,4) mipmapLevel:0 withBytes:pixels bytesPerRow:16];
            static_cast<Entry*>(pool.contents)[i]={t.gpuResourceID,0,0,1,4,4,0};
            [tex addObject:t];
        }
        auto queue=[dev newCommandQueue];auto cmd=[queue commandBuffer];
        auto enc=[cmd computeCommandEncoder];
        [enc setComputePipelineState:setup];
        [enc setBuffer:page offset:0 atIndex:0];
        [enc dispatchThreads:MTLSizeMake(32,1,1) threadsPerThreadgroup:MTLSizeMake(32,1,1)];
        [enc endEncoding];
        enc=[cmd computeCommandEncoder];
        [enc setComputePipelineState:survey];
        [enc setBuffer:page offset:0 atIndex:0];
        [enc setBuffer:pool offset:0 atIndex:1];
        [enc setBuffer:dry offset:0 atIndex:2];
        [enc setBuffer:out offset:0 atIndex:3];
        for(id<MTLTexture> t in tex)[enc useResource:t usage:MTLResourceUsageRead];
        [enc dispatchThreads:MTLSizeMake(total,1,1) threadsPerThreadgroup:MTLSizeMake(32,1,1)];
        [enc endEncoding];[cmd commit];[cmd waitUntilCompleted];
        if(cmd.status!=MTLCommandBufferStatusCompleted){ NSLog(@"%@",cmd.error);return 5; }
        const auto* x=static_cast<const F4*>(out.contents);
        bool pass=true;
        for(unsigned k=0;k<6;++k){
            unsigned count=0,miss=0;
            float peak=0.f;
            for(unsigned i=k*32768;i<(k+1)*32768;++i){
                if(x[i].x==0)continue;
                ++count;
                const float error=simd_reduce_max(x[i].yzw);
                if(!std::isfinite(error)||error>3.e-5f) {
                    if(miss<5)printf("Station %u normal %.8f colour %.8f rough %.8f\n", i%32768,x[i].y,x[i].z,x[i].w);
                    ++miss;
                }
                if(error>peak)peak=error;
            }
            printf("%s %.2f %u crossing missing seats, %u wrong, peak %.8f\n",k?"Fitted":"Level",k?(k-1)*.25:0.,count,miss,peak);
            pass=pass&&count>0&&miss==0;
        }
        printf("Probe GPU 1 submission %.6f ms\n",1000.*(cmd.GPUEndTime-cmd.GPUStartTime));
        return pass?0:1;
    }
}
