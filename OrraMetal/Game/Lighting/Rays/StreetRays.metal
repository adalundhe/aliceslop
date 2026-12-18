#include <metal_stdlib>
#include <metal_raytracing>
using namespace metal;

// Inputs and outputs are in the current render origin, in centimetres.
// Keep the optional AS entirely out of the software and disabled pipelines.
constant bool orraRaysEnabled [[function_constant(8)]];
constant bool orraHardwareRays [[function_constant(9)]];
#define ORRA_RAY_ARGUMENTS \
    constant OrraRayDistrict& orraDistrict [[buffer(12),function_constant(orraRaysEnabled)]], \
    raytracing::instance_acceleration_structure orraStructures [[buffer(13),function_constant(orraHardwareRays)]]
#define ORRA_RAY_SCENE orraDistrict, orraStructures

struct OrraRayHit {
    float3 position, normal, geometric;
    float3 base, emission;
    float2 uv;
    float distanceCm, roughness;
    uint material, casementRecord;
    half2 site;
    ushort emitter;
    bool valid, front;
};

#ifndef ORRA_ENGINE_RENDER_SCENE_RAY_INCLUDED
#include "Engine/Render/Rays/SceneRay.metal"
#endif

// Retain the host's submitted vertex, node and instance layout.
using OrraRayVertex = engine::render::rays::SceneVertex;
using OrraRayNode = engine::render::rays::SceneNode;
using OrraRayParcel = engine::render::rays::Instance;
struct OrraRayFixture {
    OrraRayParcel local;
    float3x3 localToDistrict;
};
struct OrraRayDistrict {
    uint count, rigidCount;
    OrraRayParcel parcels[16];
    OrraRayFixture rigid[16];
};
static_assert(sizeof(OrraRayVertex)==64 && sizeof(OrraRayNode)==32);
static_assert(sizeof(OrraRayParcel)==80 && sizeof(OrraRayFixture)==128 && sizeof(OrraRayDistrict)==3344);

namespace orra_ray {
using Candidate = ::engine::render::rays::Hit;
using ::engine::render::rays::alignRay;
using ::engine::render::rays::walk;

inline OrraRayHit surface(constant OrraRayParcel& cell,Candidate c,float3 start,float3 direction){
    const device uint* index=cell.indices+c.primitive*3u;
    OrraRayVertex a=cell.vertices[index[0]],b=cell.vertices[index[1]],d=cell.vertices[index[2]];
    float3 w=float3(1.f-c.bary.x-c.bary.y,c.bary);
    float4 n=a.n*w.x+b.n*w.y+d.n*w.z;
    float4 tint=a.c*w.x+b.c*w.y+d.c*w.z;
    float3 plane=cross(b.p.xyz-a.p.xyz,d.p.xyz-a.p.xyz);
    if(dot(plane,n.xyz)<0.f)plane=-plane;
    OrraRayHit h={};
    h.position=start+direction*c.distance;
    h.geometric=normalize(plane);
    h.normal=dot(n.xyz,n.xyz)>1.e-12f?normalize(n.xyz):h.geometric;
    h.base=tint.rgb;
    h.emission=tint.rgb*max(tint.a,0.f);
    h.uv=a.uv.xy*w.x+b.uv.xy*w.y+d.uv.xy*w.z;
    h.material=uint(a.p.w+.5f);
    if(h.material==45u&&a.uv.w<0.f)h.emitter=ushort(cell.offset.w-a.uv.w);
    if(h.material==45u&&a.uv.z<=-65536.f){
        const uint3 tags=uint3(-float3(a.uv.z,b.uv.z,d.uv.z));
        h.casementRecord=((tags.x>>16u)<<24u)|uint(a.uv.w);
        h.site=half2(float2(dot(w,float3((tags>>8u)&255u)),dot(w,float3(tags&255u)))/254.f);
    }
    h.roughness=n.w;
    h.distanceCm=c.distance;
    h.front=dot(direction,h.geometric)<0.f;
    h.valid=true;
    return h;
}
// Transmitted rays leave the primary skin, which is excluded by its
// own rest plane. No conventional centimetre bias belongs inside the
// open segment. It can be shorter than the usual .018 cm offset. Keep
// the existing far-end allowance for roundoff on the actual bed.
inline float2 bedInterval(float fillCm,float down,float limit){
    if(!(fillCm>0.f&&down>0.f&&limit>0.f))return 0.f;
    return float2(0.f,min(fillCm/down+.018f,limit));
}
// Only the primary water receiver moves. A crest refracts downward
// through the static proxy and a trough reflects upward through it.
// Identify that top by its authored plane. Other bodies, rims and
// geometry on either side of the interface remain valid receivers.
inline bool restTop(constant OrraRayParcel& cell,uint primitive,float restZ){
    const device uint* index=cell.indices+3u*primitive;
    const device OrraRayVertex& a=cell.vertices[index[0]];
    if(a.p.w!=48.f||a.n.z<=0.f)return false;
    float3 levels=float3(a.p.z,cell.vertices[index[1]].p.z,cell.vertices[index[2]].p.z)+cell.offset.z;
    return all(levels==levels.x)&&abs(levels.x-restZ)<=.001f;
}
} // namespace orra_ray

