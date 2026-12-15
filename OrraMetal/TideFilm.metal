// A moving water contact line is independent of the high-water stain.
// Sample the same grid as the moving skin, extending only a millimetre
// out of the actual face to disambiguate a coincident boundary.
// Return only the *additional* area of liquid, leaving any earlier
// precipitation and the dry part of the footprint to their own materials.
inline float shoreFilm(const device float4* water,float3 p,float datum,float3 geom,float pitch,float ior,
                      bool wood,thread float2& deposit,thread float3& n,thread float3& base,thread float& rough){
    const float3 anchor=float3(p.xy+.1f*geom.xy,datum);
    const float head=fluidGridAt(water,anchor).z;
    const float height=p.z-datum-head;
    const float grain=saturate(.68f*rough+.32f*saturate(7.f*(1.f-dot(n,geom))));
    const auto coat=orra::graph::ContactLine::evaluate({height,pitch,grain,wood});
    // Preserve any stronger coat already delivered by rain. A measured
    // head can wet a sheltered face and does not change the level of snow
    // above its reach. This narrow edge has no emission.
    const float extra=max(0.f,coat.coverage-deposit.x);
    const float wet=max(0.f,coat.pore-deposit.x);
    if(extra>0.f||wet>0.f){
        const float escape=1.f/(ior*ior);
        const float3 gain=escape/(1.f-saturate(base)*(1.f-escape));
        base*=mix(float3(1.f),gain,wet);
        rough=mix(rough,min(rough,.36f),wet);
        rough=mix(rough,min(rough,.17f),extra);
        n=normalize(mix(n,geom,.57f*extra));
        deposit.y*=1.f-coat.coverage;
        deposit.x+=extra;
    }
    return extra;
}
// Area-average the two dielectric returns. The porous zone above the
// immersed line darkens without gaining a second specular film.
inline float shoreReturn(float extra,float rainIndex,float fillIndex){
    const float a=(rainIndex-1.f)/(rainIndex+1.f);
    const float b=(fillIndex-1.f)/(fillIndex+1.f);
    return extra*(b*b-a*a);
}
