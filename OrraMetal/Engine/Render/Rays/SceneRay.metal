#ifndef ORRA_ENGINE_RENDER_SCENE_RAY_INCLUDED
#define ORRA_ENGINE_RENDER_SCENE_RAY_INCLUDED

#include <metal_stdlib>
#if __METAL_VERSION__ >= 230
#include <metal_raytracing>
#endif

// Scene distances are centimetres. Callers supply a finite, normalized
// direction and an open interval in the same origin as the instances.
// A blocker has no surface attributes. Only closest hits supply a triangle.
namespace engine {
namespace render {
namespace rays {
using namespace metal;

// Either backend returns the original (unsorted) primitive index.
struct SceneVertex { float4 p, n, c, uv; };
struct SceneNode {
    packed_float3 low; uint end;
    packed_float3 high; uint leaf;
};
struct Instance {
    float4 offset;
    const device SceneVertex* vertices;
    const device uint* indices;
    const device SceneNode* nodes;
    const device uint* primitives;
    SceneNode root;
};

static_assert(sizeof(SceneVertex) == 64 && sizeof(SceneNode) == 32 && sizeof(Instance) == 80);

struct Hit {
    float2 bary;
    float distance;
    uint instance, primitive;
    bool hit;
};

#if __METAL_VERSION__ >= 230
template <bool instanced, class Query, class Structure>
inline auto trace(Query query,raytracing::ray line,Structure structure) {
    if constexpr(instanced)return query.intersect(line,structure,0xffu);
    else return query.intersect(line,structure);
}
// Primitive and instanced acceleration structures have different Metal
// result types. Traverse either with the same interval and hit contract.
template <bool stopAtBlocker, bool instanced, class Query, class Structure>
inline Hit hardware(Query query,Structure structure,float3 start,float3 direction,float nearCm,float farCm){
    query.assume_geometry_type(raytracing::geometry_type::triangle);
    query.force_opacity(raytracing::forced_opacity::opaque);
    query.accept_any_intersection(stopAtBlocker);
    const raytracing::ray line(start,direction,nearCm,farCm);
    auto result=trace<instanced>(query,line,structure);
    if(result.type!=raytracing::intersection_type::triangle || result.distance>=farCm || result.distance<=nearCm)return {};
    if(stopAtBlocker)return {{},0.f,0u,0u,true};
    uint instance=0u;
    if constexpr(instanced)instance=result.instance_id;
    return {result.triangle_barycentric_coord,result.distance,instance,result.primitive_id,true};
}

using SceneQuery=raytracing::intersector<raytracing::triangle_data,raytracing::instancing>;
inline Hit closest(raytracing::primitive_acceleration_structure structure,
                   float3 start,float3 direction,float nearCm,float farCm) {
    if(!(farCm>nearCm))return {};
    return hardware<false,false>(raytracing::intersector<raytracing::triangle_data>{},structure,start,direction,nearCm,farCm);
}

inline bool occluded(raytracing::instance_acceleration_structure structure,
                     float3 start,float3 direction,float nearCm,float farCm) {
    if(!(farCm>nearCm))return false;
    return hardware<true,true>(SceneQuery{},structure,start,direction,nearCm,farCm).hit;
}

inline Hit closest(raytracing::instance_acceleration_structure structure,
                         float3 start,float3 direction,float nearCm,float farCm) {
    if(!(farCm>nearCm))return {};
    return hardware<false,true>(SceneQuery{},structure,start,direction,nearCm,farCm);
}
#endif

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
inline void testTriangle(float3 a,float3 b,float3 c,uint instance,uint primitive,
                         float nearCm,thread Hit& closest){
    float3 w=float3(edge(b,c),edge(c,a),edge(a,b));
    if(any(w<0.f)&&any(w>0.f))return;
    float det=w.x+w.y+w.z;
    if(det==0.f)return;
    float t=dot(w,float3(a.z,b.z,c.z))/det;
    if(t>nearCm&&t<closest.distance)closest={w.yz/det,t,instance,primitive,true};
}

inline void triangle(constant Instance& cell,uint instance,uint primitive,float3 eye,
                     Projection k,float nearCm,thread Hit& closest){
    const device uint* index=cell.indices+primitive*3u;
    float3 a=project(cell.vertices[index[0]].p.xyz-eye,k);
    float3 b=project(cell.vertices[index[1]].p.xyz-eye,k);
    float3 c=project(cell.vertices[index[2]].p.xyz-eye,k);
    testTriangle(a,b,c,instance,primitive,nearCm,closest);
}

inline bool overlaps(float3 low,float3 high,float3 eye,float3 reciprocal,float nearCm,float farCm){
    float3 a=(low-eye)*reciprocal,b=(high-eye)*reciprocal;
    float3 lo=min(a,b),hi=max(a,b);
    return max(max(lo.x,lo.y),max(lo.z,nearCm))<=min(min(hi.x,hi.y),min(hi.z,farCm));
}

inline void walk(constant Instance& cell,uint i,float3 eye,Projection k,
                  float3 reciprocal,float nearCm,thread Hit& closest){
    uint index=0u;
    SceneNode node=cell.root;
    const uint end=node.end;
    // First test all instances in the constant table. Descend into
    // device memory only for the roots intersecting this ray.
    for(;;){
        if(!overlaps(node.low,node.high,eye,reciprocal,nearCm,closest.distance))index=node.end;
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
inline Hit closest(constant Instance* instances,uint count,
                         float3 start,float3 direction,
                          float nearCm,float farCm){
    if(!(farCm>nearCm))return {};
    Hit closest={};
    closest.distance=farCm;
    Projection k=alignRay(direction);
    float3 reciprocal=copysign(1.f/max(abs(direction),1.e-24f),direction);
    for(uint i=0;i<count;++i){
        constant Instance& cell=instances[i];
        float3 eye=start-cell.offset.xyz;
        walk(cell,i,eye,k,reciprocal,nearCm,closest);
    }
    return closest;
}

} // namespace rays
} // namespace render
} // namespace engine

#endif
