// All lengths in the receiving chart are cm. Form the indentation
// gradient analytically. There are no discontinuous quad derivatives
// in the masked path, and weather sees the resulting dry substrate.
struct SurfaceSum {
    float3 state,gradient,emission;
    float4 pigment;
    float hotArea;
};
inline void addChart(const device SurfaceStamp& stamp,float3 p,float3 geometric,
                     thread SurfaceSum& value) {
    const float3 axis=stamp.normalDepthCm.xyz;
    const float facing=dot(geometric,axis);
    if(facing<=.55f)return;
    const float3 delta=p-stamp.centreRadiusCm.xyz;
    const float h=dot(delta,axis);
    if(abs(h)>=stamp.response.w)return;
    const float3 tangent=delta-axis*h;
    const float radius=stamp.centreRadiusCm.w;
    const float inv=1.f/(radius*radius);
    const float u=saturate(1.f-dot(tangent,tangent)*inv);
    const float match=smoothstep(.55f,.9f,facing)*
        (1.f-smoothstep(.65f,1.f,abs(h)/stamp.response.w));
    const float w=match*u*u;
    value.state+=stamp.response.xyz*w;
    if(w>0.f && stamp.response.z>0.f) {
        value.pigment+=float4(stamp.pigment.colorRough)*(stamp.response.z*w);
        if(any(stamp.pigment.glow.xyz>0.h)) {
            // The integral of the squared radial falloff is one third
            // of the disk area. Preserve projected area at low coverage.
            const float4 glow=3.f*w*float4(stamp.pigment.glow);
            value.emission+=glow.xyz;
            value.hotArea+=glow.w;
        }
    }
    value.gradient+=tangent*(4.f*stamp.normalDepthCm.w*match*u*inv);
}
inline float3 applySurface(const device SurfaceDraw& layers,uint owner,float3 p,float3 geometric,
                         thread float3& normal,thread float3& albedo,thread float& rough,
                         thread float& metallic) {
    SurfaceSum value{};
    if(layers.atlas.count) {
        const device chart_grid::Atlas& atlas=layers.atlas;
        const auto range=chart_grid::lookup(atlas,p,owner);
        if(range.first==range.last)return float3(0.f);
        for(uint i=range.first;i<range.last;++i){
            const uint code=atlas.codes[i];
            if(!chart_grid::belongs(range,code))break;
            const uint row=code&chart_grid::rowMask;
            if(atlas.frameSlot[row]==owner)
                addChart(atlas.rows[row],p,geometric,value);
        }
    } else {
        uint mask=surfaceCandidates(layers.page,p);
        mask&=owner==0u?layers.page.spare[0]:~layers.page.spare[0];
        if(mask==0u)return float3(0.f);
        while(mask!=0u){
            const uint row=ctz(mask);
            mask&=mask-1u;
            if(layers.frameSlot[row]==owner)
                addChart(layers.page.rows[row],p,geometric,value);
        }
    }
    if(!any(value.state>0.f))return float3(0.f);
    const float4 pigment=value.pigment.w>0.f?value.pigment/max(1.e-15f,value.state.z):layers.powder;
    normal=normalize(normal-(value.gradient-normal*dot(normal,value.gradient)));
    const auto changed=orra::graph::ContactFinish::evaluate({albedo,rough,metallic,
                    value.state.x,value.state.y,value.state.z,pigment.xyz,pigment.w});
    albedo=changed.albedo;
    rough=changed.roughness;
    metallic=changed.metallic;
    return value.emission/max(1.f,value.hotArea);
}
