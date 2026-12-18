// The native pavement chart is in world metres, independent of camera
// rebasing. All distances in this surface function are centimetres.
namespace street {
struct Bed {
    float recessCm = 0.f;
    float localPocketCm = 0.f;
    float2 grade = 0.f;
    float porosity = -1.f;
    float joint = 0.f;
    float shoulder = 0.f;
    float grain = 0.f;
    float polish = 0.f;
    float pair = 0.f;
    float flag = 0.f;
    float2 slope = 0.f;
    float2 chipUV = 0.f;
    float2 chipUVscale = 0.f;
    float chipGain = 0.f;
    float rose = 0.f;
    bool turn = false;
};
inline float fleck(float2 key) {
    float3 v=fract(key.xyx*float3(.1031f,.1030f,.0973f));
    v+=dot(v,v.yzx+33.33f);
    return fract((v.x+v.y)*v.z);
}
inline float cloud(float2 p) {
    float2 k=floor(p), t=fract(p);
    t=t*t*(3.f-2.f*t);
    return mix(mix(fleck(k),fleck(k+float2(1,0)),t.x),
               mix(fleck(k+float2(0,1)),fleck(k+1.f),t.x),t.y);
}
// Both sides of a kerb keep full-rank coordinates. The roadway is
// coursed across travel, the channel and flags along it. All anchor
// arithmetic uses world cm. The two street directions meet on a mitre.
struct Course {
    float2 position;
    float edge, seam;
    bool swapped;
};
inline Course courseAt(float2 p) {
    float2 d=abs(p-5000.f*floor(p*.0002f+.5f));
    float edge=min(d.x,d.y);
    bool vertical=d.x<d.y;
    bool edgeRun=edge>=383.f;
    // Keep the centre of a crossing in one bond. A full-width butt joint
    // terminates that bond on the two returns.
    bool crossing=max(d.x,d.y)<383.f;
    bool swap=crossing||(vertical==edgeRun);
    float seam=abs(edge-383.f);
    if(vertical)seam=min(seam,abs(d.y-383.f));
    if(!crossing)seam=min(seam,.70710678f*abs(d.x-d.y));
    seam=min(seam,abs(edge-440.f));
    return {swap?p.yx:p,edge,seam,swap};
}
// Interior rectangles of the actual stone scan, measured on a 740 px
// reference. No original joints from either the colour or normal map.
// DirectX green is inverted when converting to the positive chart axis.
constant float2 minerals[12] = {
    {152,95},{226,94},{298,96},{411,98},{190,137},{259,141},
    {325,142},{386,142},{249,234},{493,408},{324,365},{217,668}
};
inline float2 orient(float2 v,bool swap) { return swap?v.yx:v; }
inline Bed paving(float2 xyCm,float pitchCm) {
    Bed b;
    const auto profile=orra::street::profile(xyCm);
    const auto layout=courseAt(xyCm);
    const float2 walk=layout.position;
    const float edge=layout.edge;
    const float broad=cloud(xyCm/178.f);
    const float stain=cloud(xyCm/34.f+float2(4.6f,11.5f));
    const float patch=.61f*broad+.39f*stain;
    const float kerb=smoothstep(436.f-pitchCm,444.f+pitchCm,edge);
    const float gutter=1.f-smoothstep(24.f,85.f,abs(edge-410.f));
    const float rumble=abs(abs(edge-160.f)-72.f);
    b.polish=(1.f-smoothstep(5.f,26.f,rumble+8.f*(patch-.5f)))*(.33f+.67f*broad);
    const bool flags=edge>=440.f;
    const bool drain=edge>=383.f&&!flags;
    const float rise=flags?55.f:drain?19.f:12.5f;
    const float fade=1.f-smoothstep(.15f*rise,.79f*rise,pitchCm);
    const float roughFace=cloud(walk*.272f+float2(31.5f,8.7f));
    const float running=cloud(walk*float2(.023f,.071f));
    // The edge belongs to both stones. Filtering cannot move a joint.
    float2 wobble=float2(stain-.5f,running-.5f)*float2(2.65f,1.96f);
    float2 chart=walk+wobble+float2(.55f,-.45f)*(roughFace-.5f);
    // The invert comprises three whole rows starting at the footway.
    if(drain)chart.y=copysign(edge-383.f,walk.y-5000.f*floor(walk.y*.0002f+.5f));
    const float row=floor(chart.y/rise);
    const float rake=fleck(float2(row,7.f));
    const float lengthCm=(flags?86.f:drain?31.f:23.f)*mix(.83f,1.18f,rake);
    float2 cell=chart/float2(lengthCm,rise)+float2(.5f*(row-2.f*floor(.5f*row))+.35f*rake,0.f);
    float2 id=floor(cell);
    // Displace each transverse end once, even when it crosses an
    // integer address. Neighbouring stones share the same two edges.
    float side=step(.5f,fract(cell.x));
    float line=id.x+side;
    float lo=line+.30f*(fleck(float2(line+19.f,row-23.f))-.5f);
    id.x=line-(cell.x<lo?1.f:0.f);
    float other=id.x+(cell.x<lo?0.f:1.f);
    float hi=other+.30f*(fleck(float2(other+19.f,row-23.f))-.5f);
    float2 size=float2(abs(hi-lo)*lengthCm,rise);
    float2 t=float2((cell.x-min(lo,hi))/abs(hi-lo),fract(cell.y))-.5f;
    const float sort=fleck(id);
    const float2 gap=(.5f-abs(t))*size;
    const float radius=mix(.87f,2.16f,sort);
    const float2 q=radius-gap;
    const float2 corners=max(q,0.f);
    const float corner=length(corners);
    const float fracture=smoothstep(.60f,.91f,roughFace)*smoothstep(.68f,.80f,sort);
    float dist=radius-corner-min(max(q.x,q.y),0.f)-.74f*fracture;
    dist=min(dist,layout.seam);
    float footprint=clamp(pitchCm*.58f,.08f,4.f);
    float width=.16f+.27f*sort+.11f*stain;
    float bevel=1.f-smoothstep(.04f,1.37f+footprint,dist);
    b.joint=(1.f-smoothstep(width-footprint,width+footprint,dist))*fade;
    float2 inward=(corners/max(corner,.01f))*sign(t);
    float2 facets=float2(running-.5f,stain-.5f)*.112f+(roughFace-.5f)*float2(.13f,-.064f);
    float2 gradient=(.34f*inward*bevel*(1.f-.85f*b.joint)+facets)*fade;
    b.slope=orient(gradient,layout.swapped)-profile.grade;
    b.shoulder=gutter*(.41f+.59f*stain);
    b.grain=patch+.38f*(roughFace-.5f)*fade;
    b.pair=(sort-.5f)*fade;
    b.flag=kerb;
    b.localPocketCm=.46f*b.joint+.16f*bevel*fade+.29f*b.shoulder+
                          .24f*b.polish+.39f*(.65f-patch)-b.pair*.16f;
    b.recessCm=max(0.f,-profile.heightCm+b.localPocketCm);
    // The drainage bed has already charged the average gutter and rut.
    b.localPocketCm-=.20445f*gutter+.24f*b.polish;
    b.grade=profile.grade;
    b.porosity=saturate(profile.porosity+.27f*b.joint+.08f*(stain-.5f));
    float seed=fleck(id+float2(135.f,47.f));
    float2 flip=float2((seed<.5f)?-1.f:1.f,(rake<.5f)?-1.f:1.f);
    uint chip=min(11u,uint(seed*12.f));
    b.chipUV=(minerals[chip]+t*flip*float2(34.f,19.f))*(1.f/740.f);
    b.chipUVscale=flip*float2(34.f,19.f)/(740.f*size);
    b.turn=layout.swapped;
    b.chipGain=(1.f-b.joint)*fade;
    // Occasional rose granite in mostly blue-grey courses.
    b.rose=smoothstep(.85f,.95f,fract(seed*9.143f))*fade*(1.f-kerb);
    return b;
}
// Steep Parallax Occlusion Mapping (POM) against the physical cobble crown-to-joint
// recess in centimetres, distance-faded and grazing-clamped for zero shimmer.
inline Bed pavingParallax(float2 pCm,float pitchCm,float3 V) {
#ifdef ORRA_RENDER_PBR_PARALLAX_RELIEF_H_INCLUDED
    const float pomFade=engine::render::parallax::distanceFade(pitchCm,1.6f,7.5f);
    if(pomFade<=.005f||V.z<=.03f)return paving(pCm,pitchCm);
    constexpr float kMaxDepthCm=1.35f;
    const float2 rayStepCm=(-V.xy/max(V.z,.30f))*(kMaxDepthCm*pomFade*.25f);
    float2 curP=pCm;
    float curLayer=0.f;
    Bed curBed=paving(curP,pitchCm);
    float curDepth=clamp(.90f*curBed.joint+.25f*(1.f-curBed.chipGain),0.f,1.f);
    float prevLayer=0.f,prevDepth=curDepth;
    for(uint i=0u;i<4u;++i){
        if(curLayer>=curDepth)break;
        prevLayer=curLayer;prevDepth=curDepth;
        curP+=rayStepCm;
        curLayer+=.25f;
        curBed=paving(curP,pitchCm);
        curDepth=clamp(.90f*curBed.joint+.25f*(1.f-curBed.chipGain),0.f,1.f);
    }
    const float afterD=curDepth-curLayer,beforeD=prevDepth-prevLayer;
    const float denom=afterD-beforeD;
    const float w=(abs(denom)>1e-5f)?saturate(afterD/denom):0.f;
    return paving(mix(curP,curP-rayStepCm,w),pitchCm);
#else
    (void)V;
    return paving(pCm,pitchCm);
#endif
}
inline void finish(Bed b,thread float3& n,thread float3& tint,thread float& rough,
                   float2 dx,float2 dy,texture2d<float> pigment,texture2d<float> normalMap) {
    // Different stones need unrelated offsets. Derive the footprint
    // from the continuous ground, never from two different chip IDs.
    constexpr sampler stoneTile(filter::linear,mip_filter::linear,address::clamp_to_edge,max_anisotropy(16));
    const auto footprint=gradient2d(orient(dx,b.turn)*b.chipUVscale,orient(dy,b.turn)*b.chipUVscale);
    float3 stone=pigment.sample(stoneTile,b.chipUV,footprint).rgb;
    float2 detail=normalMap.sample(stoneTile,b.chipUV,footprint).xy*2.f-1.f;
    detail*=float2(1.f,-1.f)*sign(b.chipUVscale);
    float grit=b.chipGain*(1.f-.69f*b.polish);
    b.slope+=orient(detail,b.turn)*(.78f*grit);
    tint*=mix(float3(.64f,.58f,.55f),.39f+2.35f*stone,b.chipGain);
    tint*=mix(float3(1),float3(1.22f,.84f,.77f),b.rose);
    rough+=grit*clamp(1.2f*(stone.r-.11f),-.095f,.11f);
    float3 aggregate=mix(float3(.87f,.91f,.99f),float3(1.23f,1.11f,.95f),b.flag);
    float3 deposit=mix(float3(.59f,.47f,.34f),float3(.46f,.53f,.31f),b.grain);
    float soil=saturate(b.shoulder*.83f+smoothstep(.62f,.88f,b.grain)*.56f);
    tint*=mix(aggregate,deposit,soil)*(.61f+.68f*b.grain+.31f*b.pair);
    tint*=1.f-.50f*b.joint;
    rough=clamp(rough+.13f*soil-.23f*b.polish+.13f*b.pair+.09f*b.joint,.32f,.94f);
    n=normalize(n+float3(b.slope,0));
}
inline void garden(float2 p,bool gravel,thread float3& n,thread float3& tint,thread float& rough) {
    float pitch=max(length(dfdx(p)),length(dfdy(p)));
    float2 g=gravel?p*.31f:p*float2(.68f,.28f);
    float grain=cloud(g);
    float grit=cloud(.071f*p);
    float fade=1.f-smoothstep(.6f,4.f,pitch);
    float2 side=fract(g)-.5f;
    float centre=1.f-smoothstep(.1f,.56f,length(side));
    float val=mix(.50f,grain,fade);
    float3 tone=gravel?mix(float3(.91f,.76f,.64f),float3(1.13f,1.05f,1.f),grit):
                       mix(float3(.45f,.72f,.39f),float3(1.31f,1.14f,.67f),grit);
    tint*=tone*(.49f+.78f*val+.24f*grit+fade*(centre-.4f)*.28f);
    n=normalize(n+float3(side,0)*fade*(gravel?.45f:.61f));
    rough=clamp(rough+.13f*(val-.5f),.58f,.97f);
}
}

