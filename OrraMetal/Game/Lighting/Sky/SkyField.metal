// Gas and sky irradiance share the same visible donors. The gas field
// can be a single zero texel. Structural sky visibility also applies to
// the dynamic-only path. Distances use the district render origin in cm.
namespace daylight {
// A liquid receiver does not carve a wall in the transport grid
// (City::opaqueForGas). A masonry offset can move it across the
// underside of a low overhang or out of a shallow drain entirely.
inline float3 receiverOffset(uint material,float3 geometric){
    return material==48u?float3(0.f):geometric;
}
struct Incident {
    float3 gas;
    float access,skyMean;
};
// Sum repeated diffuse wall returns using the ratio of the current
// ground and hemisphere irradiance. This environment estimate keeps
// a change of receiver material from changing the enclosure.
inline float skyReturn(Incident e,constant View& v){
    const float3 y=float3(.212639f,.715169f,.072192f);
    const float rho=saturate(dot(air::ambient(-1.f,v),y)/max(1.e-6f,dot(air::ambient(1.f,v),y)));
    const float a=rho*e.skyMean;
    return e.access+(1.f-e.access)*(a/max(1.e-6f,(1.f-rho)+a));
}

inline Incident sample(texture3d<half> lamps,texture3d<float> heavens,const device uint* visibility,
                       float3 p,float3 normal,float3 geometric=float3(0.f)){
    constexpr sampler energy(coord::normalized,address::clamp_to_zero,filter::linear);
    constexpr sampler moments(coord::normalized,address::clamp_to_edge,filter::linear);
    constexpr float3 size=float3(bake::Width,bake::Width,bake::Height);
    const float3 cell=p*(1.f/float(bake::PitchCm));
    const float3 edge=.5f*size-abs(cell);
    const float fade=saturate(min(edge.x,edge.y)*.125f)*saturate(edge.z);
    if(fade<=0.f)return {float3(0.f),1.f,1.f};
    // Move only structural samples into the receiving half-space.
    // An actor against a wall keeps its measured position.
    const float3 uvw=bake::lookup::coordinates(cell,geometric);
    const float3 centre=uvw*size-.5f;
    const int3 lower=int3(floor(centre));
    const uint descriptor=bake::lookup::code(visibility,lower.x,lower.y,lower.z);
    float4 field=0.f,sky=0.f;
    const bool hybrid=lamps.get_width()!=1;
    if(!descriptor){
        sky=heavens.sample(moments,uvw,level(0.f));
        if(hybrid)field=float4(lamps.sample(energy,uvw,level(0.f)));
    }else{
        const float3 base=float3(lower)+.5f;
        const auto plan=bake::lookup::evaluate(visibility,descriptor,base,centre-float3(lower));
        for(uint i=0;i<plan.n;++i){
            const float4 tap=plan.tap[i];
            const float3 at=(base+tap.xyz)/size;
            sky+=tap.w*heavens.sample(moments,at,level(0.f));
            if(hybrid)field+=tap.w*float4(lamps.sample(energy,at,level(0.f)));
        }
    }
    // The gas alpha encodes its signed vertical first moment. The sky
    // channels are normalized visibility with no colour or exposure.
    const float mean=dot(field.rgb,float3(.2126f,.7152f,.0722f));
    const float response=clamp(1.f+2.f*normal.z*field.a/max(mean,.00001f),0.f,2.f);
    const float exposure=daylight::access(sky,normal);
    return {field.rgb*(fade*response),mix(1.f,exposure,fade),mix(1.f,sky.w,fade)};
}
}


