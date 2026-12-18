// Use real laid addresses, complete material responses and test-standard plates.
// Joint/After always supplies the dense reference, independent of the candidate.
#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
#include <simd/simd.h>
#include <cmath>
#include <cstdio>
#include <vector>
#include <cstdint>

using F4=simd_float4;
struct Entry { MTLResourceID handle; unsigned level,tail,mips,w,h,generation; };
static_assert(sizeof(Entry)==32);
int main(int argc,char** argv) {
    if(argc!=4)return 2;
    constexpr unsigned stride=256,modes=10,farModes=8,sites=stride*modes,taps=32*4;
    std::vector<F4> output[2];
    for(unsigned pass=0;pass<2;++pass){
      @autoreleasepool {
        auto dev=MTLCreateSystemDefaultDevice();
        if(!dev)return 2;
        NSError* err=nil;
        auto source=[NSMutableString string];
        if(pass==0)[source appendString:@"#define DENSE_REFERENCE 1\n"];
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
            NSString* root=[NSString stringWithUTF8String:argv[local?2+pass:1]];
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
    constexpr uint sites=256u*10u,taps=32u*4u;
    const bool dense=i>=sites;
    const uint station=dense?(i-sites)/taps:i;
    const uint k=station%256u,mode=station/256u;
    const bool turn=(mode&1u)!=0u,across=(mode&2u)!=0u,nearSite=mode>=8u;
    // Both signed sides of the street. The major axis follows travel in one
    // pair and crosses the 12.5 cm row gauge in the other. Swap streets too.
    float2 p=float2(851.15625f+float(k%32u)*5.1875f,
                  -211.4375f+float(k/32u)*53.125f+float((k*13u)%31u)*.625f);
    const float pitch=nearSite?.5f:mode<4u?8.f:15.f;
    float2 dx=across?float2(0,pitch):float2(pitch,0);
    float2 dy=across?float2(-pitch/8.f,0):float2(0,pitch/8.f);
    if(turn){p=p.yx;dx=dx.yx;dy=-dy.yx;}
    if(dense){
        const uint t=(i-sites)%taps;
        p+=dx*((float(t%32u)+.5f)/32.f-.5f)+dy*((float(t/32u)+.5f)/4.f-.5f);
        dx/=32.f;dy/=4.f;
    }
    auto b=street::paving(p,max(length(dx),length(dy)));
#ifdef DENSE_REFERENCE
    if(nearSite)b.slope=0.f;
#else
    if(nearSite)street::fit(b,1.f);
#endif
     // Fitted triangle. A level tile retains its analytic slope.
    const auto ctrl=b;
    float3 n=float3(0,0,1),c=float3(.25f),q;
    float rough=.73f;
#ifdef DENSE_REFERENCE
    if(dense){
        // Independent point samples at the centres of equal-area subcells.
        q=paintedSite(dry,float3(p,0),dx,dy,1.333f,false,b,n,c,rough,page,pool,filterChart);
    }else
#endif
    {
        q=paintedCourse(dry,float3(p,0),dx,dy,1.333f,nearSite,b,n,c,rough,page,pool,filterChart);
    }
    const bool broken=ctrl.address.first!=b.address.first||ctrl.address.second!=b.address.second||
        ctrl.lot.stock!=b.lot.stock||ctrl.lot.fines!=b.lot.fines||ctrl.lot.dustMm!=b.lot.dustMm||
        ctrl.joint!=b.joint||ctrl.soil!=b.soil||!all(isfinite(q))||!all(isfinite(n))||
        !isfinite(rough)||rough<0.f||rough>1.f;
    const float r2=rough*rough;
    result[2*i]=float4(q,r2*r2);
    result[2*i+1]=float4(n,broken?-1.f:float(ctrl.soil));
}
)metal"]];
        auto opts=[MTLCompileOptions new];
        opts.mathMode=MTLMathModeSafe;
        auto lib=[dev newLibraryWithSource:source options:opts error:&err];
        if(!lib){ NSLog(@"%@",err);return 3; }
        auto setup=[dev newComputePipelineStateWithFunction:[lib newFunctionWithName:@"setup"] error:&err];
        auto survey=[dev newComputePipelineStateWithFunction:[lib newFunctionWithName:@"survey"] error:&err];
        if(!setup||!survey){ NSLog(@"%@",err);return 3; }
        const unsigned total=sites+(pass?0:farModes*stride*taps);
        auto buffer=[&](size_t bytes){return [dev newBufferWithLength:bytes options:MTLResourceStorageModeShared];};
        auto page=buffer(2572),dry=buffer(16),out=buffer(total*2*sizeof(F4)),pool=buffer(4*sizeof(Entry));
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
        output[pass].assign(x,x+2*total);
      }
    }
    for(const auto& all:output)
        for(size_t k=1;k<all.size();k+=2)
            if(all[k].w<0.f){std::fprintf(stderr,"Invalid return or ownership changed\n");return 6;}
    bool ok=true;
    for(unsigned m=0;m<modes;++m){
        double rgb[2]{},rough[2]{};
        unsigned changes=0,intact=0;
        for(unsigned i=m*stride;i<(m+1)*stride;++i){
            const unsigned k=2*i;
            if(m>=farModes){
                for(unsigned j=0;j<2;++j)
                    if(simd_length(output[0][k+j]-output[1][k+j])>3.e-5f)++changes;
                intact+=output[0][k+1].w==0.f;
                continue;
            }
            F4 mean{};
            for(unsigned t=0;t<taps;++t)mean+=output[0][2*(sites+i*taps+t)];
            mean/=float(taps);
            for(unsigned pass=0;pass<2;++pass){
                const auto delta=output[pass][k]-mean;
                rgb[pass]+=double(simd_dot(delta.xyz,delta.xyz));
                const double d=std::sqrt(std::sqrt(output[pass][k].w))-std::sqrt(std::sqrt(mean.w));
                rough[pass]+=d*d;
            }
        }
        if(m>=farModes){
            printf("near street %u intact %u of %u, changed channels %u\n",m&1u,intact,stride,changes);
            ok&=intact>0&&changes==0;
        }else{
            printf("%ux%.3f cm %s street %u RGB RMS %.6f -> %.6f roughness RMS %.6f -> %.6f\n",
                   m<4?8u:15u,m<4?1.:1.875,(m&2u)?"across":"along",m&1u,
                   std::sqrt(rgb[0]/(3*stride)),std::sqrt(rgb[1]/(3*stride)),
                   std::sqrt(rough[0]/stride),std::sqrt(rough[1]/stride));
            ok&=rgb[1]<rgb[0]&&rough[1]<rough[0];
        }
    }
    return ok?0:1;
}
