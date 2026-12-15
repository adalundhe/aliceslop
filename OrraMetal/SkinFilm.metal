// Shared by Nell and the procession. All dimensions are bind centimetres.
// The simulation supplies the water, dust, recent wetting and agitation.
// Only the normal is reconstructed in the deformed world frame.
float3 unit(float3 v);
float3 sideGradient(float3 p,float3 n,float height);
float2 workshopField(float2 xy);

enum FilmRegion { ComplexionFilm,DigitFilm,OuterFilm,HandFilm,HornFilm,CereFilm,ScaleFilm,WitnessFilm,NailFilm };
struct SkinFilm {
    float3 load;       // water, remaining sediment, resolved water caps
    float3 sites;      // retention, dirt affinity, fold
    float oil,roughShift;
};

// The trace of the rest normal derivative in the surface tangent plane.
// Opposing principal curvatures cancel at a saddle. Convex knuckles shed
// dirt while the concave skin on either side retains it.
float cutaneousFold(float3 q,float3 n,float scale){
    float3 x=dfdx(q),y=dfdy(q);
    float3 r=cross(y,n),s=cross(n,x);
    float det=dot(x,r);
    float trace=dot(r,dfdx(n))+dot(s,dfdy(n));
    float concave=-.5f*trace*det/(det*det+1.e-16f);
    return smoothstep(.19f,1.24f,concave*scale);
}

// A sphere intersects the surface without a projected UV seam. Each
// cap fits inside its own cell, including the return at its lip. Filter
// its core and lip together before a moving pixel can resolve one alone.
float2 filmCell(float3 chart,float radius,float pitch){
    float coverage=1.f-smoothstep(.35f*radius,1.76f*radius,pitch);
    if(coverage<=0.f)return float2(0.f);
    uint3 i=as_type<uint3>(int3(floor(chart)));
    uint h=i.x*374761393u+i.y*668265263u+i.z*2246822519u;
    uint3 seed=(h^(h>>13u))*uint3(3266489917u,1597334677u,277803737u);
    float3 r=float3(seed^(seed>>16u))*(1.f/4294967296.f);
    float3 v=fract(chart)-(.239f+.522f*r);
    float size=radius*(.68f+.32f*fract(dot(r,float3(3.13f,5.57f,7.83f))));
    float d=dot(v,v)/max(.00001f,size*size);
    float bowl=1.f-smoothstep(.04f,.81f,d);
    float lip=smoothstep(.26f,.68f,d)*(1.f-smoothstep(.68f,1.14f,d));
    return coverage*float2(bowl,lip);
}

