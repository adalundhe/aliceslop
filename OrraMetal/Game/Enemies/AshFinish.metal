// Flight is charted before animation. Relief uses centimetres in the
// local body, attenuating poorly resolved facets before reconstruction.
float3 ashSlope(float3 p,float3 n,float h){
    float3 a=dfdx(p), b=dfdy(p);
    float3 pa=cross(b,n),pb=cross(n,a);
    float d=dot(a,pa);
    float3 g=(pa*dfdx(h)+pb*dfdy(h))*d/(d*d+.0000000000001f);
    return normalize(n-g*min(1.f,.29f/max(.000001f,length(g))));
}

float3 ashFilm(float thickness,float cosine){
    // Restricted colour excursion over a dark substrate. Only the
    // incident angle moves the tint. No screen-distance palette.
    float twoPaths=2.f*thickness*sqrt(1.23f+cosine*cosine);
    return .5f+.5f*cos(twoPaths*float3(.010177f,.011615f,.013931f));
}

float4 ashSubstrate(float3 p,float3 q,float2 uv,float3 view,int mat,float2 drive,
                 thread float3& albedo,thread float3& n,thread float& rough,
                 thread float& metal,thread float& scatter){
    float size=max(length(dfdx(q)),length(dfdy(q)));
    float pore=1.f-smoothstep(.018f,.106f,size);
    float legible=1.f-smoothstep(.144f,.63f,size);
    float dust=sin(dot(q,float3(2.74f,3.76f,4.26f))+.65f*cos(7.36f*q.y-2.93f*q.x));
    float furrow=sin(q.x*12.21f+q.y*9.61f-q.z*8.155f+1.74f*dust)*legible;
    float fleck=sin(dot(q,float3(27.16f,39.31f,-16.32f))+2.6f*furrow)*
                cos(dot(q,float3(17.36f,-33.42f,27.71f)))*pore;
    float age=saturate(.29f+.217f*dust+.307f*furrow+.275f*fleck);
    float v=saturate(abs(dot(n,view)));
    float edge=(1.f-v)*(1.f-v);
    if(mat==50){
        // Iridescent cuticle, smoky rubbed patches and dull, pitted wax.
        float brass=.13f+.15f*drive.x+.23f*edge;
        float3 fringe=ashFilm(186.f+12.f*dust+4.f*furrow,v);
        albedo*=float3(.92f,.88f,.82f)+brass*fringe;
        albedo+=float3(.016f,.044f,.073f)*fringe*(1.f-.74f*age);
        albedo=mix(albedo,albedo*float3(1.44f,.43f,.352f),.39f*age*age);
        metal=.45f-.32f*age;
        rough=clamp(rough+.146f*age+.065f*fleck,.188f,.618f);
        n=ashSlope(p,n,.012f*furrow-.007f*fleck);
        return float4(.037f,.186f*(1.f-.51f*age),.216f+.12f*age,.89f);
    }
    if(mat==51){
        // Individual polygonal lenses on the nearest three adults. A
        // finer facet field survives over the rest of the corneal dome.
        float2 g=float2(q.z,q.y-.67f*q.x)*float2(13.9f,15.22f);
        float2 a=fract(g/float2(1.f,1.73205f)+.5f)*float2(1.f,1.73205f)-float2(.5f,.8660254f);
        float2 b=fract(g/float2(1.f,1.73205f))*float2(1.f,1.73205f)-float2(.5f,.8660254f);
        float2 cell=dot(a,a)<dot(b,b)?a:b;
        float d2=dot(cell,cell);
        float lens=1.f-smoothstep(.11f,.303f,d2);
        // No sharp fixed white dots. A broad pale reflection travels
        // independently across each eye as the animal turns.
        n=ashSlope(p,n,.0085f*pore*lens);
        float honey=pore*(lens-.61f);
        albedo*=float3(1.11f,.881f,.797f)*(1.f+.43f*honey+.11f*furrow);
        rough=clamp(rough-.048f*honey+.041f*(1.f-pore),.126f,.315f);
        return float4(.042f,.493f+.118f*honey,.169f+.08f*(1.f-legible),.96f);
    }
    if(mat==52){
        // Both faces of this single membrane catch reflected and
        // transmitted light. Cross-veins are their own raised surfaces.
        if(dot(n,view)<0.f)n=-n;
        float channel=sin(13.41f*uv.y+3.16f*uv.x+.15f*furrow);
        float3 iridescence=ashFilm(314.f+39.f*channel+7.f*furrow,v);
        float strength=saturate(.08f+.42f*edge+.13f*channel);
        albedo=mix(albedo*float3(.57f,.604f,.64f),iridescence*float3(.139f,.18f,.21f),strength);
        albedo*=.86f+.14f*dust+.11f*fleck;
        n=ashSlope(p,n,.012f*channel+.002f*fleck);
        rough=.285f+.088f*age+.048f*drive.x;
        scatter=.35f;
        return float4(.034f,.169f+.111f*edge,.277f,.94f);
    }
    if(mat==53){
        albedo*=.946f+.24f*furrow;
        rough=clamp(rough+.107f*age,.209f,.697f);
        return float4(.024f,.093f,.31f,.849f);
    }
    albedo*=.775f+.313f*age+.146f*fleck;
    n=ashSlope(p,n,.011f*furrow+.006f*fleck);
    rough=clamp(rough+.133f*age,.274f,.746f);
    scatter=.135f;
    return float4(.022f,.068f,.39f,.86f);
}

