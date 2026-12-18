namespace casement {
inline float2 chart(float tag) {
    const uint k=uint(-tag);
    return float2((k>>8u)&255u,k&255u)/254.f;
}
inline float3 interiorDepth(uint code,float measured,float2 site,float2 footprint,float3 tint,
                            float gain,float3 V,float3 outward,float3 skyLight,thread float& outDepthCm){
    const Opening s=decode(code,measured,gain>0.f);
    const float3 right=float3(outward.y,-outward.x,0);
    // A parallel plate restores the external direction. The recess
    // starts at the second interface and is finite even on a ray miss.
    const float2 slope=-float2(dot(V,right),V.z)/max(.035f,abs(dot(V,outward)));
    const auto light=through(s,site.x,site.y,footprint.x*s.width,footprint.y*s.height,slope.x,slope.y);
    outDepthCm=light.depthCm;
    const float3 fill=light.window*float3(.108f,.095f,.078f)+light.jamb*float3(.050f,.031f,.021f)+
                      light.frame*float3(.018f,.022f,.017f);
    return tint*(gain*light.lamp)+skyLight*fill;
}
inline float3 interior(uint code,float measured,float2 site,float2 footprint,float3 tint,
                       float gain,float3 V,float3 outward,float3 skyLight){
    float ignoredDepth=0.f;
    return interiorDepth(code,measured,site,footprint,tint,gain,V,outward,skyLight,ignoredDepth);
}
}

