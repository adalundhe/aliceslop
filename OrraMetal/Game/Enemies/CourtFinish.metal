// Ceramic glaze on the Apology. The old firing checks remain visible.
// These fresh chips are localized to the returning contact and the link
// that owns it. All coordinates, fwidth and signed relief are in cm.
inline float courtFissure(float2 p,float2 a,float2 b,float halfWidth,float pixel){
    float2 edge=b-a;
    float t=saturate(dot(p-a,edge)/dot(edge,edge));
    float d=length(p-a-edge*t);
    float w=halfWidth*(1.f-.72f*t);
    // Integrate a narrow line over a box pixel. Thickening every fissure
    // to a full pixel made the brow go black at gameplay distance.
    return saturate(.5f+(w-d)/pixel)-saturate(.5f-(w+d)/pixel);
}

inline float courtSpall(float3 bindCm,float3 anchorCm,float3 facing,
                        float sizeCm,float spanCm,float severity,float age,float roll,
                        float footprint,thread float3& albedo,thread float& rough,
                        thread float& coat,thread float& width){
    float3 delta=bindCm-anchorCm;
    float extent=max(.001f,max(sizeCm,spanCm));
    if(severity<=0.f||dot(delta,delta)>4.84f*extent*extent)return 0.f;
    float depth=abs(dot(delta,facing));
    float reach=1.f-smoothstep(.18f*extent,.72f*extent,depth);
    if(reach<=0.f)return 0.f;
    float3 axis=abs(facing.z)<.9f?float3(0,0,1):float3(0,1,0);
    float3 tangent=normalize(cross(axis,facing));
    float3 bitangent=cross(facing,tangent);
    float2 u=float2(cos(roll),sin(roll));
    float2 v=float2(-u.y,u.x);
    float2 plane=float2(dot(delta,tangent),dot(delta,bitangent));
    float2 xy=float2(dot(plane,u),dot(plane,v));
    float strength=saturate(severity);
    float2 scale=max(float2(.01f),float2(spanCm,sizeCm)*(.49f+.49f*strength));
    float2 p=xy/scale;
    float radius=length(p);
    float pixel=max(.003f,footprint/max(scale.x,scale.y));
    float fade=reach*(1.f-smoothstep(.32f,.94f,pixel))*smoothstep(.02f,.33f,strength);
    if(fade<=0.f)return 0.f;

    // The glaze crushes first. Its irregular rim loses bright facets
    // before long branches open from two sides of the contact patch.
    float small=1.f-smoothstep(.079f,.34f,footprint);
    float grain=sin(17.35f*xy.x+9.13f*xy.y)*sin(21.37f*xy.y-7.93f*xy.x)*small;
    float2 z=p+float2(.063f,-.047f);
    float contour=max(max(dot(z,float2(-.99f,.32f)),dot(z,float2(.973f,-.428f)))*1.18f,
                      max(dot(z,float2(.49f,.922f)),dot(z,float2(-.269f,-.898f)))*1.58f);
    contour=max(contour,dot(z,float2(-.91f,-.96f)));
    contour+=.029f*grain+.036f*sin(12.f*p.y+4.391f*p.x+roll)*small;
    float lip=.171f+.18f*strength;
    float chip=1.f-smoothstep(lip-.05f-.47f*pixel,lip+.018f+.47f*pixel,contour);
    float facet=1.f-smoothstep(.011f,.063f+.51f*pixel,abs(contour-lip));
    facet*=.07f/(.07f+.45f*pixel);
    float ring=1.f-smoothstep(.011f,.051f+.44f*pixel,
                  abs(length(z*float2(.93f,1.11f))-.37f-.022f*grain));
    ring*=smoothstep(-.23f,.07f,p.x-.26f*p.y)*.063f/(pixel+.063f);

    // A broken edge on the far side of the hinge sheds a small sliver.
    float2 nick=(p-float2(.313f,-.151f))*float2(1.f,1.8f);
    float sliver=1.f-smoothstep(.058f,.13f+.36f*pixel,abs(nick.x)+abs(nick.y+.93f*nick.x));
    chip=max(chip,sliver*smoothstep(.37f,.86f,strength)*.14f/(pixel+.14f));

    float w=.012f+.02f*strength;
    float2 outer=float2(1.23f+.61f*strength,.241f+.086f*u.x);
    float2 bend=float2(.61f,.033f+.061f*u.y);
    float split=courtFissure(p,float2(.08f,-.07f),bend,w,pixel);
    split=max(split,courtFissure(p,bend,outer,w*.68f,pixel));
    split=max(split,courtFissure(p,bend,float2(.952f,-.497f),w*.43f,pixel));
    float2 low=float2(-.391f,-.361f);
    split=max(split,courtFissure(p,float2(-.108f,-.031f),low,w*.91f,pixel));
    split=max(split,courtFissure(p,low,float2(-1.035f,-.584f-.29f*strength),w*.54f,pixel));
    split=max(split,courtFissure(p,low,float2(-.402f,-.811f),w*.29f,pixel));
    split=max(split,courtFissure(p,float2(-.242f,.134f),float2(-.511f,.921f),w*.52f,pixel));
    float branch=1.f-smoothstep(.24f,.5f,radius-1.54f*smoothstep(0.f,.105f,age));
    float crack=max(.71f*ring,split*branch)*fade;
    float edge=facet*fade;
    float loss=saturate(chip*fade+.82f*crack);
    float3 biscuit=float3(.312f,.205f,.118f)*(.92f+.184f*grain);
    albedo=mix(albedo,biscuit,chip*fade);
    albedo=mix(albedo,float3(.759f,.616f,.418f),.79f*edge);
    albedo*=1.f-.81f*crack;
    rough=mix(rough,clamp(.759f+.091f*grain,.609f,.923f),loss);
    coat*=1.f-.91f*loss;
    width=mix(width,.37f,loss);
    return .048f*edge-(.173f+.071f*strength+.013f*grain)*chip*fade-.093f*crack;
}
