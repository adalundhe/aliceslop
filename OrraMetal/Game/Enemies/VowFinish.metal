// Last Handclasp only. Coordinates and texel sizes stay in the workpiece
// while it folds. Three native maps supply scale, pitting and deposits.
// The relief is in centimetres. The window is backed, not alpha blended.
inline float vowFinish(int mat,int kind,float seed,float3 p,float3 scale,float3 scars,
                       float3 salt,float footprint,thread float3& albedo,
                       thread float& rough,thread float& metal,thread float4& film){
    const float near=1.f-smoothstep(.205f,.99f,footprint);
    const float grain=scale.g-.39f;
    const float dent=smoothstep(.26f,.71f,scars.g+.13f*salt.b);
    const float nick=smoothstep(.24f,.69f,scars.b+.16f*scale.b);
    const float pit=smoothstep(.39f,.72f,scale.g+.138f*salt.b);
    const float trail=.14f*p.z-.29f*p.x+.077f*p.y+3.62f*salt.g+seed*17.31f;
    const float run=.5f+.5f*sin(trail);
    if(mat==53){
        // Ripple left by rolled glass, pulled bubbles and fragments of
        // the painted bronze wash. Preserve the narrow captive wick.
        const float clear=float(kind==12);
        const float edge=float(kind>=11);
        const float stripe=sin(.09f*p.z+1.41f*salt.g+seed*13.11f)*2.1f;
        const float rib=.492f*p.y+.132f*p.x+.21f*p.z+stripe+.78f*scale.r;
        const float bond=1.f-smoothstep(.024f,.15f+.19f*min(footprint,1.f),abs(sin(rib)));
        const float wash=bond*near*smoothstep(.29f,.55f,salt.r+.19f*run);
        const float frost=smoothstep(.47f,.73f,salt.g+.12f*scale.r);
        const float load=saturate(.48f*frost+.26f*dent+.21f*pit+.31f*nick)*(1.f-.88f*clear);
        float glaze=(.69f+.61f*scale.r+.39f*run+.081f*seed)*(1.f-.48f*load);
        albedo*=glaze*float3(1.16f-.177f*run,1.f,.89f+.164f*run);
        albedo=mix(albedo,float3(.131f,.066f,.028f),wash*.55f*(1.f-clear));
        albedo=mix(albedo,float3(.24f,.218f,.173f),.24f*load*load);
        metal=.078f*wash;
        rough=clamp(rough+.16f*load-.051f*edge+.062f*(1.f-near),.115f,.47f);
        film=float4(.041f,.37f*(1.f-load),.113f+.105f*load,1.f-.61f*load);
        return .045f*run+.063f*salt.r-.033f*wash-.174f*nick-.087f*pit+.09f*grain*near;
    }
    const float lead=float(kind==1);
    const float brass=float(kind==2||kind==3);
    const float polish=float(kind==3||kind==4);
    const float blind=float(kind==5);
    const float matte=saturate(.37f*lead+.15f*(1.f-polish)+.59f*blind);
    const float split=smoothstep(.216f,.73f,scars.b+.21f*dent);
    const float rub=saturate(.67f*scale.r+.29f*salt.b+.12f*run+.27f*polish-.24f*nick);
    const float age=saturate(.42f*dent+.29f*pit+.39f*split+.23f*salt.g+.171f*run-.19f*rub);
    float3 oxide=mix(float3(.123f,.044f,.021f),float3(.036f,.122f,.097f),brass);
    oxide=mix(oxide,float3(.159f,.17f,.165f),lead);
    const float3 bright=mix(float3(.263f,.249f,.241f),float3(.554f,.344f,.164f),brass);
    albedo=mix(albedo*(.76f+.63f*scale.r+.22f*seed),bright,.31f*rub*rub*(1.f-matte));
    albedo=mix(albedo,oxide,.76f*age*age*(1.f-blind));
    albedo*=1.f-.68f*blind-.21f*nick-.1f*dent;
    rough=clamp(rough+.21f*age-.119f*rub+.074f*lead+.033f*(1.f-near),.206f,.896f);
    metal=saturate(.79f+.096f*brass+.117f*rub-.52f*age-.23f*matte-.34f*blind);
    film=float4(.034f,0.f,.24f,1.f-.67f*age);
    return (.48f*scars.r-.58f*split-.28f*dent+.131f*scale.r-.18f*pit)*(.59f+.41f*near);
}

inline float3 vowLight(float3 n,float3 V,float3 moon,float3 tint,float3 f0,
                       float rough,float sky,float open,bool glass,bool wick){
    float3 ray=reflect(-V,n);
    float fresnel=pow(1.f-saturate(dot(n,V)),5.f);
    float horizon=smoothstep(-.14f,.84f,ray.z);
    float width=.18f+.59f*rough;
    float broad=pow(saturate(dot(ray,moon)),2.f/(width*width));
    float3 env=sky*(.24f+.76f*open)*float3(.29f,.41f,.62f);
    float3 light=env*(.26f*horizon+.39f*broad)*mix(f0,float3(1.f),fresnel);
    if(glass){
        // Backlight is filtered by the vitreous colour and sky access.
        light+=tint*env*(.35f+.57f*saturate(-dot(moon,n)))*(1.f-.66f*fresnel);
        if(wick)light+=tint*float3(.73f,.34f,.09f);
    }
    return light;
}
