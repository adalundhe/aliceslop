// The physics pass supplies the clipped chord, visible normal, interpolated
// position and motion. This file only transports light at that position.
// All units are linear radiance before exposure, world lengths in cm.
struct ParticleLight {
    float3 radiance;
    float opticalDepth;
};

// Immutable, dense GPU view built from the material UUIDs at load.
// Each slot has identical layout to lighting::Coefficients on the CPU.
struct OrraParticleCoefficients {
    float4 baseRough,attenuationIor,emissionMetal;
    float asymmetry;
    transport::Drop drop;
};
static_assert(sizeof(OrraParticleCoefficients)==64);
struct ParticleFinish {
    float3 albedo;
    float roughness;
    float metal;
    float ior;
    float3 extinction;
    float asymmetry;
    float3 emission;
    transport::Drop drop;
};
inline ParticleFinish particleFinish(constant OrraParticleCoefficients* optical,uint material,float wetness){
    constant auto& m=optical[material<19?material:0];
    const auto skin=orra::graph::ParticleOptics::evaluate({m.baseRough.xyz,m.baseRough.w,m.emissionMetal.w,
        wetness,m.attenuationIor.w,m.asymmetry});
    return {skin.albedo,skin.roughness,m.emissionMetal.w,m.attenuationIor.w,m.attenuationIor.xyz,
        m.asymmetry,m.emissionMetal.xyz,m.drop};
}


inline float3 particleResponse(ParticleFinish f,float3 n,float3 V,float3 L) {
    if(f.drop.innerPower>0.f)
        return float3(transport::dropPhase(-dot(V,L),1.f/f.ior,f.drop));
    if(f.asymmetry!=0.f)
        return .25f*f.albedo*transport::phaseRatio(clamp(-dot(V,L),-1.f,1.f),f.asymmetry);
    float nl=saturate(dot(n,L));
    if(nl<=0.f)return 0.f;
    float f0=f.ior>1.f?transport::dielectric(1.f,1.f/f.ior).reflection:.04f;
    float3 spec=distribution(n,L,V,f.roughness,mix(float3(f0),f.albedo,f.metal));
    return nl*(f.albedo*(1.f-f.metal)*(1.f-f0)+M_PI_F*spec);
}

inline float3 scatterParticle(ParticleFinish f,float3 p,float3 n,float3 V,
        constant View& v,constant LocalShadows& maps,depth2d<float> shadow,depth2d<float> windowMap,
        depth2d<float> moonMap,depth2d<float> other,depth2d<float> nearMoon,depth2d<float> nearWindow,
        texture3d<half> bounce,const device uint* transfer,texture3d<float> heavens,texture2d<ushort> gasMap,depth2d<float> stroke,texture2d<half> districtCover){
    // A drop integrates over its whole projected area. The tangent
    // at one moving coverage sample is not the normal of that disc.
    const bool lens=f.drop.innerPower>0.f;
    if(f.asymmetry!=0.f||lens)n=0.f;
    float sky=1.f-smoothstep(100.f,410.f,-p.z);
    // Transparent lenses collect the continuous scene through two
    // interfaces in dropImage. Only small lights are evaluated here.
    float sun=moonLight(p,n,v,maps,moonMap,nearMoon);
    float3 lit=0.f;
    float skyAccess=0.f;
    if(!lens){
        const auto broad=daylight::sample(bounce,heavens,transfer,p,n);
        skyAccess=broad.access;
        lit=f.albedo*((.18f+.75f*sky)*(.68f+.32f*sun)*air::ambient(n.z,v)*daylight::skyReturn(broad,v)+broad.gas);
    }
    lit+=sun*sky*v.direct.rgb*particleResponse(f,n,V,v.moonDirection.xyz);
    if(v.bolt.w>0.f){
        auto pulse=storm::sampleLight(p,n,v,maps,stroke,districtCover,skyAccess);
        if(!lens)lit+=pulse.skylight*f.albedo;
        if(lens)lit+=pulse.key*storm::compactDrop(maps.strike,-V,1.f/f.ior,f.drop);
        else lit+=pulse.key*particleResponse(f,n,V,v.bolt.xyz);
    }
    float2 pane=windowLight(p,n,false,v,windowMap,maps,nearWindow);
    if(pane.x>0.f)
        lit+=pane.x*pane.y*v.windowTint.rgb*particleResponse(f,n,V,unit(v.windowSource.xyz-p));
    float2 shadows=gasShadows(p+n*.085f,v,maps,shadow,other,gasMap);
    for(uint i=0;i<2;i++){
        float3 delta=v.light[i].xyz-p;
        float d2=dot(delta,delta);
        if(d2>=LightReachCm*LightReachCm)continue;
        float gain=gasRadiance(d2,abs(delta.z),v.light[i].w);
        float access=maps.weights[i]<1.f?gas::access(gasMap,maps.lampIDs[i],-delta):1.f;
        float visibility=mix(.48f*access,shadows[i],maps.weights[i]);
        const float3 direction=unit(delta);
        lit+=maps.optics[i].xyz*fixture::outgoing(maps.beam[i],-direction)*gain*visibility*
             particleResponse(f,n,V,direction);
    }
    return lit;
}

