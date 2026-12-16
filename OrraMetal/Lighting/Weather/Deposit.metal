// The City owns canopy thresholds, phase changes and thaw. This function
// projects that weather state onto each receiving surface in world space.
// No frame count or per-surface integration. Detail repeats exactly over
// one district stride so a change of render origin cannot move a deposit.
inline float coverGrain(float2 xy,float repeats){
    float2 g=xy*(repeats/2500.f);
    float2 a=floor(g),u=g-a;
    float2 b=a+1.f;
    a-=repeats*floor(a/repeats);
    b-=repeats*floor(b/repeats);
    float4 h=fract(float4(a.x,b.x,a.x,b.x)*.1031f+float4(a.y,a.y,b.y,b.y)*.1359f);
    h=fract(h*(h+39.77f));
    u=u*u*(3.f-2.f*u);
    return mix(mix(h.x,h.y,u.x),mix(h.z,h.w,u.x),u.y);
}

inline float2 surfaceWeather(constant View& v,float4 weather,texture2d<half> cover,float3 p,float3 geom,int mat,
    thread float3& n,thread float3& colour,thread float& rough,thread float& metal,
    street::Bed bed,street_film::Sample water,float ior,float pitch){
    // Dry is observable state on a supported receiver. Cover suppresses
    // local precipitation but cannot stop water arriving from uphill.
    if(water.valid&&water.wetness<=0.f&&water.depthCm<=0.f&&v.climate.w<=0.f)return float2(0);
    const bool fromSky=!water.valid||v.climate.w>0.f;
    const float access=fromSky?shelter::exposure(cover,p,geom):0.f;
    if(access<=0.f&&!water.valid)return float2(0);
    float film=0.f,snow=0.f,slush=0.f,fine=.5f;
    if(access>0.f){
        float rise=saturate(geom.z);
        float wind=dot(geom.xy,-weather.xy);
        float liquid=max(0.f,v.moonDirection.w-weather.w-.37f*weather.z);
        float broad=mix(coverGrain(p.xy,32.f),.5f,smoothstep(18.f,75.f,pitch));
        fine=mix(coverGrain(p.xy,256.f),.5f,smoothstep(2.5f,9.f,pitch));
        const auto layer=orra::graph::GroundFilm::evaluate({rise,wind,liquid,pitch,broad,fine,v.climate.w,v.climate.z});
        snow=layer.snowMask;
        slush=layer.slush;
        if(!water.valid){
            const float damp=layer.wet,pool=layer.pooling;
            film=layer.filmCover;
            // Darkening depends on porosity. The exposed conductor and a glass
            // pane keep their underlying spectral reflectance when wetted.
            float pores=(mat==45?0.f:1.f-metal)*smoothstep(.18f,.68f,rough);
            colour*=1.f-.39f*pores*damp;
            rough=mix(rough,min(.145f,rough),saturate(.52f*damp+.48f*film));
            n=normalize(mix(n,geom,.53f*pool));
        }
    }
    if(water.valid){
        const float u2=dot(water.velocityMps,water.velocityMps);
        const float depth=pond::opticalDepthCm(water.depthCm,water.retainedMm,water.exposedMm);
        const auto top=water.grainMm>=0.f
            ?pond::measured(water.depthCm,water.retainedMm,water.wetness,u2,water.exposedFraction,water.exposedMm,water.grainMm)
            :pond::resolve(depth,water.retainedMm,water.wetness,u2,
                                     bed.localPocketCm,bed.porosity,pitch);
        // A diffuse return inside the liquid escapes through a cone of
        // projected solid angle pi/ior^2. Sum repeated diffuse returns
        // at the substrate, preserving the stone's colour per channel.
        const float escape=1.f/(ior*ior);
        const float3 rho=saturate(colour);
        const float3 regain=escape/(1.f-rho*(1.f-escape));
        float pores=saturate(.35f+.75f*bed.porosity)*top.pore;
        film=top.coverage;
        colour*=mix(float3(1.f),regain,mix(pores,1.f,film)*(1.f-metal));
        // Thin retained water coats the grains. Flow above the sill
        // levels the normal. A moving film partly follows the bed slope.
        float grain=mix(rough,min(rough,.325f),top.pore*(1.f-.44f*bed.porosity));
        const float moving=u2/(u2+.0064f);
        // Measured triangles already carry the grade. Only motion along
        // that grade tilts the interface away from a level free surface.
        const float2 slope=water.grainMm>=0.f
            ?water.velocityMps*(dot(water.velocityMps,geom.xy)/(max(.001f,geom.z)*(u2+.0064f)))
            :-bed.grade*moving;
        const float3 interfaceN=normalize(float3(slope,1.f));
        n=normalize(mix(n,interfaceN,top.level));
        const float gloss=top.gloss;
        rough=mix(grain,min(grain,gloss),top.level);
        slush=top.pore*(1.f-v.climate.w);
    }
    if(snow<=0.f)return float2(film,0.f);
    // A porous settled layer replaces the substrate, including metal.
    // Snow cover is persistent through dry intervals until the local thaw.
    float3 powder=float3(.79f,.814f,.842f)*(.9f+.13f*fine);
    colour=mix(colour,powder*(1.f-.26f*slush),snow);
    metal*=1.f-snow;
    rough=mix(rough,.84f-.24f*slush,snow);
    n=normalize(mix(n,geom,.71f*snow));
    return float2(film*(1.f-snow),snow);
}