// The same coordinates drive capillary retention, pore absorption,
// surface height and gloss. Vary aperture and depth within a region,
// never the frequency of the chart across a moving fold.
SkinFilm laySkinFilm(float3 p,float3 q,float3 restN,float4 exposure,FilmRegion region,int actor,
                     float2 climate,float sebum,float gather,float intact,
                     thread float3& base,thread float3& n){
    bool face=region==ComplexionFilm,digit=region==DigitFilm;
    bool palm=region==HandFilm,horn=region==HornFilm;
    bool cere=region==CereFilm,scales=region==ScaleFilm;
    bool witness=region==WitnessFilm,nail=region==NailFilm;
    bool human=face||digit||witness||nail;
    float variant=fract(.754877666f*(float(actor)+1.29f));
    float scale=human?1.f:palm||horn?5.6f:cere||scales?2.83f:2.31f+2.73f*variant;
    float footprint=max(length(dfdx(q)),length(dfdy(q)));
    float fold=cutaneousFold(q,restN,scale);
    fold=saturate(fold+gather*(1.f-fold));
    float3 b=float3(.8f*q.x+.6f*q.y,
                    -.48f*q.x+.64f*q.y+.6f*q.z,
                    .36f*q.x-.48f*q.y+.8f*q.z);
    b=b/scale+float3(4.57f,9.31f,2.79f)*variant;
    float pitch=footprint/scale;
    float2 drift=workshopField((b.xz+.31f*b.yx)*.85f)*(1.f-smoothstep(.23f,.71f,pitch));
    float2 grain=workshopField((b.zy-.47f*b.xy)*4.26f+.54f*drift)*(1.f-smoothstep(.057f,.154f,pitch));
    float2 speck=workshopField((b.yx+.38f*b.zx)*14.39f+.26f*grain)*(1.f-smoothstep(.016f,.042f,pitch));

    // Material 39 on the two giant hands has its own palmar and dorsal
    // pore fields. Keep this contribution off that sculpt and off keratin.
    float2 pores=0.f;
    if(!palm&&!horn&&!scales&&!nail){
        float extent=.66f+.29f*variant;
        if(face){
            float y=abs(q.y);
            float front=smoothstep(3.4f,6.8f,q.x);
            float nose=(1.f-smoothstep(1.11f,2.18f,y))*(1.f-smoothstep(1.64f,2.98f,abs(q.z-153.6f)));
            float cheek=(1.f-smoothstep(1.76f,3.4f,abs(y-3.74f)))*
                        (1.f-smoothstep(1.43f,2.47f,abs(q.z-152.61f)));
            float brow=(1.f-smoothstep(1.97f,3.21f,abs(q.z-159.16f)))*(1.f-smoothstep(2.7f,5.8f,y));
            float lid=smoothstep(1.13f,1.91f,y)*(1.f-smoothstep(3.71f,4.61f,y))*
                      (1.f-smoothstep(.58f,1.37f,abs(q.z-155.33f)));
            extent=(.29f+front*(.62f*nose+.49f*cheek+.28f*brow))*(1.f-.89f*lid);
        }else if(digit){
            extent=.41f+.36f*fold+.19f*climate.x;
        }else if(witness){
            extent=.49f+.23f*fold;
        }else if(cere){
            extent=.86f;
        }
        extent=saturate(extent+.27f*grain.x+.15f*drift.y);
        float rate=witness?8.45f:face?10.2f:digit?11.7f:cere?6.1f:4.37f+2.1f*variant;
        float3 lattice=b*rate;
        float2 wide=filmCell(lattice,.141f+.081f*extent,rate*pitch);
        float2 fine=filmCell(lattice.zxy*1.48f+float3(.41f,1.83f,.76f),.196f,1.48f*rate*pitch);
        pores=(wide+.65f*fine)*extent;
    }

    // Match the independent retained rain and Drift fields in nell_rain.py.
    // NW01 already limits retention beneath the fingerless glove. The Rest
    // face chart also includes broken film and fine ash in its two fields.
    float4 e=saturate(exposure);
    if(nail)e.y=0.f;
    float islands=smoothstep(-.21f,.21f,drift.x+.58f*grain.y+.24f*speck.y);
    float flakes=smoothstep(-.088f,.266f,speck.x+.49f*grain.x+.62f*drift.y);
    float dirt=nail?0.f:human?climate.y:climate.y*(.58f+.61f*islands)+.35f*fold;
    float retention=saturate(climate.x*(1.f+.21f*fold+.27f*drift.y+.14f*grain.x));
    float wash=e.x*retention;
    float wet=wash*(1.f-.24f*e.w*(1.f-fold));
    float trapped=saturate(.88f*fold+.45f*pores.x);
    float deposit=e.y*dirt*(.18f+.82f*islands)*(.28f+.72f*flakes);
    deposit+=e.y*trapped*(.34f+.66f*islands)*(face?.071f:human?.14f:.58f);
    deposit*=1.f-.88f*wash*(1.f-.74f*trapped);
    deposit=min(deposit,face?.27f:human?.22f:.78f);

    // Fine pinned caps settle into the retained film as rain stops.
    // Agitation sheds them first on exposed ridges. No motion is keyed
    // to rendering time, so repeated submissions at one tick agree.
    float caps=0.f;
    if(e.z>0.f&&e.x>0.f){
        float rate=human?4.76f:2.94f;
        float2 drop=filmCell(b*rate+float3(6.73f,.73f,3.32f),.211f,rate*pitch);
        caps=saturate(drop.x+.18f*drop.y)*e.z*smoothstep(0.f,.34f,wet)*(1.f-.56f*e.w);
    }
    wet=saturate(wet+(1.f-wet)*caps);
    float oil=sebum*(1.f+.14f*grain.y+.22f*speck.x-.21f*pores.x);
    float fine=(.44f*grain.x+.56f*speck.y);
    float roughShift=.042f*fine+.071f*pores.x-.033f*pores.y;
    float relief=nail?0.f:(.00082f*fine-.00287f*pores.x+.00092f*pores.y)*(1.f-.71f*wet);
    // 38 micrometres at .65 strength for the sediment in the source
    // shader. The cap height is a shading relief, not extra geometry.
    relief+=.00247f*deposit+.017f*caps+.0023f*wet*grain.y;
    float3 slope=sideGradient(p,n,relief*scale/.013965f);
    float3 tint=(1.f-wet*float3(.19f,.22f,.24f))*(1.f-deposit*float3(.85f,.881f,.912f));
    tint*=1.f+.028f*pores.y-.109f*pores.x;
    if(intact>0.f){
        base*=mix(float3(1.f),tint,intact);
        n=unit(n-intact*slope);
    }
    return SkinFilm{intact*float3(wet,deposit,caps),intact*float3(retention,saturate(dirt),fold),
                    mix(sebum,saturate(oil+.72f*wet),intact),intact*roughShift};
}


// Keep the original actor's primary lobe and its own cavity, pigment
// and scatter. Deposits broaden and interrupt the existing return.
// A fresh wet cap is narrower than a film held in the surrounding skin.
void finishActorFilm(SkinFilm film,float sebum,float intact,thread float& rough,thread float& scatter,
                     thread float& coat,thread float& width){
    float wet=film.load.x,grit=film.load.y,drops=film.load.z;
    float lipid=film.oil-sebum-.72f*wet;
    float dry=coat*(1.f+lipid)+.26f*max(0.f,lipid);
    coat=saturate(mix(dry,.65f+.18f*drops,wet)*(1.f-.85f*grit));
    width=mix(width,.187f-.045f*drops,wet)+.061f*grit;
    rough+=film.roughShift+.179f*grit-.093f*wet-.079f*lipid;
    rough=mix(rough,clamp(rough,.173f,.924f),intact);
    scatter*=1.f-.19f*grit;
}
