constant bool orraHasDischarge [[function_constant(10)]];
// Exact opaque-triangle traversal on both backends. One shaded return.
// Input position and lengths are in centimetres relative to the render origin.
inline float moonLight(float3,float3,constant View&,constant LocalShadows&,depth2d<float>,depth2d<float>);
float2 windowLight(float3,float3,bool,constant View&,depth2d<float>,constant LocalShadows&,depth2d<float>);
namespace secondary {
inline float3 emission(thread const OrraRayHit& h,float cone){
    if(!any(h.emission>0.f))return 0.f;
    if(h.material!=45u)return h.emission;
    float2 phase=abs(fract(h.uv*float2(2.2f,2.6f)+.5f)-.5f);
    float2 footprint=clamp(cone*float2(.022f,.026f),.001f,1.f);
    float2 opacity=1.f-smoothstep(bake::LeadHalfWidth-.5f*footprint,bake::LeadHalfWidth+.5f*footprint,phase);
    float strips=1.f-(1.f-2.f*bake::LeadHalfWidth)*(1.f-2.f*bake::LeadHalfWidth);
    float lead=mix(max(opacity.x,opacity.y),strips,smoothstep(9.f,40.f,cone));
    bool bulb=dot(h.emission,h.emission)>=bake::BulbThreshold*bake::BulbThreshold*dot(h.base,h.base);
    return h.emission*bake::GritMean*(bulb?.86f:bake::ConvectionMean*(1.f-bake::LeadOpacity*lead));
}

// Do not trace a second mirror at the hit. Evaluate low frequency diffuse
// light plus emitted radiance, using the same district, sun and pane maps.
inline float3 radiance(thread const OrraRayHit& h,float3 ray,float spread,constant DistrictMedia& glass,
    constant View& v,constant LocalShadows& maps,depth2d<float> moon,depth2d<float> nearMoon,
    depth2d<float> windowMap,depth2d<float> nearWindow,texture3d<half> indirect,const device uint* transfer,texture3d<float> heavens,
    const device uint* grid,const device ushort* ids,const device float4* fixtures,
    texture2d<ushort> gasMap,depth2d<float> stroke,texture2d<half> districtCover){
    float3 p=h.position;
    float3 n=dot(h.normal,ray)<0.f?h.normal:-h.normal;
    const bool luminous=h.material==45u&&h.casementRecord==0u&&any(h.emission>0.f);
    const float gain=fixture::serviceGain(fixtures,maps.fixtureCount,maps.serviceOffset,h.emitter);
    if(luminous&&gain==1.f)return emission(h,h.distanceCm*spread);
    const auto broadLight=daylight::sample(indirect,heavens,transfer,p,n,(h.material&0x10000u)?float3(0):
        daylight::receiverOffset(h.material,dot(h.geometric,ray)<0.f?h.geometric:-h.geometric));
    if(h.casementRecord!=0u){
        const uint code=h.casementRecord>>24u;
        const float metric=float(h.casementRecord&0xffffffu);
        const bool lit=any(h.emission>0.f);
        const auto room=casement::decode(code,metric,lit);
        const float angle=abs(dot(ray,h.geometric));
        const float2 arc=h.distanceCm*spread/(max(.1f,angle)*float2(room.width,room.height));
        const float3 sky=(1.f-smoothstep(100.f,410.f,-p.z))*air::ambient(n.z,v)*daylight::skyReturn(broadLight,v);
        const float3 image=casement::interior(code,metric,float2(h.site),arc,h.base,lit?.96f:0.f,-ray,h.geometric,sky);
        // A single return does not recurse into another reflection.
        const auto face=transport::dielectric(angle,1.f/glass.glassIor.w);
        const float3 pass=exp(-glass.glassIor.rgb*(glass.bedThickness.w/max(.02f,face.cosT)));
        float3 outLight;
        for(uint channel=0;channel<3;++channel)
            outLight[channel]=image[channel]*transport::plate(face.reflection,pass[channel]).transmission;
        return outLight;
    }
    float3 self=emission(h,h.distanceCm*spread);
    float exterior=1.f-smoothstep(100.f,410.f,-p.z);
    float sky=moonLight(p,n,v,maps,moon,nearMoon);
    float3 flux=(.18f+.75f*exterior)*(.68f+.32f*sky)*air::ambient(n.z,v)*daylight::skyReturn(broadLight,v);
    flux+=exterior*sky*saturate(dot(n,v.moonDirection.xyz))*v.direct.rgb;
    if(orraHasDischarge&&v.bolt.w>0.f){
        auto light=storm::sampleLight(p,n,v,maps,stroke,districtCover,broadLight.access);
        flux+=light.skylight+light.key*saturate(dot(n,v.bolt.xyz));
    }
    flux+=broadLight.gas;
    const float3 winDelta=v.windowSource.xyz-p;
    const float winCos=dot(n,winDelta);
    if(v.windowSource.w>0.f&&winCos>0.f){
        float2 panel=windowLight(p,n,false,v,windowMap,maps,nearWindow);
        if(panel.x>0.f)flux+=panel.x*panel.y*v.windowTint.rgb*(winCos*rsqrt(max(dot(winDelta,winDelta),1e-8f)));
    }
    uint2 range=fine::range(grid,p);
    float3 gasFlux=0.f;
    for(uint j=range.x;j<range.y;++j){
        uint slot=ids[j];
        float4 lamp=fixtures[slot];
        float3 d=lamp.xyz-p;
        float d2=dot(d,d),cosine=dot(n,d);
        if(cosine<=0.f||d2>=float(LightReachCm*LightReachCm)||abs(d.z)>=bake::GasHeightEndCm)continue;
        float inv=rsqrt(max(d2,.0001f));
        const float4 optic=fixture::read(fixtures,maps.fixtureCount,slot);
        const float4 beam=fixture::direction(fixtures,maps.fixtureCount,slot);
        gasFlux+=optic.xyz*fixture::outgoing(beam,-d*inv)*bake::gasRadiance(d2,abs(d.z),lamp.w)*
                 cosine*inv*gas::access(gasMap,slot,-d);
    }
    flux+=.48f*gasFlux;
    // A cold mantle still reflects incident light. Keep the original
    // fully lit endpoint and transfer the unlit area to the base.
    if(luminous)return self*gain+h.base*flux*(1.f-gain);
    return self+h.base*flux;
}

// A query never changes the direct lamp or sun lobe at the primary surface.
// At the end of the local acceleration window, return to the same ambient field
// as a miss, with both camera distance and ray length accounted for.
struct Result {
    float3 light;
    float3 virtualPoint;
    float weight;
};
inline Result reflectField(thread const OrraRayHit& hit,float3 p,float3 n,float3 sky,
                            float3 incoming,float strength,float rough,float limit){
    if(!hit.valid)return {sky,p,0.f};
    float fade=1.f-smoothstep(.68f*limit,limit,hit.distanceCm);
    // A distant sharp image cannot represent a wide reflected cone.
    float spread=hit.distanceCm*rough*rough;
    float gain=strength*fade/(1.f+.006f*spread);
    float3 image=hit.position-2.f*dot(hit.position-p,n)*n;
    return {mix(sky,incoming,gain),image,gain};
}

// Single-scattering paths, with an independent finite chord for
// direct light, skylight and a source inside the medium. Optional foam
// is a surface coverage term. Never count it as extra in-water light.
inline float3 river(float3 substrate,float depthCm,float3 T,float3 tint,float3 fill,float open,
                    float3 incoming,constant DistrictMedia& m,constant View& v,storm::Irradiance pulse){
    const float eta=1.f/m.scatterIor.w;
    const float3 sigma=m.scatterIor.rgb+m.lossPhase.rgb+m.molecular.rgb;
    const auto c=water_column::column(sigma,m.scatterIor.rgb,substrate,saturate(tint),depthCm,-T.z);
    float3 value=(fill+pulse.skylight)*water_column::sky(c,m.window);
    if(open>0.f)
        value+=open*v.direct.rgb*water_column::beam(c,v.moonDirection.xyz,T,eta,m.lossPhase.w);
    if(orraHasDischarge&&v.bolt.w>0.f)
        value+=pulse.key*water_column::beam(c,v.bolt.xyz,T,eta,m.lossPhase.w);
    if(any(incoming>0.f))
        value+=incoming*(eta*eta)*water_column::beer(c.tau,1.f/c.view);
    return value;
}
inline float3 paneWeights(float3 attenuation,float face,thread float3& reflection){
    float3 transmission;
    for(uint i=0;i!=3;++i){
        auto slab=transport::plate(face,attenuation[i]);
        reflection[i]=slab.reflection;
        transmission[i]=slab.transmission;
    }
    return transmission;
}
} // namespace secondary

