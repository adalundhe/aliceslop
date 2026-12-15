// One world-space discharge across the camera, secondary rays, fibres
// and particles. The existing weather asset owns both envelope and range.
inline float boxVisibility(depth2d<float>,float2,float);
namespace storm {
struct Irradiance {
    float3 key, skylight;
};
inline Irradiance sampleLight(float3 p,float3 n,constant View& v,constant LocalShadows& maps,
                              depth2d<float> depth,texture2d<half> cover,float skyAccess){
    if(v.bolt.w<=0.f)return {};
    float external=1.f-smoothstep(100.f,410.f,-p.z);
    if(external==0.f)return {};
    constant StrikeLight& source=maps.strike;
    float roof=shelter::exposure(cover,p,n);
    // The compact discharge has an oblique shadow. Keep the rain
    // fallback at the edge of that map only. Cloud illumination instead
    // uses the directional sky already measured at this receiver.
    float4 h=source.projection*float4(p+1.2f*n,1.f);
    float edge=max(abs(h.x),abs(h.y));
    float key=roof;
    if(edge<1.f&&h.z>0.f&&h.z<1.f){
        float lit=boxVisibility(depth,.5f+h.xy*float2(.5f,-.5f),h.z+.000085f);
        key=mix(lit,roof,smoothstep(.84f,1.f,edge));
    }
    return {source.incident.xyz*(external*key),
            source.cloud.xyz*(external*daylight::cloudProjection(n.z,skyAccess))};
}
// The scene image supplies cloud, surface and air radiance. Only the
// high-radiance narrow channel needs a separate unresolved light integral.
inline float compactDrop(constant StrikeLight& light,float3 fromEye,float eta,transport::Drop drop){
    float sum=0.f;
    for(uint i=0;i<8u;++i){
        const float4 arc=light.angular[i];
        sum+=arc.w*transport::dropPhase(dot(fromEye,arc.xyz),eta,drop);
    }
    return sum;
}
// Closest point of a channel segment to the forward half-ray. The squared
// distance is evaluated in the plane normal to the ray, in centimetres.
// Gaussian convolution preserves transverse line energy below pixel width.
inline float3 channel(float3 eye,float3 d,float cone,constant View& v,constant LocalShadows& maps){
    if(v.bolt.w<=0.f)return 0.f;
    constant StrikeLight& light=maps.strike;
    float3 origin=light.source.xyz-eye;
    float2 sigma=light.shape.xy;
    float spread=light.footprint.x+cone;
    float value=0.f;
    for(uint i=0;i<12u;++i){
        constant LightBranch& b=light.branch[i];
        float3 centre=origin+b.sphere.xyz;
        float along=dot(centre,d);
        float radius=b.sphere.w+4.f*(sigma.y+spread*(abs(along)+b.sphere.w));
        float3 offset=centre-d*along;
        if(along<-radius||dot(offset,offset)>radius*radius)continue;
        float4 start=b.node[0];
        float3 a=origin+start.xyz;
        float za=dot(d,a);
        float3 u=a-d*za;
        for(uint j=1;j<=8u;++j){
            float4 end=b.node[j];
            float3 c=origin+end.xyz;
            float zc=dot(d,c);
            float3 w=c-d*zc;
            float3 step=w-u;
            float t=saturate(-dot(u,step)/max(dot(step,step),.00001f));
            float z=mix(za,zc,t);
            float3 closest=mix(u,w,t);
            float distance2=dot(closest,closest);
            float footprint=spread*z;
            float2 variance=sigma*sigma+footprint*footprint;
            if(z>0.f&&distance2<16.f*variance.y){
                float2 strength=exp2(-.72134752f*distance2/variance)*sigma*rsqrt(variance);
                float haze=precipitation::extinction(v.rainSigma,z,all(eye==v.now.eyes.xyz))+.000237f*v.climate.y;
                float transmission=air::transmittance(z,eye.z,eye.z+z*d.z,haze);
                // Adjacent chords share endpoints. Do not count a join twice.
                value=max(value,dot(strength,light.shape.zw)*mix(start.w,end.w,t)*transmission);
            }
            start=end;
            u=w;
            za=zc;
        }
    }
    return light.incident.xyz*value;
}
}

