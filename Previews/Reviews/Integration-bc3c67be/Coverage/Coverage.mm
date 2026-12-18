// Dry material-only probe. Same Wing texture fixture in every render.
// One camera footprint and one selected mesh per pass, with hardware resolve.
#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
#include "Game/Environment/StreetTriangles.hpp"
#include "Offsets.inc"
#include <array>
#include <iterator>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdint>
#include <cstdlib>
#include <vector>
using engine::core::V2;
using engine::core::V3;
using engine::core::Mesh;
using engine::core::Vertex;
namespace street = orra::street;
using F4=simd_float4;
typedef __fp16 H4 __attribute__((ext_vector_type(4)));
static_assert(sizeof(Vertex)==64 && sizeof(H4)==8 && std::size(offsets)==8);
struct Entry { MTLResourceID handle; unsigned level,tail,mips,w,h,generation; };
static_assert(sizeof(Entry)==32);
constexpr int W=60,H=24,N=W*H,phases=8,cases=3,methods=3;
constexpr float pitches[]={4.f,8.f};
static V2 centre(int turn) { return turn ? V2{100,800} : V2{800,100}; }
static V2 orient(V2 lateralForward,int turn){ return turn?lateralForward:lateralForward.yx; }

static Mesh geometry(int turn,int kind) {
    using namespace orra::street::screen;
    Mesh m;
    Usage usage{};
    dressing::Fan fan;
    Vertex v{};
    v.p.w=41.f;v.uv.w=-3.f;v.c={.147f,.144f,.137f,0};v.n.w=.64f;
    const V2 halfSpan=orient(V2{100,150},turn);
    const auto lo=centre(turn)-halfSpan,hi=centre(turn)+halfSpan;
    // Fully outside this survey radius. Force only subdivision, preserving
    // production tag, chart, scale, orientation, normals and triangle indices.
    Lift lift{m,{},Window{{-5000,-5000}},usage,v,{},fan};
    if(kind<2){
        lift.level({lo,hi});
        if(kind==1)for(auto& p:m.vertices)p.uv.z=orra::survey::encode(0.f);
    }else{
        for(float y=lo.y;y<hi.y;y+=street::paviors::pageCm)
            for(float x=lo.x;x<hi.x;x+=street::paviors::pageCm){
                fan.start(960);
                auto at=[&](V3 p){p.xy+=V2{x,y};return lift.fitted(p);};
                street::paviors::visit(V2{x,y},[&](V3 a,V3 b,V3 c){
                    lift.triangle(at(a),at(b),at(c));
                });
                fan.finish(m);
            }
    }
    for(const auto& p:m.vertices){
        if(p.p.z!=0.f||p.n.z<.99999f||p.n.x!=0.f||p.n.y!=0.f||
           p.uv.z!=(kind?orra::survey::encode(0.f):0.f)||p.uv.w!=-3.f||
           !simd_all(p.uv.xy==p.p.xy*.01f)){
            std::fprintf(stderr,"Invalid level triangle input in axis %d mesh %d\n",turn,kind);return {};
        }
    }
    return m;
}

struct Costs {
    unsigned submitted=0,failed=0,invalid=0;
    double ms=0;
    bool finish(id<MTLCommandBuffer> cmd){
        [cmd commit]; [cmd waitUntilCompleted]; ++submitted;
        const bool ok=cmd.status==MTLCommandBufferStatusCompleted;
        if(!ok){NSLog(@"GPU command failed %@",cmd.error);++failed;}
        const double a=cmd.GPUStartTime,b=cmd.GPUEndTime;
        if(!(std::isfinite(a)&&std::isfinite(b)&&a>0&&b>=a))++invalid;
        else ms+=(b-a)*1000.;
        return ok;
    }
    ~Costs(){printf("All GPU submissions %u, %.6f ms total, %u invalid timings, %u failed\n",
                    submitted,ms,invalid,failed);}
};

struct Stat {
    double sq=0,peak=0;
    unsigned count=0;
    void add(double v){sq+=v*v;++count;peak=std::max(peak,std::abs(v));}
    double rms() const {return count?std::sqrt(sq/count):0.;}
};
struct Pixel {H4 ink,field;};
static float luma(const Pixel& p){
    return .2126f*float(p.ink.x)+.7152f*float(p.ink.y)+.0722f*float(p.ink.z);
}
struct Compare {
    Stat pigment,normal,rough,delta,phase,contrast;
    unsigned bad=0;
    void read(const Pixel& a,const Pixel& b,const Pixel* prev,const Pixel* left){
        if(float(a.ink.w)!=1.f){++bad;return;}
        for(int k=0;k<4;++k)if(!std::isfinite(float(a.ink[k]))||
                              !std::isfinite(float(a.field[k]))){++bad;return;}
        for(int k=0;k<3;++k)pigment.add(float(a.ink[k])-float(b.ink[k]));
        for(int k=0;k<2;++k)normal.add(float(a.field[k])-float(b.field[k]));
        rough.add(float(a.field.z)-float(b.field.z));
        delta.add(float(a.field.w));
        if(prev)phase.add(luma(a)-luma(*prev));
        if(left)contrast.add(luma(a)-luma(*left));
    }
};

