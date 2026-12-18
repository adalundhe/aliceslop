// Surface of the giant's palm. Crease relief and its loaded normal
// come from the sculpt. The fine ridges use three continuous flows
// across it, with a separate loop centred on each digital cushion.
// Distances here are in the smaller source cage, in centimetres.
float2 workshopField(float2 xy);
float3 sideGradient(float3 p,float3 n,float height);

float ridgeBoundary(float a,float b,float distance){
    // Two families of epidermal ridges end against a narrow unmarked
    // seam. An overlapping crossfade would produce a checked pattern.
    float strength=smoothstep(0.f,.16f,abs(distance));
    return (distance>0.f?b:a)*strength;
}

float padRidges(float cycles){
    // Band-limit each flow before mixing. A moving edge or an oblique
    // fingertip should lose the ridges before it can alias.
    float visibility=1.f-smoothstep(.17f,.49f,fwidth(cycles));
    return cos(6.2831853f*cycles)*visibility;
}

float4 palmChart(float4 p,float3 n,float4 uv,constant Fingers& bones,int hand,
                 thread float2& chart){
    PalmAxes h=bones.pad[hand];
    float3 delta=(p.xyz-h.centre.xyz)*(1.f/1.54f);
    float sign=hand==1?1.f:-1.f;
    chart=float2((2.f-sign*dot(delta,h.side.xyz))/7.79f,
                 (69.2f+dot(delta,h.up.xyz))/8.72f);
    int digit=clamp(int(round(uv.y))-200,5*hand,5*hand+4);
    float3 distal=bones.link[3*digit+2].pivot.xyz;
    float3 axis=distal-bones.link[3*digit+1].pivot.xyz;
    float2 ray=normalize(float2(-sign*dot(axis,h.side.xyz),dot(axis,h.up.xyz)));
    float3 tip=(p.xyz-distal)/1.54f;
    float2 point=float2(-sign*dot(tip,h.side.xyz)/7.79f,dot(tip,h.up.xyz)/8.72f);
    float2 relative=float2(dot(point,float2(ray.y,-ray.x)),dot(point,ray));
    float side=dot(n,h.front.xyz);
    float weight=smoothstep(.11f,.79f,side)*smoothstep(.31f,1.83f,chart.y);
    return float4(relative,weight,smoothstep(.14f,.78f,abs(uv.x)));
}

float glabrousFinish(float3 p,float2 chart,float4 pad,float3 root,float3 axis,
                 float3 stratum,float3 stain,float load,float foot,
                 float injury,float surfaceRoughness,
                 thread float3& base,thread float3& normal,thread float& rough,
                 thread float& scatter,thread float& coat,thread float& width){
    float healed=saturate(-injury),torn=saturate(injury);
    float altered=max(healed,torn);
    float active=max(pad.z,altered);
    // A neighbouring pad or wound needs the complete quad for fwidth
    // and the height gradients. The zero blend still normalizes once.
    if(!quad_any(active!=0.f)){
        normal=normalize(normal);
        return 0.f;
    }
    float2 grain=workshopField(chart*1.63f);
    float2 plate=workshopField(chart*6.27f+grain*.67f);
    float2 s=chart+.096f*grain+.018f*plate;
    float thumb=length((s-float2(5.79f,1.53f))*float2(1.f,.87f));
    float heel=length((s+float2(5.07f,.6f))*float2(1.f,.83f));
    float cup=s.y-.124f*s.x-.065f*s.x*s.x;
    float edge=s.x+.59f-.138f*s.y;
    float flow=ridgeBoundary(padRidges(heel*18.6f),padRidges(thumb*17.9f),edge);
    flow=ridgeBoundary(flow,padRidges(cup*18.76f),cup-6.63f);
    float2 ray=pad.xy+.036f*grain+.012f*plate;
    float2 loop=float2(ray.x-.18f*ray.y+.13f,max(-.4f,ray.y-1.13f)*.86f);
    loop.y+=.63f*min(ray.y-.73f,0.f);
    float rings=padRidges(20.2f*length(loop));
    float transverse=padRidges((ray.y-.19f*ray.x*ray.x)*18.16f);
    flow=ridgeBoundary(flow,ridgeBoundary(transverse,rings,ray.y-.18f),pad.w-.68f);
    flow*=smoothstep(.56f,.91f,pad.z)*(.72f+.34f*grain.x);
    // Short, feathered secondary folds cross the main fan. Break them
    // at pad boundaries and at islands of thickened epidermis.
    float2 crossFlow=float2(s.x+.32f*s.y,s.y-.44f*s.x+.023f*s.x*s.x);
    float2 wrinkle=workshopField(crossFlow*float2(1.02f,6.52f)+.28f*plate);
    float nearby=1.f-smoothstep(.47f,1.47f,foot);
    float fine=1.f-smoothstep(.13f,.47f,foot);
    float groove=smoothstep(.134f,.431f,wrinkle.x+.14f*grain.y)*nearby;
    // Sweat apertures interrupt the crests. Mask the resolution-limited
    // signal with the same footprint as the actual friction ridge.
    float2 openings=workshopField(s*float2(13.74f,15.82f)+.54f*plate+.83f*grain);
    float crest=smoothstep(.27f,.79f,flow);
    float pore=crest*smoothstep(.092f,.351f,openings.y+.31f*openings.x)*
               fine*(1.f-.76f*groove)*(1.f-altered);
    float flake=smoothstep(.18f,.51f,plate.x+.36f*grain.x+.21f*(stratum.g-.5f))*nearby;
    float sheen=saturate(.43f+.52f*wrinkle.y*nearby+.26f*grain.y-.49f*flake+.15f*load);
    float ridge=flow*(1.f-.75f*flake-.89f*groove)*(1.f-altered);
    float relief=.69f*ridge-.53f*pore+.47f*flake-(1.18f+.7f*load)*groove;
    relief+=1.39f*(stratum.r-.5f)+nearby*.62f*plate.x;
    float3 face=normalize(axis-sideGradient(p,axis,relief));
    float3 colour=root*float3(.928f,.982f,1.039f);
    colour*=.991f+.136f*grain.x+.08f*plate.x*nearby+.067f*ridge-
                 .14f*groove-.111f*pore+.119f*flake+.13f*(stratum.r-.5f);
    colour*=1.f-float3(.138f,.284f,.196f)*smoothstep(.44f,.83f,stain.r+.16f*grain.y);
    colour+=float3(.018f,.012f,.008f)*load;
    // New ridges stop at the return. The exposed bed keeps the
    // authored roughness of the tissue. Only the liquid at the bottom
    // has the sharp secondary reflection.
    float bead=torn*(1.f-smoothstep(.177f,.324f,surfaceRoughness));
    float3 repair=normalize(axis-sideGradient(p,axis,.83f*plate.x*nearby+.32f*grain.y));
    face=normalize(mix(face,repair,altered));
    colour=mix(colour,root*(.985f+.194f*plate.y*nearby+.133f*grain.x),altered);
    base=mix(base,colour,(.776f+.211f*altered)*active);
    normal=normalize(mix(normal,face,.875f*active));
    rough=mix(rough,.595f-.145f*sheen+.091f*flake-.046f*ridge,active);
    scatter=mix(scatter,.161f+.055f*sheen,active);
    coat=mix(coat,.173f*sheen,active);
    rough=mix(rough,surfaceRoughness,altered);
    coat=mix(coat,.13f+.16f*healed+.68f*bead,altered);
    width=mix(width,.296f-.146f*bead,altered);
    scatter=mix(scatter,.125f+.071f*torn,altered);
    return active;
}
