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

// The CPU reads the same square locations and integrates the signed height field
// over the four sides. Neither probe includes plate normals in the slope metric.
kernel void patchSlope(const device float4* sites [[buffer(0)]],device float4* result [[buffer(1)]],
                       uint i [[thread_position_in_grid]]) {
    const float4 p=sites[i];
    const auto b=street::paving(p.xy,max(p.z,p.w));
    result[i]=float4(b.slope,b.missing,float(b.carriage));
}