int main(int argc,char** argv) {
    if(argc!=4)return 2;
    @autoreleasepool {
        auto dev=MTLCreateSystemDefaultDevice();
        if(!dev)return 2;
        NSError* err=nil;
        auto source=[NSMutableString string];
        Costs cost;
        for(NSString* file in @[
            @"Game/Runtime/Shared.h", @"Game/Environment/SurveyWeight.h", @"Game/Graphs/Generated/GroundFilm.metal", @"Game/Lighting/Weather/Shelter.h",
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
)metal"]];
        NSString* glassPath=[[NSString stringWithUTF8String:argv[1]] stringByAppendingPathComponent:@"Game/Characters/Nell/Glass.metal"];
        auto glass=[NSString stringWithContentsOfFile:glassPath encoding:NSUTF8StringEncoding error:&err];
        auto probe=[NSString stringWithContentsOfFile:[NSString stringWithUTF8String:argv[3]] encoding:NSUTF8StringEncoding error:&err];
        if(!glass||!probe){ NSLog(@"Missing required shader %@",err);return 2; }
        NSRange begin=[glass rangeOfString:@"struct Vertex {"],end=[glass rangeOfString:@"struct Surface {"];
        if(begin.location==NSNotFound||end.location==NSNotFound||begin.location>=end.location||
           ![glass containsString:@"float2 uv [[centroid_perspective]];"]||
           ![glass containsString:@"const float2 planX=dfdx(a.planeCm.xy)"]){
            NSLog(@"Glass vertex or footprint contract changed");return 2;
        }
        [source appendString:[glass substringWithRange:NSMakeRange(begin.location,end.location-begin.location)]];
        [source appendString:probe];
        auto opts=[MTLCompileOptions new];
        opts.mathMode=MTLMathModeSafe;
        opts.mathFloatingPointFunctions=MTLMathFloatingPointFunctionsFast;
        auto lib=[dev newLibraryWithSource:source options:opts error:&err];
        if(!lib){ NSLog(@"%@",err);return 3; }
        auto setup=[dev newComputePipelineStateWithFunction:[lib newFunctionWithName:@"setup"] error:&err];
        auto buffer=[&](size_t bytes){return [dev newBufferWithLength:bytes options:MTLResourceStorageModeShared];};
        auto page=buffer(2572),dry=buffer(16),pool=buffer(4*sizeof(Entry));
        if(!page||!dry||!pool)return 4;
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
        auto queue=[dev newCommandQueue];
        if(!setup||!queue){NSLog(@"Setup pipeline %@",err);return 3;}
        auto init=[queue commandBuffer];
        auto enc=[init computeCommandEncoder];
        [enc setComputePipelineState:setup];
        [enc setBuffer:page offset:0 atIndex:0];
        [enc dispatchThreads:MTLSizeMake(32,1,1) threadsPerThreadgroup:MTLSizeMake(32,1,1)];
        [enc endEncoding];
        if(!cost.finish(init))return 5;
        printf("Setup GPU ms %.6f\n",cost.ms);
        bool pass=true;
        constexpr auto format=MTLPixelFormatRGBA16Float;
        auto target=[&](int samples){
            auto td=[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:format width:W height:H mipmapped:NO];
            td.usage=MTLTextureUsageRenderTarget;
            td.storageMode=samples==1?MTLStorageModeShared:MTLStorageModePrivate;
            if(samples>1){td.textureType=MTLTextureType2DMultisample;td.sampleCount=samples;}
            return [dev newTextureWithDescriptor:td];
        };
        const char* labels[cases]={"level","tag-only","split"};
        const char* names[methods]={"baseline","centre","coverage"};
        double times[2][methods][cases]={};
        puts("Linear RMS vs matching level quad, adjacent-phase luma RMS and lateral contrast. 1x coverage repeats the unchanged production path.");
        for(int t:{0,1}){
            id<MTLBuffer> vb[3]={},ib[3]={};
            NSUInteger nindex[3]={};
            for(int s=0;s<3;++s){
                auto m=geometry(t,s);
                nindex[s]=m.indices.size();
                if((s<2&&nindex[s]!=6)||(s==2&&nindex[s]<=6))return 4;
                vb[s]=[dev newBufferWithBytes:m.vertices.data() length:m.vertices.size()*sizeof(Vertex) options:MTLResourceStorageModeShared];
                ib[s]=[dev newBufferWithBytes:m.indices.data() length:m.indices.size()*sizeof(uint32_t) options:MTLResourceStorageModeShared];
                if(!vb[s]||!ib[s])return 4;
            }
            printf("Axis %c zero-height surveyed triangles %lu\n",t?'Y':'X',(unsigned long)nindex[2]/3);
            for(int samples:{1,4}){
                if(![dev supportsTextureSampleCount:samples])return 4;
                MTLSamplePosition defaults[4]={};
                [dev getDefaultSamplePositions:defaults count:samples];
                V2 positions[4]={};
                printf("Device %s %dx top-left XY",dev.name.UTF8String,samples);
                for(int j=0;j<samples;++j){
                    const auto v=defaults[j];
                    if(!(v.x>=0.f&&v.x<1.f&&v.y>=0.f&&v.y<1.f)){
                        puts(" invalid sample position");return 4;
                    }
                    positions[j]=V2{v.x,v.y};
                    for(int k=0;k<j;++k)if(simd_all(positions[k]==positions[j])){
                        puts(" repeated sample position");return 4;
                    }
                    printf(" (%.6f,%.6f)",v.x,v.y);
                }
                puts("");
                id<MTLRenderPipelineState> shader[2]={};
                for(int variant=0;variant<(samples==4?2:1);++variant){
                    auto pipeline=[MTLRenderPipelineDescriptor new];
                    pipeline.vertexFunction=[lib newFunctionWithName:@"patchVertex"];
                    pipeline.fragmentFunction=[lib newFunctionWithName:(variant?@"coverageRead":@"patchRead")];
                    pipeline.rasterSampleCount=samples;
                    pipeline.colorAttachments[0].pixelFormat=format;
                    pipeline.colorAttachments[1].pixelFormat=format;
                    shader[variant]=[dev newRenderPipelineStateWithDescriptor:pipeline error:&err];
                    if(!shader[variant]){NSLog(@"Coverage PSO %@",err);return 3;}
                }
                const int si=samples==4;
                for(float pitch:pitches)@autoreleasepool{
                    id<MTLTexture> multi[2]={};
                    if(samples>1){
                        multi[0]=target(samples);multi[1]=target(samples);
                        if(!multi[0]||!multi[1])return 4;
                    }
                    // Reuse identical attachments after each completed submission.
                    id<MTLTexture> outputs[phases][2]={};
                    for(int f=0;f<phases;++f)for(int j=0;j<2;++j){
                        outputs[f][j]=target(1);
                        if(!outputs[f][j])return 4;
                    }
                    std::vector<Pixel> pixels(N*phases*methods*cases);
                    std::vector<H4> channel(N);
                    auto at=[&](int method,int mode,int f){
                        return pixels.data()+N*((method*cases+mode)*phases+f);
                    };
                    double batch[methods][cases]={};
                    printf("Axis %c %dx footprint %.4f x %.4f cm, %d jitter phases per method and mesh\n",
                           t?'Y':'X',samples,pitch/6.f,pitch,phases);
                    for(int mode=0;mode<cases;++mode)for(int turn=0;turn<methods;++turn)@autoreleasepool{
                        // Rotate submission order to distribute first-use effects.
                        const int method=(turn+t+mode+int(pitch==pitches[1]))%methods;
                        const bool covered=method==2&&samples==4;
                        auto cmd=[queue commandBuffer];
                        for(int f=0;f<phases;++f){
                            const auto passDesc=[MTLRenderPassDescriptor renderPassDescriptor];
                            for(int a=0;a<2;++a){
                                auto dst=outputs[f][a];
                                auto color=passDesc.colorAttachments[a];
                                color.texture=samples>1?multi[a]:dst;
                                color.loadAction=MTLLoadActionClear;
                                color.clearColor=MTLClearColorMake(0,0,0,0);
                                color.storeAction=samples>1?MTLStoreActionMultisampleResolve:MTLStoreActionStore;
                                if(samples>1)color.resolveTexture=dst;
                            }
                            const auto c=centre(t);
                            const F4 draw[2]={{c.x,c.y,.5f*W*(pitch/6.f),.5f*H*pitch},
                                {2.f*offsets[f].x/W,2.f*offsets[f].y/H,float(t),float(method==1)}};
                            auto e=[cmd renderCommandEncoderWithDescriptor:passDesc];
                            [e setRenderPipelineState:shader[covered?1:0]];
                            [e setVertexBuffer:vb[mode] offset:0 atIndex:0];
                            [e setVertexBytes:draw length:sizeof(draw) atIndex:1];
                            [e setFragmentBuffer:page offset:0 atIndex:0];
                            [e setFragmentBuffer:pool offset:0 atIndex:1];
                            [e setFragmentBuffer:dry offset:0 atIndex:2];
                            if(covered)[e setFragmentBytes:positions length:sizeof(positions) atIndex:4];
                            else [e setFragmentBytes:draw length:sizeof(draw) atIndex:3];
                            for(id<MTLTexture> r in tex)[e useResource:r usage:MTLResourceUsageRead stages:MTLRenderStageFragment];
                            [e drawIndexedPrimitives:MTLPrimitiveTypeTriangle indexCount:nindex[mode] indexType:MTLIndexTypeUInt32 indexBuffer:ib[mode] indexBufferOffset:0];
                            [e endEncoding];
                        }
                        const double begin=cost.ms;
                        if(!cost.finish(cmd))return 5;
                        batch[method][mode]=cost.ms-begin;
                        times[si][method][mode]+=batch[method][mode];
                        for(int f=0;f<phases;++f)for(int a=0;a<2;++a){
                            Pixel* dst=at(method,mode,f);
                            [outputs[f][a] getBytes:channel.data() bytesPerRow:W*sizeof(H4) fromRegion:MTLRegionMake2D(0,0,W,H) mipmapLevel:0];
                            for(int i=0;i<N;++i)(a==0?dst[i].ink:dst[i].field)=channel[i];
                        }
                    }
                    Compare compare[methods][cases]{};
                    for(int method=0;method<methods;++method)for(int mode=0;mode<cases;++mode){
                        auto& v=compare[method][mode];
                        const bool covered=method==2&&samples==4;
                        Stat versus;
                        for(int f=0;f<phases;++f){
                            const auto* dst=at(method,mode,f);
                            const auto* base=at(method,0,f);
                            const auto* original=at(0,mode,f);
                            for(int i=0;i<N;++i){
                                v.read(dst[i],base[i],f?at(method,mode,f-1)+i:nullptr,i%W?dst+i-1:nullptr);
                                if(covered&&!(float(dst[i].field.w)>=1.f&&float(dst[i].field.w)<=4.f))++v.bad;
                                versus.add(luma(dst[i])-luma(original[i]));
                            }
                        }
                        printf("%-8s %-9s gpu_ms %.6f rgb %.8f normal %.8f rough %.8f %s %.6f phase %.8f contrast %.8f vs_baseline %.8f invalid %u\n",
                               names[method],labels[mode],batch[method][mode],v.pigment.rms(),v.normal.rms(),v.rough.rms(),
                               covered?"lanes_rms":"shift_cm",v.delta.rms(),v.phase.rms(),v.contrast.rms(),versus.rms(),v.bad);
                        if(v.bad||v.delta.count!=N*phases||!(v.contrast.rms()>0))pass=false;
                        if(method==2&&samples==1&&versus.peak!=0.){puts("1x control changed");pass=false;}
                        if(mode==1&&(v.pigment.peak||v.normal.peak||v.rough.peak)){
                            printf("Tag-only control changed RGB %.8g normal %.8g rough %.8g\n",v.pigment.peak,v.normal.peak,v.rough.peak);
                            pass=false;
                        }
                    }
                    if(samples==4){
                        if(!(compare[0][2].delta.rms()>compare[0][0].delta.rms())){puts("No centroid excitation");pass=false;}
                        if(!(compare[2][2].delta.rms()<compare[2][0].delta.rms())){puts("No partial masks measured");pass=false;}
                        const auto& v=compare[2][2];
                        const auto& b=compare[0][2];
                        printf("Coverage vs baseline split RMS ratios RGB %.6f phase %.6f contrast %.6f GPU %.6f\n",
                               v.pigment.rms()/b.pigment.rms(),v.phase.rms()/b.phase.rms(),
                               v.contrast.rms()/b.contrast.rms(),batch[2][2]/batch[0][2]);
                    }
                }
            }
        }
        for(int si=0;si<2;++si)for(int method=0;method<methods;++method){
            const auto& m=times[si][method];
            printf("Cost %dx %-8s draws %d GPU ms level %.6f tag %.6f split %.6f all %.6f\n",
                   si?4:1,names[method],4*cases*phases,m[0],m[1],m[2],m[0]+m[1]+m[2]);
        }
        pass=pass&&!cost.failed&&!cost.invalid&&cost.submitted==1+8*methods*cases;
        printf("Input, coverage and control checks %s. The RMS and cost measurements decide suitability separately.\n",pass?"passed":"failed");
        return pass?0:1;
    }
}
