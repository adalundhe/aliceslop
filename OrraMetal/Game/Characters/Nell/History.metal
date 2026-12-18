// Reversible Karis/Lottes tone compression keeps Catmull-Rom negative lobes
// from ringing into dark/bright halos around high-radiance lamps and glints
// while preserving near-identity reconstruction in low and mid tones.
inline float3 toTonemapped(float3 c) {
    const float3 p=max(c,0.f);
    return p/(1.f+max(p.r,max(p.g,p.b)));
}
inline float3 fromTonemapped(float3 t) {
    const float3 p=max(t,0.f);
    return p/max(1.f-max(p.r,max(p.g,p.b)),1e-4f);
}
// Reconstruct scene-linear history at fractional pixel coordinates. The
// inner pair of cubic basis weights can share a hardware bilinear tap.
// Keep the four axial lobes, normalizing after omitting the four corners.
// Depth is independent of color and uses a bilinear footprint for rejection.
float3 reconstructHistory(texture2d<float> source,float2 at,float2 px) {
    constexpr sampler linearEdge(filter::linear,address::clamp_to_edge);
    float2 f=fract(at-.5f);
    float2 low=at-f;
    float2 side=-.5f*f*(1.f-f);
    float2 pair=1.f-side;
    float2 centre=low+f*(.5f+f*(2.f-1.5f*f))/pair;
    float2 uv=centre*px;
    float2 l=(low-1.f)*px, h=(low+2.f)*px;
    float2 neg=side*pair.yx;
    float3 s0=toTonemapped(source.sample(linearEdge,uv).rgb);
    float3 s1=toTonemapped(source.sample(linearEdge,float2(l.x,uv.y)).rgb);
    float3 s2=toTonemapped(source.sample(linearEdge,float2(h.x,uv.y)).rgb);
    float3 s3=toTonemapped(source.sample(linearEdge,float2(uv.x,l.y)).rgb);
    float3 s4=toTonemapped(source.sample(linearEdge,float2(uv.x,h.y)).rgb);
    float3 src=s0*(pair.x*pair.y)+s1*((1.f-f.x)*neg.x)+s2*(f.x*neg.x)+
               s3*((1.f-f.y)*neg.y)+s4*(f.y*neg.y);
    float3 mapped=max(float3(0.f),src/(1.f-side.x*side.y));
    // Bound tone-compressed overshoot so high-luminance peaks cannot approach
    // the inverse singularity while preserving midtone Catmull-Rom sharpness.
    float3 hi=max(s0,max(max(s1,s2),max(s3,s4)));
    float peakIn=max(hi.r,max(hi.g,hi.b));
    float limit=min(1.25f*peakIn/(1.f+.25f*peakIn),.9999f);
    float peakOut=max(mapped.r,max(mapped.g,mapped.b));
    if(peakOut>limit)mapped*=limit/peakOut;
    return fromTonemapped(mapped);
}

// Thin features lose contrast whenever a grid sample lands between texels.
// Reduce trust in repeated interpolation only for moving, high-contrast
// neighborhoods. Integer translation and still edges keep their history.
float resampleConfidence(float2 motion,float3 lo,float3 hi){
    constexpr float3 luma=float3(.2126f,.7152f,.0722f);
    float2 phase=abs(motion-round(motion));
    float error=max(phase.x,phase.y);
    float contrast=dot(hi-lo,luma)/(.002f+dot(hi,luma));
    return 1.f-.54f*smoothstep(.022f,.27f,error)*smoothstep(.13f,.56f,contrast);
}


// Detect coherent changes of incident light during slow motion. A new
// source or a sliding shadow changes local energy even when the receiver
// has no motion vector. Samples and thresholds are scene-linear.
float lightingResponse(texture2d<float> previous,float2 old,float2 px,float4 region,
                       float3 current,float3 history,float3 lo,float3 hi){
    constexpr float3 luma=float3(.2126f,.7152f,.0722f);
    constexpr sampler linearEdge(filter::linear,address::clamp_to_edge);
    float difference=dot(current-history,luma);
    float mean=dot(region,float4(.25f));
    float contrast=dot(hi-lo,luma);
    float tolerance=.00048f+.024f*mean+.065f*contrast;
    if(abs(difference)<tolerance)return 0.f;
    float2 d=.848528f*px;
    float2 e=float2(-d.x,d.y);
    // Corners in the same order as the current diagonal samples.
    float4 before=float4(dot(previous.sample(linearEdge,old+d).rgb,luma),
                         dot(previous.sample(linearEdge,old+e).rgb,luma),
                         dot(previous.sample(linearEdge,old-d).rgb,luma),
                         dot(previous.sample(linearEdge,old-e).rgb,luma));
    float4 delta=(region-before)*sign(difference);
    // The mean of the two weakest quadrants discounts a thin feature
    // crossing one edge or a single jittered highlight. A hard shadow
    // cast over the entire region still responds in a single frame.
    float4 low=min(delta,delta.zwxy);
    float floorPair=min(min(delta.x+delta.z,delta.y+delta.w),low.x+low.y)*.5f;
    float drift=mix(floorPair,dot(delta,float4(.25f)),.28f);
    float signal=smoothstep(tolerance*.7f,2.3f*tolerance,min(drift,abs(difference)));
    float isolated=smoothstep(.68f,1.4f,contrast/(.003f+mean));
    return signal*(1.f-.92f*isolated);
}
