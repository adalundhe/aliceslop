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
    if(argc!=3)return 2;
    @autoreleasepool {
        auto dev=MTLCreateSystemDefaultDevice();
        if(!dev)return 2;
        NSError* err=nil;
        auto source=[NSMutableString string];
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
    // Across both signs of installed stones and their transposes. 1/32 cm
    // sample phases are independent of the projected footprint.
    const uint ix=i%1024u, row=(i/1024u)%24u, mode=i/(1024u*24u);
    const bool turn=(mode&1u)!=0u;
    float2 p=float2(910.f+float(ix)/32.f,-158.25f+13.5f*float(row));
    if(turn)p=p.yx;
    const float pitch=mode>=4u?64.f:mode>=2u?1.f:.5f;
    const float2 dx=turn?float2(0,pitch):float2(pitch,0),dy=turn?float2(-.5f*pitch,0):float2(0,.5f*pitch);
    auto b=street::paving(p,pitch);
    street::fit(b,1.f);
    auto ctrl=b;
    const auto s=orra::street::course::at(p);
    const float d=orra::fabrication::beddingMarginCm(s);
    // Independent single-site control. There is no deposited layer or water
    // on the supplied standards. Every texture read still uses the real pool.
    float3 n=float3(0,0,1),refN=n;
    float rough=.73f,refR=rough;
    float3 c=float3(.25f),refC=c;
    if(mode<4u) {
        street::finish(ctrl,refN,refC,refR,dx,dy,page,pool,filterChart);
    } else {
        // At 64 cm the near seam is fully unresolved. Independently integrate
        // the three centres on the projected long axis, including the material
        // and the square of GGX alpha. No term uses the result under test.
        const float outside=b.unresolved/3.f;
        const float2 stride=dx/3.f;
        const float2 sx=dx*(1.f-2.f*outside);
        float3 rgb=0.f;
        float2 sum=0.f;
        float total=0.f;
        for(int strip=-1;strip<=1;++strip){
            float2 z=p+float(strip)*stride;
            auto sampleBed=street::paving(z,pitch,false);
            if(!sampleBed.carriage){z=p;sampleBed=street::paving(z,pitch,false);}
            sampleBed.slope=0.f;
            float3 direction=float3(0,0,1),pigment=c;
            float gloss=.73f;
            street::finish(sampleBed,direction,pigment,gloss,sx,dy,page,pool,filterChart);
            const float share=strip==0?1.f-2.f*outside:outside;
            rgb+=share*pigment;
            total+=share*gloss*gloss*gloss*gloss;
            sum+=share*direction.xy/max(1.e-4f,direction.z);
        }
        refN=normalize(float3(sum,1.f));
        refR=sqrt(sqrt(total));
        refC=rgb;
    }
    auto q=paintedCourse(dry,float3(p,0),dx,dy,1.333f,true,b,n,c,rough,page,pool,filterChart);
    bool broken=ctrl.address.first!=b.address.first||ctrl.address.second!=b.address.second||
        ctrl.lot.stock!=b.lot.stock||ctrl.lot.fines!=b.lot.fines||ctrl.lot.dustMm!=b.lot.dustMm||
        ctrl.joint!=b.joint||ctrl.soil!=b.soil||!all(isfinite(q))||!all(isfinite(n))||!isfinite(rough);
    const bool road=ctrl.carriage&&!ctrl.missing&&ctrl.lot.stock!=orra::fabrication::Asphalt&&
        ctrl.lot.stock!=orra::fabrication::Macadam;
    const bool stable=mode>=4u||!road||(d>2.f*pitch&&s.fracture==0.f);
    const float diff=length(refC-q)+length(n-refN)+abs(rough-refR);
    result[3*i]=float4(refC.r-refC.g,q.r-q.g,refR,rough);
    result[3*i+1]=float4(float(ctrl.soil),float(road),float(stable),broken?-1.f:diff);
    result[3*i+2]=float4(as_type<float>(ctrl.address.first),as_type<float>(ctrl.address.second),
                         s.fracture,d);
}
)metal"]];
        auto opts=[MTLCompileOptions new];
        opts.mathMode=MTLMathModeSafe;
        auto lib=[dev newLibraryWithSource:source options:opts error:&err];
        if(!lib){ NSLog(@"%@",err);return 3; }
        auto setup=[dev newComputePipelineStateWithFunction:[lib newFunctionWithName:@"setup"] error:&err];
        auto survey=[dev newComputePipelineStateWithFunction:[lib newFunctionWithName:@"survey"] error:&err];
        if(!setup||!survey){ NSLog(@"%@",err);return 3; }
        constexpr unsigned stride=1024*24,total=6*stride;
        auto buffer=[&](size_t bytes){return [dev newBufferWithLength:bytes options:MTLResourceStorageModeShared];};
        auto page=buffer(2572),dry=buffer(16),out=buffer(total*3*sizeof(F4)),pool=buffer(4*sizeof(Entry));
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
        [enc endEncoding];[cmd commit];[cmd waitUntilCompleted];std::printf("Probe GPU 1 submission %.6f ms\n",1000.*(cmd.GPUEndTime-cmd.GPUStartTime));
        if(cmd.status!=MTLCommandBufferStatusCompleted){ NSLog(@"%@",cmd.error);return 5; }
        const auto* x=static_cast<const F4*>(out.contents);
        bool ok=true;
        for(unsigned m=0;m<6;++m){
            unsigned edges=0,controls=0,invalid=0;
            double before=0,after=0,beforeR=0,afterR=0;
            for(unsigned i=m*stride;i<(m+1)*stride;++i){
                const auto b=x[3*i+1],c=x[3*i+2];
                if(b.w<0.f||!std::isfinite(b.w))++invalid;
                if(b.z){++controls;if(b.w>3.e-5f)++invalid;}
                if(m>=4||i%1024==0||!b.y)continue;
                const auto prev=x[3*i-2],key=x[3*i-1];
                if(!prev.y||b.x==prev.x||c.z>0.f||key.z>0.f||
                   std::memcmp(&key,&c,2*sizeof(float))!=0)continue;
                const auto a=x[3*i-3],v=x[3*i];
                before+=std::abs(a.x-v.x);after+=std::abs(a.y-v.y);
                beforeR+=std::abs(a.z-v.z);afterR+=std::abs(a.w-v.w);
                ++edges;
            }
            printf("mode %u transitions %u controls %u invalid %u pigment %.5f -> %.5f roughness %.5f -> %.5f\n",
                   m,edges,controls,invalid,before,after,beforeR,afterR);
            ok&=controls>0&&!invalid&&(m>=4||(edges>0&&after<before&&afterR<beforeR));
        }
        return ok?0:1;
    }
}