namespace street {
// World projected centimetres, with deposited matter as the upper
// dielectric. Preserve the cast finish beneath the later wet-film solve.
inline void finishCast(float2 cm,float mark,float pitch,thread float3& base,thread float& rough,
                       thread float& metal,thread float3& n) {
    const float history=mark<=-4.f?saturate(-mark-4.f):.28f;
    const float exposed=1.f-smoothstep(.0f,.93f,abs(n.z));
    const float worn=smoothstep(.16f,.62f,rough);
    const float copper=smoothstep(.085f,.27f,base.r-base.b);
    const float smear=cloud(cm*float2(.31f,.042f));
    const float seam=cloud(cm*.104f+float2(4.2f,1.9f));
    const float fade=1.f-smoothstep(.15f,1.8f,pitch);
    const float grain=(cloud(cm*1.13f)-.5f)*fade;
    const float trace=mix(seam,smear,.48f*exposed);
    float crust=smoothstep(.68f,.9f,trace+.21f*history+.11f*worn+.2f*grain);
    crust*=.17f+.83f*worn;
    const float3 bloom=mix(float3(.133f,.044f,.017f),float3(.038f,.11f,.081f),copper);
    const float polished=(1.f-worn)*(1.f-crust)*smoothstep(.48f,.84f,seam+.31f*grain);
    base=mix(base*(.97f+.27f*polished+.11f*grain),bloom*(.67f+.56f*smear),.77f*crust);
    metal=mix(metal,.025f,crust);
    rough=clamp(mix(rough-.086f*polished+.074f*grain,.82f,crust),.13f,.96f);
    // Precisely the same planar chart as the city vertex writer.
    const float3 axis=abs(n.z)>.65f?float3(1,0,0):(abs(n.x)>.65f?float3(0,1,0):float3(1,0,0));
    const float3 tangent=axis-n*dot(n,axis);
    n=normalize(n+tangent*((smear-.5f)*.035f*exposed+grain*mix(.032f,.15f,crust)));
}
}
