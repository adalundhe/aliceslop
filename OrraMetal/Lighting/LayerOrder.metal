// At a pixel with fibre, keep the weighted fibre sheet and two independent
// participating intervals, one either side of its actual axial depth.
// No image allocation per fragment. Attachments 2..5 stay on the tile.
// All contributors within an interval share the existing depth weighting.
// Untouched fibres and pixels without fibres keep the ordinary path.
struct Traversed {
    half4 pigment [[color(0)]];
    half4 mask [[color(1)]];
    half4 nearLight [[color(2)]];
    half4 nearPath [[color(3)]];
    half4 farLight [[color(4)]];
    half4 farPath [[color(5)]];
};
struct Ordered {
    half4 pigment [[color(0)]];
    half4 mask [[color(1)]];
};
namespace strata {
inline void include(thread half4& light,thread half4& path,float4 radiance,
                    float4 motion,float fraction,bool paired){
    if(fraction<=0.f)return;
    float w=float(light.w);
    float4 added=radiance*fraction;
    path=half4(layer_history::merge(float4(path),w,motion*fraction,added.w,paired));
    light+=half4(added);
}
// lo,hi are clipped to the camera and the resolved opaque receiver.
// Only the part of a finite interval between the eye and the fibres
// attenuates them. The remaining part stays visible through the gaps.
inline Traversed place(Traversed t,float4 radiance,float4 motion,bool paired,
                       float focusCm,float lo,float hi){
    if(t.mask.x<=0.h||t.pigment.w<=0.h){
        t.mask=half4(layer_history::merge(float4(t.mask),float(t.pigment.w),motion,radiance.w,paired));
        t.pigment+=half4(radiance);
        return t;
    }
    const float fibreCm=focusCm+32.f*float(t.mask.w)/float(t.pigment.w);
    const float span=max(.0001f,hi-lo);
    const float part=saturate((fibreCm-lo)/span);
    // Light slot 2 previously held the fibre tangent. Its companion,
    // slot 3, begins clear. A far-only contribution leaves it untouched.
    if(t.nearPath.x==0.h)t.nearLight=0.h;
    include(t.nearLight,t.nearPath,radiance,motion,part,paired);
    include(t.farLight,t.farPath,radiance,motion,1.f-part,paired);
    return t;
}
inline float opacity(float depth){
    return depth<.002f?depth*(1.f-.5f*depth):1.f-exp(-depth);
}
inline void append(half4 c,half4 m,float share,thread float3& rgb,thread float3& motion,thread bool& missing){
    if(share<=0.f||c.w<=0.h)return;
    float normalizeWeight=share/float(c.w);
    rgb+=float3(c.xyz)*normalizeWeight;
    motion+=float3(m.yzw)*normalizeWeight;
    missing=missing||layer_history::missing(float2(m.yz),float(c.w));
}
inline Ordered resolve(Traversed t){
    // Porter-Duff over, in radiant rather than display space. Apply the
    // exact same visible fractions to history as to radiance. No use of
    // an invalid rear motion if the rear is completely hidden.
    const float front=-float(t.nearPath.x),hair=float(t.mask.x),back=-float(t.farPath.x);
    const float a=opacity(front),b=(1.f-a)*opacity(hair);
    const float c=(1.f-a)*(1.f-opacity(hair))*opacity(back);
    float3 rgb=0.f,motion=0.f;
    bool missing=false;
    append(t.nearLight,t.nearPath,a,rgb,motion,missing);
    append(t.pigment,t.mask,b,rgb,motion,missing);
    append(t.farLight,t.farPath,c,rgb,motion,missing);
    const float weight=a+b+c;
    if(missing)motion.xy=2.f*weight;
    return {half4(float4(rgb,weight)),half4(float4(-(front+hair+back),motion))};
}
}
fragment Ordered orderVolumes(Traversed t){
    if(t.nearPath.x==0.h&&t.farPath.x==0.h)discard_fragment();
    return strata::resolve(t);
}

