// The same blocks drive the hot and cold families. One lane transforms a
// trajectory, rejects it against the world and emits at most two triangles.
// No intermediate full-screen texture, appended queue or unstable draw order.
#include <metal_mesh>
constant bool measureField [[function_constant(22)]];
struct FieldPoint {
    float4 position [[position]];
    float4 basis [[flat]];       // screen midpoint and unit major axis
    float4 extent [[flat]];      // half sweep in px, filtered radii, real radius px
    float4 scale [[flat]];       // axial depth at midpoint, axial drift, tau gain, radius cm
    float4 flow [[flat]];        // rendered UV velocity, history, rain index or emitter temperature
    half4 light [[flat]];        // local radiance and family
    uint sampleID [[flat]];
};
namespace field_render {
using Mesh = metal::mesh<FieldPoint,void,128,64,metal::topology::triangle>;
struct Segment {
    
    float3 lightSample;
    float4 basis,extent,scale,flow;
};
inline float3 jitter(uint id) {
    return 2.f*float3(field_sample::unitSample(id),field_sample::unitSample(id+0x36ac4d31u),
                      field_sample::unitSample(id+0x8f1bbcdcu))-1.f;
}
inline bool prepare(const device FieldBatch& b,uint lane,constant View& v,
        const device float4* canopy,float4 chart,constant air_motion::History& wind,
        const device float* earlierK,thread Segment& out) {
    if(lane>=b.lanes)return false;
    using namespace field_light;
    const uint seed=field_sample::mixBits(b.seed+lane*0x9e3779b9u);
    const bool precip=b.volume==0u;
    const bool cloud=b.volume==1u;
    float3 dice=jitter(seed);
    if(cloud)dice=unit(dice)*field_sample::unitSample(seed^493u)*.83f;
    const bool runoff=b.volume==3u;
    const bool terminal=b.volume==5u;
    const bool movingLight=b.volume==4u||terminal;
    if(b.volume==2u||runoff)dice=0;
    float3 p=b.centre.xyz+b.centre.w*dice;
    float3 last=b.prior.xyz+abs(b.prior.w)*dice;
    float rank=b.grain.z;
    if(movingLight) {
        const auto parcel=carrier_cloud::material(b.seed,lane,b.lanes);
        dice=parcel.birth;
        rank=parcel.rank;
        p=b.centre.xyz+b.centre.w*carrier_cloud::transport(dice,b.grain.z);
        last=b.prior.xyz+abs(b.prior.w)*carrier_cloud::transport(dice,b.limits.w);
    }
    if(cloud||runoff){
        const float progress=field_sample::longitudinal(seed,lane,b.lanes);
        p+=progress*b.limits.xyz;
        last+=progress*b.sweep.xyz;
    }
    float r=b.grain.x;
    float fade=1.f;
    if(cloud&&b.sweep.w>0.f){
        const auto sample=::engine::physics::thermo::cloudSample(lane,b.lanes,uint(b.sweep.w),
                                                        b.grain.z,earlierK,uint(b.limits.w));
        rank=sample.kelvin;
        fade=sample.weight;
    }
    const float3 referencePoint=p;
    if(precip){
        // Domains belong to the corresponding rendered origins. Never
        // subtract a simulation delta from either endpoint.
        p=air_motion::advected(wind.now,p,r);
        last=air_motion::advected(wind.prior,last,r);
        float d=distance(p,v.now.eyes.xyz);
        if(d<=b.limits.x || d>=b.limits.w)return false;
        fade=smoothstep(b.limits.x,b.limits.y,d)*(1.f-smoothstep(b.limits.z,b.limits.w,d));
        if(fade<=0.f)return false;
    }
    float4 now=v.now.clip*float4(p,1.f);
    const float focal=v.now.eyes.w;
    const bool history=b.prior.w>0.f;
    float4 prev=v.prev.clip*float4(last,1.f);
    // Terminal centre is the actual last posed point. The last
    // contact can be earlier than this shutter close. Project that
    // point at its own camera time in the previous chart, even when
    // the two render origins differ. Never extend it past the hit.
    if(terminal){
        float4 earlier=v.prev.clip*float4(b.sweep.xyz+(p-b.centre.xyz),1.f);
        now=mix(now,earlier,b.grain.w);
        now.xy+=float2(2.f,-2.f)*v.strandLod.zw*now.w*b.grain.w;
    }
    const float nearCm=cameraNearCm(v.now.clip);
    const bool tracked=history && prev.w>cameraNearCm(v.prev.clip);
    const float t=(!cloud&&(tracked||terminal))?b.sweep.w:0.f;
    float4 shutter;
    if(cloud)shutter=now;
    else if(t>0.f)shutter=mix(now,prev,t);
    else{
        const float3 first=precip?air_motion::displaced(wind.now,referencePoint,b.sweep.xyz,-b.grain.w,r)
                                  :movingLight ? b.centre.xyz-b.sweep.xyz*b.grain.w+
                                     b.centre.w*carrier_cloud::transport(dice,b.grain.z-carrier_cloud::rate(b.seed)*b.grain.w)
                                 :runoff ? p+b.limits.xyz*min(1.f,b.limits.w*b.grain.w)
                                         :p-b.sweep.xyz*b.grain.w;
        shutter=v.now.clip*float4(first,1.f);
    }
    if(t>0.f)shutter.xy+=float2(2.f,-2.f)*v.strandLod.zw*shutter.w*t;
    if(max(now.w,shutter.w)<nearCm || min(now.w,shutter.w)+r<.01f)return false;
    // Retain the part of the shutter which is in front of the near plane.
    if(min(now.w,shutter.w)<nearCm){
        float part=(nearCm-now.w)/(shutter.w-now.w);
        const float4 cut=mix(now,shutter,part);
        if(now.w<nearCm){now=cut;fade*=1.f-part;}else{shutter=cut;fade*=part;}
    }
    float2 a=toUV(now)*v.viewport.xy,end=toUV(shutter)*v.viewport.xy;
    float z=(now.w+shutter.w)*.5f;
    float magnify=focal/z;
    float rp=r*magnify;
    if(rp<=0.f)return false;
    float2 trail=end-a;
    float l2=dot(trail,trail);
    float track=.5f*sqrt(l2);
    float2 along=l2>1.e-6f?trail*rsqrt(l2):float2(1,0);
    auto lens=drop_lens::footprint(r,z,v.focus.x,focal,v.viewport.w,.65f,nearCm);
    // The quartic marginal has variance 1/7 on [-1,1].
    // Match the blurred disc variance then normalize by both axes.
    const float natural=max(.85f,rp*lens.scale*sqrt(1.75f*(1.f-lens.soft/3.f)));
    float2 extent=precip
        ?field_sample::reconstruction(rp,b.grain.y*fade*magnify*magnify,track,natural)
        :natural;
    if(cloud)extent=max(float2(.85f),rp*float2(1.15f,.95f));
    if(b.kind==Ash || b.kind==Snow){
        // Flakes turn about a travelling axis. The pose affects apparent
        // area while the volume-equivalent physical radius stays fixed.
        float f=.23f+.77f*abs(cos(6.28f*dice.z+.031f*p.z));
        fade*=f;
        extent.y=max(.74f,extent.y*f);
    }
    float bound=max(extent.x,extent.y)*1.415f;
    if(any(max(a,end)+bound<0.f)||any(min(a,end)-bound>=v.viewport.xy))return false;
    if(precip){
        const float3 target=p+chart.xyz;
        const float back=-chart.w/max(.001f,length(b.sweep.xyz));
        const float3 start=air_motion::displaced(wind.now,referencePoint,b.sweep.xyz,back,r)+chart.xyz;
        if(rain_path::trace(canopy,start,target)<1.f)return false;
    }
    out.lightSample=p;
    out.basis=float4((a+end)*.5f,along);
    out.extent=float4(track,extent,rp);
    out.scale=float4(z,(shutter.w-now.w)*.5f,b.grain.y*magnify*magnify*fade/(extent.x*extent.y),r);
    float2 flow=tracked?toUV(prev)-toUV(now)+v.strandLod.zw:float2(0);
    bool paired=tracked && all(abs(flow)<=1.f) && all(toUV(prev)>=0.f) && all(toUV(prev)<=1.f);
    out.flow=float4(paired?flow:float2(0),float(paired),rank);
    return out.scale.z>0.f;
}
inline float4 vertexPosition(float2 p,constant View& v) {
    return float4((p/v.viewport.xy-.5f)*float2(2.f,-2.f),.5f,1.f);
}
inline void flag(device atomic_uint* marks,uint id,uint channel){
    atomic_fetch_or_explicit(&marks[(id>>5)*4u+channel],1u<<(id&31u),memory_order_relaxed);
}
}
[[mesh, max_total_threads_per_threadgroup(32)]]
void fieldMesh(field_render::Mesh mesh,
        uint2 group [[threadgroup_position_in_grid]],uint lane [[thread_index_in_threadgroup]],
        const device uint* schedule[[buffer(7)]],constant uint& firstGroup[[buffer(8)]],
        const device float4* canopy[[buffer(9)]],constant float4& chart[[buffer(10)]],
        const device float* earlierK[[buffer(11)]],
        const device FieldBatch* packets[[buffer(0)]],constant View& v[[buffer(1)]],
        constant LocalShadows& maps[[buffer(3)]],constant air_motion::History& wind[[buffer(4)]],constant OrraParticleCoefficients* optical[[buffer(5)]],
        device atomic_uint* marks[[buffer(6),function_constant(measureField)]],
        depth2d<float> shadow[[texture(0)]],depth2d<float> windowMap[[texture(1)]],
        depth2d<float> moonMap[[texture(2)]],depth2d<float> other[[texture(3)]],
        texture3d<half> bounce[[texture(6)]],texture2d<ushort> gasMap[[texture(9)]],
        depth2d<float> stroke[[texture(10)]],texture2d<half> districtCover[[texture(11)]],const device uint* transfer[[buffer(14)]],texture3d<float> heavens[[texture(42)]]){
    const uint work=firstGroup+group.x;
    const uint span=schedule[work];
    const device FieldBatch& b=packets[field_work::source(span)];
    const uint index=field_work::firstLane(span)+lane;
    field_render::Segment s;
    const uint keep=field_render::prepare(b,index,v,canopy,chart,wind,earlierK,s)?1u:0u;
    uint offset=simd_prefix_exclusive_sum(keep);
    uint count=simd_sum(keep);
    if(lane==0u)mesh.set_primitive_count(2u*count);
    if(!keep)return;
    FieldPoint item;
    item.basis=s.basis;
    item.extent=s.extent;
    item.scale=s.scale;
    item.flow=s.flow;
    // The particle illumination, the projected lens and the moment
    // table must all belong to the same optical material.
    if(b.kind==field_light::Rain)
        item.flow.w=optical[field_light::slot(b.kind)].attenuationIor.w;
    item.sampleID=work*32u+lane;
    if(measureField)field_render::flag(marks,item.sampleID,0u);
    float3 lit=(b.volume==4u||b.volume==5u)?field_light::carrierRadiance(carrier_cloud::spectrum(b.limits.xyz,s.flow.w),s.lightSample,v)
                    :fieldRadiance(b.kind,s.lightSample,s.flow.w,v,maps,shadow,windowMap,
                    moonMap,other,bounce,gasMap,stroke,districtCover,optical,transfer,heavens);
    item.light=half4(half3(lit),half(b.kind));
    const float2 axis=s.basis.zw;
    const float2 u=axis*(s.extent.x+s.extent.y);
    const float2 w=float2(-axis.y,axis.x)*s.extent.z;
    uint point=offset*4u,edge=offset*6u;
    for(uint k=0;k<4u;++k){
        item.position=field_render::vertexPosition(s.basis.xy+((k&1u)?u:-u)+((k&2u)?w:-w),v);
        mesh.set_vertex(point+k,item);
    }
    mesh.set_index(edge+0u,uchar(point+0u));mesh.set_index(edge+1u,uchar(point+1u));
    mesh.set_index(edge+2u,uchar(point+2u));mesh.set_index(edge+3u,uchar(point+2u));
    mesh.set_index(edge+4u,uchar(point+1u));mesh.set_index(edge+5u,uchar(point+3u));
}

