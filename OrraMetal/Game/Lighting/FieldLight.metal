// Radiance *conditional on a particle*. Physics owns the population,
// visibility against scene depth, and the projected optical coverage.
// Sampling at the centre keeps the cost independent of the sprite's area.
namespace field_light {
enum : uint { Rain=1, Condensate=2, Ash=3, Soot=4, Ember=5, Snow=6, Sleet=7, Dust=8, Spark=9 };

// Carrier output is emitter radiance in the same unexposed linear
// space as the other foreground emitters. The resolve owns exposure.
inline float3 carrierRadiance(float3 emittedRGB,float3 p,constant View& v){
    return clamp(mist(max(0.f,emittedRGB),p,v),0.f,192.f);
}
struct Grain {
    float3 tint;
    float g;
    float eta;
    transport::Drop drop;
};
inline uint slot(uint kind){
    return kind==Rain?15u:kind==Condensate?10u:kind==Snow?17u:
        kind==Sleet?18u:kind==Soot?9u:kind==Ember?16u:kind==Spark?7u:5u;
}
inline Grain medium(uint kind,constant OrraParticleCoefficients* optical){
    constant OrraParticleCoefficients& c=optical[slot(kind)];
    if(kind==Rain)return {float3(1),c.drop.meanCosine,1.f/c.attenuationIor.w,c.drop};
    // Unresolved airborne condensate scatters as a continuous distribution.
    // Distinct from the integrated geometric path through a resolved drop.
    if(kind==Condensate)return {float3(.995f),.82f,0.f,{}};
    // Char absorbs most of the incoming light. Keep the smoke chroma.
    float3 tint=kind==Soot?c.baseRough.rgb*.17f:c.baseRough.rgb;
    return {tint,c.asymmetry,0.f,{}};
}
inline float response(Grain grain, float cosine){
    float mu=clamp(cosine,-1.f,1.f);
    return grain.eta>0.f?transport::dropPhase(mu,grain.eta,grain.drop):
        .25f*transport::phaseRatio(mu,grain.g);
}
// Compact projectors for devices with independent per-vertex samplers.
// There is no surface receiver slope at an airborne scattering centre.
inline float projector(float4 h,depth2d<float> map,float fallback,float bias){
    if(h.w<=0.f||h.z<=0.f||h.z>=h.w)return fallback;
    const float edge=max(abs(h.x),abs(h.y))/h.w;
    if(edge>=1.f)return fallback;
    float energy=map.sample_compare(compare,toUV(h),h.z/h.w+bias,level(0.f));
    return mix(energy,fallback,smoothstep(.91f,1.f,edge));
}
inline float lamp(float3 p,float3 delta,uint slot,float weight,constant M4& projectorMatrix,
                  depth2d<float> depth,texture2d<ushort> gasMap){
    const float low=gas::access(gasMap,slot,-delta);
    if(weight<=0.f)return .48f*low;
    return mix(.48f*low,projector(projectorMatrix*float4(p,1.f),depth,low,.000035f),weight);
}
}
inline float3 fieldRadiance(uint kind,float3 p,float kelvin,constant View& v,constant LocalShadows& maps,
        depth2d<float> shadow,depth2d<float> windowMap,depth2d<float> moonMap,depth2d<float> other,
        texture3d<half> bounce,texture2d<ushort> gasMap,depth2d<float> stroke,texture2d<half> districtCover,
        constant OrraParticleCoefficients* optical,const device uint* transfer,texture3d<float> heavens){
    if(!kind||kind>field_light::Spark)return float3(0);
    const auto grain=field_light::medium(kind,optical);
    float3 along=unit(p-v.now.eyes.xyz);
    float accessible=shelter::exposure(districtCover,p,float3(0));
    float local=1.f-smoothstep(100.f,410.f,-p.z);
    float skyAccess=0.f;
    float solar=field_light::projector(v.moon*float4(p,1.f),moonMap,accessible,.000085f);
    bool lens=kind==field_light::Rain;
    float3 light=0.f;
    if(!lens){
        const auto broad=daylight::sample(bounce,heavens,transfer,p,float3(0));
        light=air::ambient(1.5f*along.z*grain.g,v)*((.18f+.75f*local)*(.68f+.32f*solar))*daylight::skyReturn(broad,v);
        skyAccess=broad.access;
        light+=broad.gas;
    }
    light+=local*solar*v.direct.rgb*field_light::response(grain,dot(along,v.moonDirection.xyz));
    if(v.bolt.w>0.f){
        float open=field_light::projector(maps.strike.projection*float4(p,1.f),stroke,accessible,.000085f);
        if(!lens)light+=local*daylight::cloudProjection(0.f,skyAccess)*maps.strike.cloud.rgb;
        const float key=lens?storm::compactDrop(maps.strike,along,grain.eta,grain.drop):
                             field_light::response(grain,dot(along,v.bolt.xyz));
        light+=local*open*maps.strike.incident.rgb*key;
    }
    if(v.windowSource.w>0.f){
        float3 d=v.windowSource.xyz-p;
        float4 h=v.windowShadow*float4(p,1.f);
        if(d.y>0.f&&h.w>WindowNearCm&&dot(d,d)<float(WindowReachCm*WindowReachCm)){
            float cm=length(d);
            float edge=max(abs(h.x),abs(h.y))/h.w;
            float gain=v.windowSource.w*windowPower(cm,d.y/cm,edge);
            light+=v.windowTint.rgb*gain*field_light::projector(h,windowMap,0.f,.000035f)*
                field_light::response(grain,dot(along,d)/cm);
        }
    }
    for(uint i=0;i<2;++i){
        float3 d=v.light[i].xyz-p;
        float d2=dot(d,d);
        if(d2>=float(LightReachCm*LightReachCm)||v.light[i].w<=0.f)continue;
        float access=i==0?field_light::lamp(p,d,maps.lampIDs[0],maps.weights.x,v.sun,shadow,gasMap):
            field_light::lamp(p,d,maps.lampIDs[1],maps.weights.y,maps.other,other,gasMap);
        if(access>0.f)
            light+=maps.optics[i].xyz*fixture::outgoing(maps.beam[i],-d*rsqrt(max(.0001f,d2)))*
                   gasRadiance(d2,abs(d.z),v.light[i].w)*access*
                   field_light::response(grain,dot(along,d)*rsqrt(max(.0001f,d2)));
    }
    if(lens)return clamp(light*air::segment(v.now.eyes.xyz,p,v).w,0.f,24.f);
    float3 thermal=field_light::incandescence(kelvin);
    return clamp(mist(thermal+light*grain.tint,p,v),0.f,192.f);
}