inline float3 solidParticleLight(constant OrraParticleCoefficients* optical,uint material,float3 p,float3 normal,float wetness,
        constant View& v,constant LocalShadows& maps,depth2d<float> shadow,depth2d<float> windowMap,
        depth2d<float> moonMap,depth2d<float> other,depth2d<float> nearMoon,depth2d<float> nearWindow,
        texture3d<half> bounce,const device uint* transfer,texture3d<float> heavens,texture2d<ushort> gasMap,depth2d<float> stroke,texture2d<half> districtCover,const device SurfaceDraw& layers,uint owner,float3 tint=float3(1.f)){
    ParticleFinish f=particleFinish(optical,material,wetness);
    f.albedo*=tint;
    if(layers.page.count){
        const float3 geometric=normal;
        f.emission+=applySurface(layers,owner,p,geometric,normal,f.albedo,f.roughness,f.metal);
    }
    float3 V=unit(v.now.eyes.xyz-p);
    float3 lit=scatterParticle(f,p,unit(normal),V,v,maps,shadow,windowMap,moonMap,other,nearMoon,nearWindow,bounce,transfer,heavens,gasMap,stroke,districtCover);
    lit+=f.emission;
    return min(24.f,mist(lit,p,v));
}

inline ParticleLight transparentParticleLight(constant OrraParticleCoefficients* optical,uint material,float3 p,float3 normal,float wetness,
        float chordCm,float opticalMultiplier,
        constant View& v,constant LocalShadows& maps,depth2d<float> shadow,depth2d<float> windowMap,
        depth2d<float> moonMap,depth2d<float> other,depth2d<float> nearMoon,depth2d<float> nearWindow,
        texture3d<half> bounce,const device uint* transfer,texture3d<float> heavens,texture2d<ushort> gasMap,depth2d<float> stroke,texture2d<half> districtCover,depth2d<float> sceneDepth,texture2d<float> sceneColor,const device SurfaceDraw& layers,uint owner){
    if(chordCm<=0.f||opticalMultiplier<=0.f)return {float3(0),0.f};
    ParticleFinish f=particleFinish(optical,material,wetness);
    float3 coatRadiance=0.f;
    if(material==12u&&layers.page.count){
        const float3 geometric=normal;
        coatRadiance=applySurface(layers,owner,p,geometric,normal,f.albedo,f.roughness,f.metal);
    }
    float3 V=unit(v.now.eyes.xyz-p), n=unit(normal);
    if(dot(V,n)<0.f)n=-n;
    const float3 lit=scatterParticle(f,p,n,V,v,maps,shadow,windowMap,moonMap,other,nearMoon,nearWindow,bounce,transfer,heavens,gasMap,stroke,districtCover);
    if(f.drop.innerPower>0.f){
        // Physics already integrates projected area over the shutter
        // and clips it against opaque geometry. Population is the mean
        // number of lenses covering this pixel, not a Beer path length.
        // Only absorption in the water depends on the chord in cm.
        float3 single=lit*exp(-f.extinction*chordCm);
        return {clamp(air::segment(v.now.eyes.xyz,p,v).w*single,0.f,24.f),min(9.f,opticalMultiplier)};
    }
    if(f.ior<=1.f)
        return {min(24.f,mist(lit,p,v)),min(9.f,f.extinction.x*chordCm*opticalMultiplier)};

    // Single straight chord through the particle. Refract the incident
    // direction at the front, then rejoin the opaque image at the back.
    // Reject a projected foreground surface and never sample across a border.
    const float eta=1.f/f.ior, cosI=saturate(dot(n,V));
    const auto face=transport::dielectric(cosI,eta);
    float3 T=-V*eta+n*(eta*cosI-face.cosT);
    float4 a=v.now.clip*float4(p,1),b=v.now.clip*float4(p+T*chordCm,1);
    float2 uv=toUV(a),offset=toUV(b);
    if(b.w<a.w||any(offset<0.f)||any(offset>1.f)){
        offset=uv;
    }else{
        const float4 z=sceneDepth.gather(pointDepth,offset);
        if(depthCm(max(max(z.x,z.y),max(z.z,z.w)),v)+.01f<b.w)offset=uv;
    }
    float distancePx=length((offset-uv)*v.viewport.xy);
    float3 background=sceneColor.sample(screen,offset).rgb;
    float3 transmittance=exp(-f.extinction*chordCm);
    float3 R=reflect(-V,n);
    float3 reflected=air::environment(R,v);
    float3 tau=(1.f-face.reflection)*transmittance;
    // The weighted OIT buffer has scalar transmittance. Split the straight,
    // spectrally neutral remainder out of RGB so it is composited just once.
    float straight=min(tau.r,min(tau.g,tau.b))*(1.f-smoothstep(.02f,1.25f,distancePx));
    float opacity=max(.0001f,1.f-straight);
    float3 scatter=lit*(1.f-transmittance);
    float3 local=mix(scatter,reflected,face.reflection);
    float4 fog=air::segment(v.now.eyes.xyz,p,v);
    float3 radiance=(fog.w*(local+coatRadiance)+(1.f-tau)*fog.xyz+(tau-straight)*background)/opacity;
    float od=-log(max(.0001f,straight));
    return {clamp(radiance,0.f,24.f),min(9.f,od*opticalMultiplier)};
}
