// Dry substrate only. The independent deposition, pond and reflection
// passes consume this normal and roughness after the physical finish.
namespace quarry {
constexpr sampler repeatTile(filter::linear,mip_filter::linear,address::repeat,max_anisotropy(16));
inline float3 direction(float3 v){
    return v*rsqrt(max(1.e-20f,dot(v,v)));
}
// The maps are authored with +V down the image. Use the actual chart
// differentials for both handednesses, including an eave turned north.
inline float3 surfaceNormal(float3 n,float3 p,float2 uv,float2 slope){
    float3 dp=dfdx(p),dq=dfdy(p);
    float2 du=dfdx(uv),dv=dfdy(uv);
    float det=du.x*dv.y-dv.x*du.y;
    float3 x=direction(dp*dv.y-dq*du.y);
    float3 y=direction(dq*du.x-dp*dv.x);
    return direction(n+sign(det)*(slope.x*x+slope.y*y));
}
// These marks belong to the cut and its service history. Free and retained
// water, airborne deposition and coverage are evaluated after the substrate.
inline void worked(float3 p,float key,float2 local,float2 weather,
                   float3 fibre,float joint,float3 plane,
                   thread float3& base,thread float& rough){
    const float footprint=max(.006f,max(length(dfdx(p)),length(dfdy(p))));
    const float tooth=dot(fibre,float3(.2126f,.7152f,.0722f));
    const float grain=saturate(tooth*3.15f);
    float wash=weather.y;
    float dirt=weather.x;
    if(key==64.f){
        // At the sheer, wear follows the wale. At the water it follows a
        // common level even in an oblique panel. Preserve seams at both ends.
        float z=local.x+4.2f*(wash-.5f)+.96f*(grain-.45f);
        float b=max(.38f,.65f*footprint);
        float damp=1.f-smoothstep(-1.f-b,2.f+b,z);
        float crust=1.f-smoothstep(.19f,1.45f+b,abs(z));
        float stain=smoothstep(.35f,.69f,dirt+.08f*(1.f-grain));
        float w=abs(local.y+1.10f*(grain-.47f));
        float chafe=(1.f-smoothstep(.63f,3.8f+b,w))*smoothstep(.31f,.68f,wash+.09f*grain);
        // A weathered streak should lose contrast before it is subpixel.
        chafe*=min(1.f,3.9f/footprint);
        crust*=min(1.f,1.37f/footprint);
        base*=mix(float3(1.f),float3(.53f,.72f,.53f),damp*(.49f+.51f*stain));
        base+=float3(.038f,.043f,.021f)*crust*(.09f+.91f*stain);
        base=mix(base,float3(.146f,.085f,.040f)*(.59f+grain),.68f*chafe);
        rough=clamp(rough+.13f*crust*stain-.18f*chafe-.10f*damp,.34f,.92f);
        return;
    }
    bool freight=key>=5000000.f;
    orra::joiner::Frame f{key,local};
    float2 d=orra::joiner::gap(f);
    float end=d.x,edge=d.y;
    float3 planeDir=plane;
    float below=max(0.f,p.z);
    // Wind-driven splash on low rising members only. Planking below
    // grade and the upstairs joinery have a separate exposure.
    float toe=(p.z>=0.f?1.f:0.f)*(1.f-smoothstep(0.f,.82f,abs(planeDir.z)))*
               (1.f-smoothstep(7.f,16.f+46.f*wash,below));
    float age=freight?orra::joiner::die(key).age:.26f;
    auto face=orra::graph::Boatyard::evaluate({end,edge,dirt,wash,joint,grain,age});
    float scale=min(1.f,min(1.6f/max(.01f,footprint),orra::joiner::halfSize(key).y*.5f));
    float scuff=scale*face.rub;
    float fade=1.f-smoothstep(1.5f,8.f,footprint);
    float fissure=fade*face.crack;
    float tannin=face.damp*(1.f-.42f*grain);
    float mist=toe*smoothstep(.16f,.86f,dirt+joint);
    base*=1.f-.29f*tannin-.38f*fissure;
    base*=mix(float3(1.f),float3(.53f,.54f,.49f),mist);
    base+=float3(.035f,.024f,.016f)*scuff;
    rough=clamp(rough+.105f*fissure+.088f*tannin-.20f*scuff-.054f*mist,.30f,.93f);
    if(freight){
        auto mark=orra::joiner::die(key);
        float2 q=float2((float(mark.slat)-3.f)*22.f+10.f*local.x,55.f*local.y);
        float wear=abs(abs(q.x)-(mark.spacing-6.f)+1.4f*(wash-.5f));
        float drop=54.f-q.y;
        float iron=(1.f-smoothstep(.8f,3.4f+wash*2.f,wear))*
                   (1.f-smoothstep(17.f,28.f+25.f*mark.stain,drop))*smoothstep(-1.f,4.f,drop);
        // Iron tannate darkens timber below the shoe. Loose oxide lies
        // on the fibres beside it. Neither is a second flat polygon.
        base*=1.f-.61f*iron;
        base+=float3(.055f,.016f,.004f)*iron*wash;
        float width=max(.078f,.62f*footprint);
        float sdf=orra::joiner::edgeOfMark(local,mark);
        float pigment=1.f-smoothstep(-width,width,sdf+.57f*(wash-.35f)*fade);
        float coast=smoothstep(.045f,.65f+width*.24f,edge);
        float chip=face.chip*fade;
        pigment*=coast*(1.f-.91f*chip)*(mark.splice?.035f:.92f);
        pigment*=min(1.f,5.f/footprint);
        float3 paint=float3(.74f,.635f,.448f)*(1.f-.39f*age);
        base=mix(base,paint*(.61f+.40f*grain)*(1.f-.36f*joint),pigment);
        rough=mix(rough,.55f+.16f*wash,pigment);
    }
}

inline void finish(float3 p,float2 uv,int mat,float tag,float key,float2 local,
                   thread float3& n,thread float3& base,thread float& rough,
                   texture2d_array<float> colour,texture2d_array<float> relief,
                   texture2d<float> brick,texture2d<float> reliefBrick, texture2d<float> wood,
                   float3 V = float3(0.f)){
    // Coarse wash survives changes in geometric detail. Brick courses
    // and individual stock are sampled in their own, smaller charts.
    float2 metres=uv*float2(1.f,-1.f);
#ifdef ORRA_RENDER_PBR_PARALLAX_RELIEF_H_INCLUDED
    const bool hasView=dot(V,V)>.25f;
    const float3 dPdx=dfdx(p),dPdy=dfdy(p);
    const float worldFootprint=max(length(dPdx),length(dPdy));
    const float pomFade=hasView?engine::render::parallax::distanceFade(worldFootprint,1.8f,10.5f):0.f;
#else
    (void)V;
#endif
    if(mat==47){
        float3 plane=n;
        float2 st=tag==10.f?uv:metres*.5f;
        const float2 dStX=dfdx(st),dStY=dfdy(st);
#ifdef ORRA_RENDER_PBR_PARALLAX_RELIEF_H_INCLUDED
        if(pomFade>.005f){
            const float2 uvPerCm=engine::render::parallax::uvParallaxPerDepth(V,plane,dPdx,dPdy,dStX,dStY,.30f);
            st=engine::render::parallax::steepPomArray(relief,repeatTile,4u,st,dStX,dStY,uvPerCm,1.0f,pomFade,3u,5u).uv;
        }
#endif
        const gradient2d stGrad(dStX,dStY);
        float3 fibre=wood.sample(repeatTile,st,stGrad).rgb;
        float4 worn=relief.sample(repeatTile,st,4,stGrad);
        float joint=1.f-worn.a;
        float3 tannin=.44f+2.4f*fibre;
        float dirt=joint*(.52f+.34f*worn.b);
        base*=tannin*(1.f-.54f*dirt);
        n=surfaceNormal(n,p,st,(worn.rg*2.f-1.f)*.76f);
        rough=clamp(.18f+.59f*worn.b+.17f*dirt,.31f,.92f);
        if(tag==10.f&&key>=64.f){
            // Scan channel B is broad grime, A is a fine runnel laid
            // along the grain. The hull retains its actual tide height.
            float2 f=colour.sample(repeatTile,st.yx*float2(.68f,.96f),4).ba;
            worked(p,key,local,f,fibre,joint,plane,base,rough);
        }
        return;
    }
    float cavity=1.f;
    if(mat==42){
        float2 st=metres*(100.f/144.f);
        const float2 dStX=dfdx(st),dStY=dfdy(st);
#ifdef ORRA_RENDER_PBR_PARALLAX_RELIEF_H_INCLUDED
        if(pomFade>.005f){
            const float2 uvPerCm=engine::render::parallax::uvParallaxPerDepth(V,n,dPdx,dPdy,dStX,dStY,.30f);
            st=engine::render::parallax::steepPomArray(colour,repeatTile,4u,st,dStX,dStY,uvPerCm,1.4f,pomFade,0u,6u).uv;
        }
#endif
        const gradient2d stGrad(dStX,dStY);
        float3 fired=brick.sample(repeatTile,st,stGrad).rgb;
        float2 slope=reliefBrick.sample(repeatTile,st,stGrad).rg*2.f-1.f;
        float2 course=colour.sample(repeatTile,st,4,stGrad).rg;
        // Fired faces retain the site tint. Mortar and recessed joints
        // keep their own cavity and pigment.
        cavity=course.x;
        base*=float3(.44f,.52f,.53f)+fired*float3(1.92f,2.69f,2.83f);
        base*=.48f+.52f*cavity;
        n=surfaceNormal(n,p,st,slope*.84f);
        rough=.37f+.53f*course.y;
    }else{
        // Physical roof pitches have a chart with their own eave.
        // Flashings and other small stone members have no fake courses.
        bool slates=mat==46&&tag==9.f;
        bool blocks=mat==43&&tag==8.f;
        uint plate=slates?2u:blocks?1u:0u;
        float2 st=slates?uv:metres*(blocks?100.f/337.f:1.f);
        const float2 dStX=dfdx(st),dStY=dfdy(st);
#ifdef ORRA_RENDER_PBR_PARALLAX_RELIEF_H_INCLUDED
        if(pomFade>.005f){
            const float2 uvPerCm=engine::render::parallax::uvParallaxPerDepth(V,n,dPdx,dPdy,dStX,dStY,.30f);
            const float maxDepthCm=slates?1.2f:(blocks?1.6f:1.1f);
            st=engine::render::parallax::steepPomArray(colour,repeatTile,plate,st,dStX,dStY,uvPerCm,maxDepthCm,pomFade,3u,6u).uv;
        }
#endif
        const gradient2d stGrad(dStX,dStY);
        float4 tint=colour.sample(repeatTile,st,plate,stGrad);
        float4 wall=relief.sample(repeatTile,st,plate,stGrad);
        cavity=tint.a;
        base*=tint.rgb*2.f*(.67f+.33f*cavity);
        float scale=slates?.88f:blocks?.93f:.71f;
        n=surfaceNormal(n,p,st,(2.f*wall.rg-1.f)*scale);
        rough=mat==46?clamp(wall.b-(slates?.14f*wall.a:.23f),.24f,.75f):wall.b;
        if(mat==46)return;
    }
    // Independent vertical and horizontal wavelengths prevent the foot
    // stains from tiling at the scale of an individual brick face.
    float2 weather=colour.sample(repeatTile,metres*float2(.147f,.071f),4).ba;
    float wall=saturate(1.f-abs(n.z));
    float rise=max(0.f,p.z);
    auto residue=orra::graph::BuildingSkin::evaluate({rise,weather.x,weather.y,cavity,wall});
    float deposit=residue.soot*(.44f+.56f*wall);
    base*=1.f-float3(.29f,.295f,.26f)*deposit;
    base*=1.f-float3(.45f,.29f,.36f)*residue.toe;
    base+=float3(.059f,.054f,.047f)*residue.bloom*cavity;
    rough=clamp(rough+.083f*deposit-.065f*residue.toe+.037f*residue.bloom,.29f,.96f);
}
inline void oxide(float3 p,float2 uv,float mark,thread float3& n,thread float3& base,
                  thread float& rough,thread float& metal,
                  texture2d_array<float> colour,texture2d_array<float> relief){
    float2 st=uv*float2(1.f,-1.f);
    float4 trace=colour.sample(repeatTile,st,3);
    float4 pits=relief.sample(repeatTile,st,3);
    // Retain bright rubbed lands and the copper of high red reflectance.
    float age=mark<=-4.f?saturate(-mark-4.f):.28f;
    float preserve=smoothstep(.053f,.27f,base.r-base.b);
    float loss=smoothstep(.49f,.93f,pits.a)*(.12f+.64f*age)*smoothstep(.18f,.53f,rough);
    float3 ox=mix(float3(.108f,.043f,.019f),float3(.051f,.112f,.091f),preserve);
    base=mix(base*(.82f+.36f*trace.rgb),ox*(trace.rgb*1.48f+.22f),loss);
    base*=.64f+.36f*trace.a;
    metal*=1.f-loss;
    rough=clamp(rough+(pits.b-.5f)*.19f+.28f*loss,.115f,.94f);
    n=surfaceNormal(n,p,st,(2.f*pits.rg-1.f)*(.33f+.52f*loss));
}
inline void fines(float2 metres,street::Bed bed,thread float3& n,thread float3& base,
                  thread float& rough,texture2d_array<float> colour,texture2d_array<float> relief){
    // Replace only the top finish. The reservoir and its bed elevation
    // remain the authority for the retained and mobile water layers.
    float2 st=metres*(100.f/450.f);
    float4 tint=colour.sample(repeatTile,st,5);
    float4 grains=relief.sample(repeatTile,st,5);
    float accumulated=saturate(.87f*bed.shoulder+.38f*bed.joint+.56f*bed.grain-.51f*bed.polish);
    float soil=smoothstep(.53f,1.08f,tint.a+.47f*(accumulated-.32f));
    float shell=grains.a*accumulated;
    float3 earth=mix(float3(.038f,.027f,.016f),float3(.097f,.074f,.047f),tint.a);
    base=mix(base,earth*tint.rgb*2.f,soil*.87f);
    base=mix(base,float3(.245f,.217f,.185f),shell);
    rough=mix(rough,grains.b,max(shell,soil));
    float2 slope=(grains.rg*2.f-1.f)*(.24f*soil+shell);
    n=direction(n+float3(slope,0));
}
} // namespace quarry