// The interval is open (nearCm,farCm), matching the Metal intersector.
// Both faces are visible. Choose the origin bias in the incident medium.
// Transform the ray once for each articulated fixture, preserving
// the metric near and far endpoints. Rigid fixtures must not contain
// horizontal liquid skins. Those remain owned by their parcel.
inline OrraRayHit resolveFixture(constant OrraRayDistrict& district,float3 start,
    float3 direction,float nearCm,float farCm,orra_ray::Candidate street){
    orra_ray::Candidate moving={};
    moving.distance=street.hit?street.distance:farCm;
    for(uint j=0;j<district.rigidCount;++j){
        constant auto& part=district.rigid[j];
        const float3x3 inverse=transpose(part.localToDistrict);
        const float3 ray=inverse*direction;
        const float3 at=inverse*(start-part.local.offset.xyz);
        const float3 reciprocal=copysign(1.f/max(abs(ray),1.e-24f),ray);
        orra_ray::walk(part.local,j,at,orra_ray::alignRay(ray),reciprocal,nearCm,moving);
    }
    if(moving.hit){
        constant auto& part=district.rigid[moving.instance];
        auto hit=orra_ray::surface(part.local,moving,start,direction);
        hit.geometric=part.localToDistrict*hit.geometric;
        hit.normal=part.localToDistrict*hit.normal;
        hit.front=dot(direction,hit.geometric)<0.f;
        return hit;
    }
    if(!street.hit)return {};
    return orra_ray::surface(district.parcels[street.instance],street,start,direction);
}

inline OrraRayHit orraTrace(constant OrraRayDistrict& district,
                            raytracing::instance_acceleration_structure structures,
                            float3 start,float3 direction,float nearCm,float farCm,
                            float restZ=INFINITY){
    if(!orraRaysEnabled)return {};
    float length2=dot(direction,direction);
    if(!(nearCm>=0.f&&farCm>nearCm&&length2>1.e-20f)||
       !all(isfinite(start))||!isfinite(length2)||!isfinite(farCm))return {};
    direction*=rsqrt(length2);
    orra_ray::Candidate c;
    if(orraHardwareRays)c=engine::render::rays::closest(structures,start,direction,nearCm,farCm);
    else c=engine::render::rays::closest(district.parcels,district.count,start,direction,nearCm,farCm);
    if(c.hit&&isfinite(restZ)&&orra_ray::restTop(district.parcels[c.instance],c.primitive,restZ)){
        // The ray crosses a horizontal rest plane once. Resume in the
        // identical ray frame with a one-ULP bias, not a new near clip.
        float resume=nextafter(c.distance,INFINITY);
        if(!(resume<farCm))c={};
        else {
        if(orraHardwareRays)c=engine::render::rays::closest(structures,start,direction,resume,farCm);
        else c=engine::render::rays::closest(district.parcels,district.count,start,direction,resume,farCm);
        }
    }
    return resolveFixture(district,start,direction,nearCm,farCm,c);
}
