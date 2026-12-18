// Metal interpolation types Vertex, Out and Varying come directly from Glass.metal.
// Take the same measured X and Y steps but hold the height exactly at the datum.
vertex Out patchVertex(uint id [[vertex_id]],const device Vertex* mesh [[buffer(0)]],
                       constant float4* draw [[buffer(1)]]) {
    const Vertex a=mesh[id];
    Out o={};
    const float2 cm=a.p.xy-draw[0].xy;
    const float2 oriented=draw[1].z>0.f?cm:cm.yx;
    o.clip=float4(oriented/draw[0].zw+draw[1].xy,.5f,1.f);
    o.retained[0]=1.f;
    o.planeCm=o.world=a.p.xyz;
    o.n=a.n;
    o.c=a.c;
    o.uv=a.uv.xy;
    o.mat=a.p.w;
    o.piece=float2(0.f,a.uv.w);
    if(a.p.w==41.f&&a.uv.w==-3.f&&orra::survey::marked(a.uv.z)){
        o.piece.x=-4.f;
        o.supportWeight=orra::survey::weight(a.uv.z);
    }
    return o;
}
struct PatchOut { half4 ink [[color(0)]]; half4 field [[color(1)]]; };
fragment PatchOut patchRead(Varying a [[stage_in]],
                   constant orra::stockroom::SurfacePage& page [[buffer(0)]],
                   device const orra::stockroom::Resident* pool [[buffer(1)]],
                   device const float4* dry [[buffer(2)]],constant float4* draw [[buffer(3)]]) {
    constexpr sampler filterChart(filter::linear,mip_filter::linear,address::repeat);
    const float2 dx=dfdx(a.planeCm.xy),dy=dfdy(a.planeCm.xy);
    const float2 delta=a.planeCm.xy-a.world.xy;
    const float2 site=a.uv*100.f+(draw[1].w>0.f?delta:float2(0.f));
    const bool mapped=a.piece.x==-4.f;
    auto b=street::paving(site,max(length(dx),length(dy)));
    if(mapped)street::fit(b,a.supportWeight);
    float3 n=normalize(a.n.xyz);
    float rough=a.n.w;
    const float3 rgb=paintedCourse(dry,float3(a.world.xy,dry[0].z),dx,dy,1.333f,mapped,
                                   b,n,a.c.rgb,rough,page,pool,filterChart);
    return { half4(half3(rgb),1.h),half4(half2(n.xy),half(rough),half(length(delta))) };
}

// A pixel may straddle several triangles. For each fragment only integrate
// the lanes that triangle owns. The hardware resolve supplies count/4.
// The planar footprint is constant across the covered part in this fixture.
fragment PatchOut coverageRead(Varying a [[stage_in]],uint inMask [[sample_mask]],
                   constant orra::stockroom::SurfacePage& page [[buffer(0)]],
                   device const orra::stockroom::Resident* pool [[buffer(1)]],
                   device const float4* dry [[buffer(2)]],
                   constant float2* positions [[buffer(4)]]) {
    constexpr sampler filterChart(filter::linear,mip_filter::linear,address::repeat);
    const float2 dx=dfdx(a.planeCm.xy),dy=dfdy(a.planeCm.xy);
    const float pitch=max(length(dx),length(dy));
    const float2 delta=a.planeCm.xy-a.world.xy;
    const float2 chartCentre=a.uv*100.f+delta;
    const bool mapped=a.piece.x==-4.f;
    const uint mask=inMask & 15u;
    const uint lanes=popcount(mask);
    if(!lanes)return {};
    float4 response=0.f;
    float2 slopes=0.f;
    // One evaluation per active sample. Keep geometric fade at the whole
    // pixel pitch. Each plate sees one quarter of the footprint area.
    #pragma clang loop unroll(disable)
    for(uint i=0u;i<4u;++i){
        if(!(mask&(1u<<i)))continue;
        const float2 p=positions[i]-.5f;
        const float2 offset=p.x*dx+p.y*dy;
        auto b=street::paving(chartCentre+offset,pitch,false);
        if(mapped)street::fit(b,a.supportWeight);
        float3 n=normalize(a.n.xyz);
        float r=a.n.w;
        const float3 rgb=paintedSite(dry,float3(a.planeCm.xy+offset,dry[0].z),
                         .5f*dx,.5f*dy,1.333f,mapped,b,n,a.c.rgb,r,page,pool,filterChart);
        slopes+=n.xy/max(n.z,1.e-4f);
        const float alpha=r*r;
        response+=float4(rgb,alpha*alpha);
    }
    response/=float(lanes);
    const float3 normal=normalize(float3(slopes,float(lanes)));
    // The fourth diagnostic field reports mean active lanes after native
    // multisample resolve. Alpha still checks for gaps at the patch edges.
    return {half4(half3(response.xyz),1.h),
            half4(half2(normal.xy),half(sqrt(sqrt(response.w))),half(lanes))};
}