// Accumulate discrete moisture on waxed cuticle. Keep the eyes
// relatively clear and the foil thin. Dirt remains in rubbed pits.
// Derivatives use the same bind coordinates under either wingbeat.
float4 ashFinish(float3 p,float3 q,float2 uv,float3 view,int mat,float2 drive,float4 exposure,
                 thread float3& albedo,thread float3& n,thread float& rough,
                 thread float& metal,thread float& scatter){
    float4 skin=ashSubstrate(p,q,uv,view,mat,drive,albedo,n,rough,metal,scatter);
    float footprint=max(length(dfdx(q)),length(dfdy(q)));
    float detail=1.f-smoothstep(.028f,.136f,footprint);
    float basin=sin(dot(q,float3(6.8f,-5.51f,8.92f))+.7f*sin(q.y*14.61f));
    float film=saturate(.46f+.27f*basin-.24f*n.z+.17f*rough);
    float disturbed=saturate(drive.y);
    float rake=dot(q,float3(2.1f,-.27f,3.77f))+.19f*basin;
    float crack=(1.f-smoothstep(.025f,.165f+footprint,abs(sin(rake))))*detail;
    float scar=disturbed*(.21f+.62f*crack+.17f*film);
    float debris=exposure.y*film*(mat==51?.085f:mat==52?.19f:.48f);
    float3 cell=q*float3(6.3f,6.9f,6.1f)+.12f*basin;
    float3 bead=fract(cell)-.5f;
    float drop=detail*(1.f-smoothstep(.028f,.143f,dot(bead,bead)))*exposure.z;
    float cover=saturate( (.18f+.72f*film)*exposure.x+.49f*drop );
    if(mat==51) cover*=.36f;
    // Remove oil at impact while retaining fresh water on the torn rim.
    float scour=saturate(debris+.69f*scar);
    albedo=mix(albedo,albedo*float3(.73f,.49f,.296f),scour);
    albedo*=1.f-.18f*cover;
    if(mat==52) albedo+=float3(.068f,.052f,.031f)*scar;
    rough=clamp(rough+.17f*scour-.15f*cover,.105f,.79f);
    skin.y=saturate(skin.y*(1.f-.53f*scour)+.44f*cover);
    skin.z=max(.106f,skin.z+.071f*scour-.094f*cover);
    n=ashSlope(p,n,.021f*drop-.031f*scar-.007f*debris*detail);
    return skin;
}
