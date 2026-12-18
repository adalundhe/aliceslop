// Radiance before exposure. v.climate carries daylight, fog, persistent
// wetness and snow cover. Solar/lunar irradiance includes cloud attenuation.
// The artistic light unit includes the diffuse BRDF's factor of 1/pi.
namespace air {
inline float3 ambient(float nz,constant View& v){
    float h=saturate(nz*.55f+.41f);
    float3 ground=mix(float3(.048,.032,.028),float3(.354,.28,.226),v.climate.x);
    float3 top=mix(float3(.18,.25,.39),float3(1.08,1.43,1.91),v.climate.x);
    float3 light=mix(ground,top,h);
    return mix(light,dot(light,float3(.25,.57,.18))*float3(.91f,1.f,1.12f),v.direct.w*.73f);
}

// A short pulse adds in-scattered light. v.bolt.w is already weighted
// by the local weather envelope. Keep the dry optical depth unchanged.
inline float3 discharge(float3 d,constant View& v){
    if(v.bolt.w<=0.f)return 0.f;
    float mu=clamp(dot(d,v.bolt.xyz),-1.f,1.f);
    return v.bolt.w*float3(.81f,1.f,1.28f)*(.28f+.38f*transport::phaseRatio(mu,.56f));
}
inline float3 horizon(float3 d,constant View& v){
    float4 moon=v.moonDirection;
    float mu=clamp(dot(d,moon.xyz),-1.f,1.f);
    float phase=transport::phaseRatio(mu,.52f);
    float3 clear=float3(.044,.074,.108)+float3(.018,.028,.037)*(phase+.25f*mu*mu);
    float3 day=float3(1.51,1.93,2.4)+float3(.38,.334,.28)*(phase+.25f*mu*mu);
    float3 fog=mix(float3(.081,.113,.145),float3(1.76,1.914,2.1),v.climate.x)*(1.f+.127f*phase);
    return mix(mix(clear,day,v.climate.x),fog,v.direct.w)+discharge(d,v);
}

inline float transmittance(float cm,float z0,float z1,float extinction){
    return transport::columnTransmission(cm,z0,z1,extinction);
}

inline float4 segment(float3 eye,float3 point,constant View& v,bool primary=true){
    float3 travel=point-eye;
    float length2=dot(travel,travel);
    float cm=sqrt(length2);
    float exterior=1.f-smoothstep(70.f,410.f,-.5f*(point.z+eye.z));
    float haze=precipitation::extinction(v.rainSigma,cm,primary)+.000237f*v.climate.y;
    float t=transmittance(cm,eye.z,point.z,haze*exterior);
    float3 source=mix(float3(.004,.009,.014),horizon(travel*rsqrt(max(length2,.00001f)),v),exterior);
    return float4(source*(1.f-t),t);
}
inline float3 path(float3 radiance,float3 eye,float3 point,constant View& v,bool primary=true){
    float4 medium=segment(eye,point,v,primary);
    return medium.xyz+medium.w*radiance;
}

// Reflection probes and visible sky use the same vertical gradient and
// source direction. The direct disc belongs to the directional BRDF.
inline float3 sky(float3 direction,constant View& v){
    float h=saturate(direction.z);
    float3 skyline=horizon(direction,v);
    float3 clear=mix(float3(.008,.018,.047),float3(.211,.57,1.39),v.climate.x);
    float3 overcast=mix(float3(.025,.043,.073),float3(.837,1.047,1.4),v.climate.x);
    return mix(skyline,mix(clear,overcast,v.direct.w)+discharge(direction,v),sqrt(h));
}
inline float3 environment(float3 ray,constant View& v){
    float3 ground=mix(float3(.045,.034,.029),float3(.193,.162,.137),v.climate.x);
    return mix(ground,sky(ray,v),smoothstep(-.36f,.18f,ray.z));
}

// Hermite interpolation of a lattice with shared corner values. Integer
// offsets must be applied before hashing so adjacent cells really agree.
inline float cloud(float2 p) {
    float2 i=floor(p),f=fract(p);
    f=f*f*(3.f-2.f*f);
    float4 q=fract((dot(i,float2(.1031f,.1359f))+float4(0,.1031,.1359,.239))*1.537f);
    q*=q+33.33f;
    q=fract(q*(q+q));
    return mix(mix(q.x,q.y,f.x),mix(q.z,q.w,f.x),f.y);
}
inline float3 vault(float3 d,constant View& v){
    float3 skyLight=sky(d,v);
    if(d.z<=0.f)return skyLight;
    float4 moon=v.moonDirection;
    float2 p=d.xy*(4.3f/(d.z+.09f));
    float variance=cloud(p)*.56f+cloud(p*2.19f)*.28f+cloud(p*5.29f)*.16f;
    float density=smoothstep(.24f,.78f,variance+v.direct.w*.41f)*smoothstep(.01f,.28f,d.z);
    float mu=saturate(dot(d,moon.xyz));
    float silver=exp2(-54.f*(1.f-mu));
    float3 rim=mix(float3(.18,.24,.32),float3(3.1,2.94,2.87),v.climate.x)*silver;
    float3 stratus=skyLight*(.39f+variance*.65f)+rim*(.31f+.57f*variance);
    float radius=length(d-moon.xyz);
    float disc=1.f-smoothstep(.00437f,.00497f,radius);
    float3 core=mix(float3(8.7,9.5,11.2),float3(97,92,77),v.climate.x);
    return mix(skyLight+.42f*rim+disc*core,stratus,.96f*density);
}
}

inline float3 mist(float3 radiance,float3 point,constant View& v){
    return air::path(radiance,v.now.eyes.xyz,point,v);
}
