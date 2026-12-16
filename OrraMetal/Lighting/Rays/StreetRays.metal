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

// Vertex has exactly the same stride and offsets as Scene.hpp. Both
// intersectors return the original, unsorted primitive index.
struct OrraRayVertex { float4 p, n, c, uv; };
struct OrraRayNode {
    packed_float3 low; uint end;
    packed_float3 high; uint leaf;
};
struct OrraRayParcel {
    float4 offset;
    const device OrraRayVertex* vertices;
    const device uint* indices;
    const device OrraRayNode* nodes;
    const device uint* primitives;
    OrraRayNode root;
};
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
struct Candidate {
    float2 bary;
    float distance;
    uint instance, primitive;
    bool hit;
};

inline Candidate hardware(raytracing::instance_acceleration_structure structure,
                          float3 start,float3 direction,float nearCm,float farCm){
    raytracing::intersector<raytracing::triangle_data,raytracing::instancing> query;
    query.assume_geometry_type(raytracing::geometry_type::triangle);
    query.force_opacity(raytracing::forced_opacity::opaque);
    auto result=query.intersect(raytracing::ray(start,direction,nearCm,farCm),structure,0xffu);
    if(result.type!=raytracing::intersection_type::triangle || result.distance>=farCm)return {};
    return {result.triangle_barycentric_coord,result.distance,result.instance_id,result.primitive_id,true};
}

// Ray-aligned projection. A common shear for every triangle keeps shared
// edge tests symmetric. The dominant direction component cannot vanish.
struct Projection {
    uint x,y,z;
    float sx,sy,sz;
};
inline Projection alignRay(float3 d){
    float3 a=abs(d);
    uint z=a.x>a.y ? (a.x>a.z?0u:2u) : (a.y>a.z?1u:2u);
    uint x=(z+1u)%3u,y=(z+2u)%3u;
    return {x,y,z,d[x]/d[z],d[y]/d[z],1.f/d[z]};
}
inline float3 project(float3 p,Projection k){
    return {p[k.x]-k.sx*p[k.z],p[k.y]-k.sy*p[k.z],p[k.z]*k.sz};
}
inline float edge(float3 a,float3 b){
    return a.x*b.y-a.y*b.x;
}
inline void triangle(constant OrraRayParcel& cell,uint instance,uint primitive,float3 eye,
                     Projection k,float nearCm,thread Candidate& closest){
    const device uint* index=cell.indices+primitive*3u;
    float3 a=project(cell.vertices[index[0]].p.xyz-eye,k);
    float3 b=project(cell.vertices[index[1]].p.xyz-eye,k);
    float3 c=project(cell.vertices[index[2]].p.xyz-eye,k);
    float3 w=float3(edge(b,c),edge(c,a),edge(a,b));
    if(any(w<0.f)&&any(w>0.f))return;
    float det=w.x+w.y+w.z;
    if(det==0.f)return;
    float t=dot(w,float3(a.z,b.z,c.z))/det;
    if(t>nearCm&&t<closest.distance)closest={w.yz/det,t,instance,primitive,true};
}

inline void walk(constant OrraRayParcel& cell,uint i,float3 eye,Projection k,
                  float3 reciprocal,float nearCm,thread Candidate& closest){
    uint index=0u;
    OrraRayNode node=cell.root;
    const uint end=node.end;
    // First test all parcels in the constant table. Descend into
    // device memory only for the roots intersecting this ray.
    for(;;){
        float3 a=(float3(node.low)-eye)*reciprocal;
        float3 b=(float3(node.high)-eye)*reciprocal;
        float3 lo=min(a,b),hi=max(a,b);
        float entry=max(max(lo.x,lo.y),max(lo.z,nearCm));
        float exit=min(min(hi.x,hi.y),min(hi.z,closest.distance));
        if(entry>exit)index=node.end;
        else {
            ++index;
            uint count=node.leaf&15u,first=node.leaf>>4u;
            for(uint p=0;p<count;++p)
                triangle(cell,i,cell.primitives[first+p],eye,k,nearCm,closest);
        }
        if(index>=end)break;
        node=cell.nodes[index];
    }
}

// Preorder nodes store their first non-descendant. A missed subtree
// costs one jump without a per-ray stack. A padded slab admits boundary
// rays even at grazing incidence. Zero direction components use finite
// reciprocals so a boundary exactly at the eye never multiplies by Inf.
inline Candidate software(constant OrraRayDistrict& district,float3 start,float3 direction,
                          float nearCm,float farCm){
    Candidate closest={};
    closest.distance=farCm;
    Projection k=alignRay(direction);
    float3 reciprocal=copysign(1.f/max(abs(direction),1.e-24f),direction);
    for(uint i=0;i<district.count;++i){
        constant OrraRayParcel& cell=district.parcels[i];
        float3 eye=start-cell.offset.xyz;
        walk(cell,i,eye,k,reciprocal,nearCm,closest);
    }
    return closest;
}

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
    if(orraHardwareRays)c=orra_ray::hardware(structures,start,direction,nearCm,farCm);
    else c=orra_ray::software(district,start,direction,nearCm,farCm);
    if(c.hit&&isfinite(restZ)&&orra_ray::restTop(district.parcels[c.instance],c.primitive,restZ)){
        // The ray crosses a horizontal rest plane once. Resume in the
        // identical ray frame with a one-ULP bias, not a new near clip.
        float resume=nextafter(c.distance,INFINITY);
        if(!(resume<farCm))c={};
        else {
        if(orraHardwareRays)c=orra_ray::hardware(structures,start,direction,resume,farCm);
        else c=orra_ray::software(district,start,direction,resume,farCm);
        }
    }
    return resolveFixture(district,start,direction,nearCm,farCm,c);
}