fragment Traversed fieldScatter(FieldPoint q[[stage_in]],
        Traversed previousLayers,
        constant View& v[[buffer(1)]],constant M4& unproject[[buffer(2)]],
        device atomic_uint* marks[[buffer(6),function_constant(measureField)]],
        depth2d<float> sceneDepth[[texture(7)]],texture2d<float> sceneColor[[texture(8)]]){
    using namespace field_sample;
    float2 delta=q.position.xy-q.basis.xy, along=q.basis.zw;
    float2 tandem=float2(-along.y,along.x);
    float x=dot(delta,along)/q.extent.y,y=dot(delta,tandem)/q.extent.z;
    const float h=q.extent.x/q.extent.y;
    const float edge=grainKernel(y);
    if(edge<=0.f)discard_fragment();
    const float nearCm=cameraNearCm(v.now.clip);
    const float behind=depthCm(sceneDepth.read(uint2(q.position.xy)),v);
    // Clip the covered interval against the opaque plane, preserving a
    // visible head when the tail is behind an obstacle or vice versa.
    float lo=-1.f,hi=1.f;
    if(h>.00001f){lo=max(-1.f,(x-1.f)/h);hi=min(1.f,(x+1.f)/h);}
    if(lo>=hi)discard_fragment();
    float dz=q.scale.y;
    const uint kind=uint(q.light.w);
    const bool fog=kind==field_light::Condensate||kind==field_light::Soot||kind==field_light::Dust;
    const float volume=q.scale.w;
    const float limit=behind+volume-q.scale.x;
    if(abs(dz)>.0001f){
        if(dz>0.f)hi=min(hi,limit/dz);else lo=max(lo,limit/dz);
    }else if(limit<=0.f)discard_fragment();
    if(lo>=hi)discard_fragment();
    const float halfInterval=.5f*(hi-lo);
    const float midpoint=.5f*(hi+lo);
    const float z=max(nearCm,q.scale.x+dz*midpoint);
    // Use axial extent to soften cloud intersections. A particle with
    // no support in front of the surface contributes no colour or history.
    float part=saturate(.5f+.5f*(behind-z)/max(.0001f,volume));
    if(fog)part=part*part*(3.f-2.f*part);
    float weight=trackDensity(x-h*midpoint,h*halfInterval)*halfInterval*edge;
    float tau=min(9.f,q.scale.z*weight*part);
    if(!(tau>1.e-7f))discard_fragment();
    if(measureField){
        field_render::flag(marks,q.sampleID,1u);
        if(tau>.003929278f)field_render::flag(marks,q.sampleID,2u);
        if(tau>.10536052f)field_render::flag(marks,q.sampleID,3u);
    }
    float3 lit=float3(q.light.xyz);
    if(kind==field_light::Rain){
        float2 uv=q.position.xy/v.viewport.xy;
        const float4 far=unproject*float4((uv-.5f)*float2(2,-2),0,1);
        const float3 ray=unit(far.xyz-v.now.eyes.xyz*far.w);
        const float2 offset=along*(x-h*midpoint)+tandem*y;
        lit=dropImage(lit,ray,uv,z,volume,q.extent.w,offset,along*(h*halfInterval),
                      v,sceneDepth,sceneColor,q.flow.w);
    }
    float alpha=1.f-exp(-tau);
    float w=alpha*max(.001f,exp(-.115f*max(0.f,z-v.focus.x+9.f)));
    float4 path=float4(tau,q.flow.xy*w,w*(z-v.focus.x)/32.f);
    const float halfDepth=volume+abs(dz)*halfInterval;
    return strata::place(previousLayers,float4(lit*w,w),path,q.flow.z>0.f,
                         v.focus.x,max(nearCm,z-halfDepth),min(behind,z+halfDepth));
}
