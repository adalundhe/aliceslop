// Concatenated after the shared declarations and before Glass.metal.
// These three helpers are provided by Glass for every material.
float3 unit(float3 v);
float3 sideGradient(float3 p,float3 n,float ridge);
float2 workshopField(float2 xy);

float4 rookFinish(int mat,float3 p,float3 bind,float2 uv,float3 view,float footprint,float2 stress,float4 film,
                  thread float3& albedo,thread float& rough,thread float3& n,
                  thread float& scatter,thread float& metal,thread float4& warp){
    float2 field=float2(bind.x+.31f*bind.y,bind.z-.48f*bind.y);
    float2 tide=workshopField(field*.084f);
    float mid=1.f-smoothstep(.16f,.83f,footprint);
    float fine=1.f-smoothstep(.041f,.24f,footprint);
    float2 tissue=workshopField(field*.426f+.58f*tide);
    float2 grain=workshopField(field*2.14f+.31f*tissue)*fine;
    // Current load travels with the carrier. Pool on exposed ridges and
    // leave the sheltered fibres matte. Quiet weather adds no rain.
    float water=saturate(film.x*(.84f+.31f*tide.x)+film.z*.27f*smoothstep(.13f,.52f,tissue.y)*mid);
    float wear=saturate(stress.x);
    if(mat==55||mat==56){
        // Opposing barb tracts grow from the same ridge. Integrate the
        // projected period before adding height or directional pigment.
        if(dot(n,view)<0)n=-n;
        float margin=abs(uv.y);
        bool flight=mat==56;
        float length=flight?116.f:33.f;
        float line=(uv.x-.165f*margin+.013f*margin*margin)*length;
        float pitch=max(1.e-5f,fwidth(line));
        float coarse=1.f-smoothstep(.117f,.47f,pitch);
        float small=1.f-smoothstep(.036f,.164f,pitch);
        float quill=(1.f-smoothstep(.012f,.066f+.45f*fwidth(uv.y),margin))*
            (1.f-smoothstep(.026f,.129f,fwidth(uv.y)));
        float split=workshopField(float2(line*1.13f,uv.y*1.31f)).x*coarse;
        float vane=sin(6.2831853f*(line*2.57f+.58f*split))*small;
        float ragged=wear*smoothstep(.38f,.86f,uv.x)*smoothstep(.16f,.71f,margin);
        float trace=workshopField(float2(line*.52f,uv.y*.63f)).y*coarse;
        float scuff=ragged*smoothstep(-.32f,.43f,trace+.4f*split);
        float relief=(.31f*vane+.91f*split)*(1.f-.34f*water)+.52f*quill+
                     .34f*mid*tissue.y+.17f*grain.y-.52f*scuff;
        n=unit(n-sideGradient(p,n,relief));
        float3 along=dfdx(p)*dfdy(uv.y)-dfdy(p)*dfdx(uv.y);
        along-=n*dot(along,n);
        float3 axis=cross(n,along);
        float quality=smoothstep(1.e-8f,2.e-6f,dot(axis,axis));
        float3 ref=unit(cross(n,abs(n.z)>.8f?float3(0,1,0):float3(0,0,1)));
        float3 fibre=quality>.01f?unit(axis):ref;
        warp=float4(fibre,quality*(flight?.55f:.31f)*(.64f+.36f*mid)*
                        (1.f+.28f*water-.57f*scuff));
        float grazed=1.f-saturate(dot(n,view));
        float angle=saturate(.28f+.66f*grazed+.18f*dot(fibre,view)*dot(fibre,view)+.16f*tide.y);
        float3 iridescence=mix(float3(.91f,.94f,1.05f),float3(.83f,1.12f,1.25f),angle);
        float dirt=smoothstep(.09f,.47f,tide.x+.31f*tissue.x*mid)*
            saturate(.36f+film.y*1.89f);
        float load=clamp(abs(stress.y)*4.4f,0.f,1.f);
        albedo*=iridescence*max(.35f,.86f+.25f*tide.x+.17f*mid*tissue.y+.22f*relief);
        albedo=mix(albedo,albedo*float3(1.13f,.97f,.81f),dirt*.64f);
        albedo=mix(albedo,float3(.156f,.132f,.089f),.34f*scuff);
        albedo*=1.f-.21f*water;
        rough=clamp(rough+.14f*dirt+.079f*mid*tissue.x-.06f*load+
                    .061f*(1.f-mid)+.13f*scuff-.155f*water,.271f,.817f);
        scatter=flight?.14f:.073f;
        return float4(.026f,.17f*water,.56f-.27f*water,.92f);
    }
    if(mat==57){
        // Incised transverse growth and longitudinal striations on horn.
        float2 horn=workshopField(float2(.11f*bind.x+.42f*tide.x,
                                        .81f*bind.z+.56f*bind.y+.39f*tide.y));
        float chip=smoothstep(.18f,.49f,tissue.y+.19f*grain.y)*mid;
        float streak=(1.f-smoothstep(.12f,.59f,footprint))*horn.y;
        // Worn lips and dry chips are rougher than the ridges between
        // them. Bind-space spacing and footprint keep the split still.
        float seam=abs(fract(.239f*bind.x+.064f*bind.y+.107f*bind.z+.26f*tide.x+.17f*tissue.y)-.5f);
        float crack=wear*(1.f-smoothstep(.016f,.082f+.14f*footprint,seam))*mid;
        float split=chip*(.52f+1.34f*abs(streak))+.84f*crack;
        albedo*=max(.36f,.91f+.37f*tide.x+.29f*streak+.24f*grain.y-.43f*split);
        albedo*=1.f-.18f*water;
        rough=clamp(.065f+rough+.18f*split+.16f*streak-.21f*grain.x-.115f*water,.243f,.76f);
        n=unit(n-sideGradient(p,n,2.46f*streak+.42f*grain.y-2.7f*split));
        return float4(.041f,.09f+.29f*water,.285f-.09f*water,1.f-.32f*chip);
    }
    if(mat==58||mat==59){
        bool pale=albedo.r<albedo.g*1.58f;
        float clot=smoothstep(.08f,.4f,tide.y+.29f*tissue.y*mid);
        float ridge=clamp(mid*(tissue.x-.35f*tide.y)+grain.x,-.85f,.85f);
        float wet=mat==58&&!pale ? saturate(.63f-.52f*clot+.17f*ridge) : .03f;
        albedo*=max(.33f,.92f+.31f*tide.x+.22f*ridge-.26f*clot);
        n=unit(n-sideGradient(p,n,1.64f*mid*tissue.x+.79f*grain.y-1.29f*clot));
        rough=clamp(rough-.275f*wet+.19f*clot+.23f*grain.x,.22f,.81f);
        scatter=mat==58?.261f:.071f;
        return float4(.033f,wet,.162f+.2f*clot,1.f-.18f*clot);
    }
    if(mat==60){
        // No eye emission. Retain the wet film on the smaller moving
        // membrane, with a broader lobe than the exposed cornea.
        rough+=.073f*(1.f-mid);
        return float4(.024f,.74f,max(.093f,rough*.88f),.91f);
    }
    bool iron=mat==61;
    float oxide=smoothstep(-.091f,.386f,tide.x+mid*.37f*tissue.y+grain.y*.24f);
    albedo=mix(albedo,iron?float3(.13f,.043f,.018f):float3(.037f,.109f,.093f),oxide*.81f);
    albedo*=.86f+.47f*mid*tissue.y+.39f*grain.y;
    rough=clamp(rough+.19f*oxide+.24f*grain.x-.114f,.31f,.9f);
    n=unit(n-sideGradient(p,n,1.49f*mid*tissue.x+.91f*grain.y-2.3f*oxide));
    metal=(iron?.51f:.79f)*(1.f-.85f*oxide);
    return float4(.042f,0.f,.29f,.93f);
}
