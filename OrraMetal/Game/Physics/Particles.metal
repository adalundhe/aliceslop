// Bound after the material and particle light functions. A box has six
// faces, twelve bevels and eight corner triangles. Depth consumes exactly
// the same vertices, including the local construction bevel.
inline float3 fragmentTurn(float4 q,float3 p){
    return p+2.f*cross(q.xyz,cross(q.xyz,p)+q.w*p);
}
struct ChipVertex {
    float3 position,normal;
};
inline ChipVertex dressedBox(uint vertexID,float3 halfSize) {
    float b=min(.57f,.23f*min(halfSize.x,min(halfSize.y,halfSize.z)));
    float3 inner=halfSize-b;
    uint panel=vertexID/6;
    uint i=vertexID%6;
    bool upper=i==2||i==4||i==5;
    bool right=i==1||i==2||i==4;
    float3 n=0.f,corner=0.f;
    if(panel<6) {
        uint k=panel/2;
        n[k]=panel%2 ? 1.f : -1.f;
        corner[k]=n[k];
        corner[(k+1)%3]=right ? 1.f : -1.f;
        corner[(k+2)%3]=upper ? 1.f : -1.f;
        return {inner*corner+b*n,n};
    }
    if(panel<18) {
        uint edge=panel-6;
        uint k=edge/4,x=(k+1)%3,y=(k+2)%3;
        corner[k]=right ? 1.f : -1.f;
        n[x]=corner[x]=edge&1u ? 1.f : -1.f;
        n[y]=corner[y]=edge&2u ? 1.f : -1.f;
        float3 p=inner*corner;
        uint axis=upper?x:y;
        p[axis]+=b*corner[axis];
        return {p,n*.70710678f};
    }
    uint tri=(vertexID-108)/3;
    corner=float3(tri&1u ? 1.f : -1.f,tri&2u ? 1.f : -1.f,tri&4u ? 1.f : -1.f);
    float3 p=inner*corner;
    p[vertexID%3]+=b*corner[vertexID%3];
    return {p,corner*.57735027f};
}
// Both passes resolve a member's immutable bind-space surface. Slot
// zero covers ordinary loose fragments. Clear panes use the volume pass.
struct MarkerCorner { float4 p,n,tint; };
inline ChipVertex particleCorner(const device MarkerCorner* corners,const device ParticleInstance& q,
                                 uint vid,thread float3& tint) {
    uint slot=uint(q.exposure.w);
    if(!slot){tint=1.f;return dressedBox(vid,q.extent.xyz);}
    const device MarkerCorner& c=corners[slot*132u+vid];
    tint=c.tint.xyz;
    return {c.p.xyz,c.n.xyz};
}
vertex float4 particleDepth(uint vid[[vertex_id]],uint id[[instance_id]],
        const device ParticleInstance* items[[buffer(0)]],constant View& v[[buffer(1)]],
        const device MarkerCorner* corners[[buffer(4)]]) {
    const device ParticleInstance& q=items[id];
    float3 tint;
    float3 p=particleCorner(corners,q,vid,tint).position;
    return v.sun*float4(q.centre.xyz+fragmentTurn(q.rotation,p),1);
}
struct SolidVarying {
    float4 clip[[position]];
    float4 prior; // Match the pixel centre used by velocity().
    float3 p [[centroid_perspective]];
    float3 normal [[centroid_perspective]];
    float3 local [[centroid_perspective]];
    float3 tint [[centroid_perspective]];
    float3 attributes[[flat]];
    uint owner[[flat]];
};
vertex SolidVarying particleSolid(uint vid[[vertex_id]],uint id[[instance_id]],
        const device ParticleInstance* items[[buffer(0)]],constant View& v[[buffer(1)]],
        const device MarkerCorner* corners[[buffer(4)]]) {
    const device ParticleInstance& q=items[id];
    SolidVarying a;
    ChipVertex b=particleCorner(corners,q,vid,a.tint);
    a.local=b.position;
    a.p=q.centre.xyz+fragmentTurn(q.rotation,b.position);
    a.normal=fragmentTurn(q.rotation,b.normal);
    a.clip=v.now.clip*float4(a.p,1);
    float3 prev=q.prior.xyz+fragmentTurn(q.previous,b.position*q.former.xyz/max(q.extent.xyz,1.e-6f));
    a.prior=v.prev.clip*float4(prev,1);
    a.attributes=float3(q.centre.w,q.motion.w,q.prior.w);
    a.owner=id+1u;
    return a;
}
fragment Surface particleFinishSolid(SolidVarying a[[stage_in]],const device SurfaceDraw& layers[[buffer(9)]],
        constant OrraParticleCoefficients* optical[[buffer(5)]],constant View& v[[buffer(1)]],
        constant LocalShadows& maps[[buffer(3)]],depth2d<float> shadow[[texture(0)]],
        depth2d<float> windowMap[[texture(1)]],depth2d<float> moonMap[[texture(2)]],
        depth2d<float> other[[texture(3)]],depth2d<float> nearMoon[[texture(4)]],
        depth2d<float> nearWindow[[texture(5)]],texture3d<half> bounce[[texture(6)]],
        const device uint* transfer[[buffer(14)]],texture3d<float> heavens[[texture(42)]],texture2d<ushort> gasMap[[texture(9)]],
        depth2d<float> stroke[[texture(10)]],texture2d<half> districtCover[[texture(11)]]){
    uint m=uint(a.attributes.x);
    float3 n=unit(a.normal);
    float3 light=solidParticleLight(optical,m,a.p,n,a.attributes.y,v,maps,shadow,windowMap,
                                    moonMap,other,nearMoon,nearWindow,bounce,transfer,heavens,gasMap,stroke,districtCover,layers,a.owner,a.tint);
    // Fine variations are fixed in the object's coordinates. Fade the
    // grain when the sampling footprint exceeds the vein spacing.
    float pitch=max(length(dfdx(a.local)),length(dfdy(a.local)));
    float band=1.f-smoothstep(.12f,.46f,pitch);
    if(m==14) {
        float ring=length(a.local.xy+float2(21,13))+.13f*sin(a.local.z*.82f);
        light*=1.f+.13f*band*sin(7.f*ring+sin(2.f*ring));
    } else if(m==11||m==6) {
        float vein=dot(a.local,float3(1.27f,3.17f,.46f))+sin(a.local.x*.4f+a.local.z);
        light*=1.f+.052f*band*sin(vein+sin(vein*1.13f));
    }
    Surface s;
    // The liquid-index view still needs the solid's depth, but only
    // a liquid receiver may contribute an address or a measured index.
    s.color=(v.strandLod.y==45.f||v.strandLod.y==46.f)?half4(0.h):half4(half3(light),0.h);
    s.motion=a.attributes.z>0.f ? half2(velocity(a.prior,a.clip,v)) : half2(layer_history::unpairedSurface());
    s.skinLight=0;
    return s;
}

// Camera-relative finite shutter. Endpoints come from submitted
// samples. A camera cut or a new droplet only integrates local travel.
// A stationary surface and a repeated submission carry no lens jitter.
struct SprayVarying {
    float4 clip[[position]];
    uint instance[[flat]];
    float3 sweep[[flat]];
    float2 lens[[flat]];
};
vertex SprayVarying particleVolume(uint vertexID[[vertex_id]],uint id[[instance_id]],
        const device ParticleInstance* items[[buffer(0)]],constant View& v[[buffer(1)]],
        constant M4& unproject[[buffer(2)]]){
    const device ParticleInstance& q=items[id];
    float4 centre=v.now.clip*float4(q.centre.xyz,1);
    float3 sweep=0;
    if(q.exposure.x>0.f) {
        sweep=-q.motion.xyz*(100.f*q.exposure.x);
        if(q.exposure.y>0.f&&q.prior.w>0.f){
            float4 prev=v.prev.clip*float4(q.prior.xyz,1);
            prev.xy+=float2(2,-2)*v.strandLod.zw*prev.w;
            float4 old=unproject*prev;
            if(prev.w>cameraNearCm(v.prev.clip)&&old.w>1.e-6f)
                sweep=(old.xyz/old.w-q.centre.xyz)*q.exposure.y;
        }
    }
    float4 end=v.now.clip*float4(q.centre.xyz+sweep,1);
    const float nearCm=cameraNearCm(v.now.clip);
    float2 startXY=centre.xy/max(nearCm,centre.w),endXY=end.xy/max(nearCm,end.w);
    float2 track=(endXY-startXY)*v.viewport.xy;
    float track2=dot(track,track);
    float2 along=track2>.0001f?track*rsqrt(track2):float2(1,0);
    float2 crosswise=float2(-along.y,along.x);
    float2 side=float2(vertexID&1u?1.f:-1.f,vertexID&2u?1.f:-1.f);
    float nearest=min(centre.w,end.w);
    bool box=q.former.w>0.f;
    bool lens=!box&&q.exposure.x>0.f&&(uint(q.centre.w)==10u||uint(q.centre.w)==15u);
    float radius=max(q.extent.x,q.extent.y);
    float r=box?length(q.extent.xyz):max(radius,q.extent.z);
    float2 footprint=float2(1.f,0.f);
    if(lens){
        auto psf=drop_lens::footprint(radius,.5f*(centre.w+end.w),v.focus.x,
                                     v.now.eyes.w,v.viewport.w,q.exposure.w,nearCm);
        footprint=float2(psf.scale,psf.soft);
        r*=psf.scale;
    }else if(!box){
        // The non-liquid minimum radius depends on the fragment view
        // cosine. A bound with cos(theta)=1 also encloses oblique rays.
        float minimum=q.exposure.w*length(v.now.eyes.xyz-q.centre.xyz)/v.now.eyes.w;
        r*=max(1.f,minimum/max(.00001f,radius));
    }
    // Bound the footprint at either end. Perspective maps a segment
    // in front of the near plane to a straight line in the image.
    float2 ndc=max(abs(startXY),abs(endXY));
    float diagonal=length(ndc*v.viewport.xy);
    float span=(2.f*v.now.eyes.w+diagonal+1.5f)*r/max(nearCm,nearest-r)+2.f;
    float2 xy=(side.x<0.f?startXY:endXY)+(along*side.x+crosswise*side.y)*span/v.viewport.xy;
    if(nearest-r<=nearCm){
        // A near-plane crossing does not imply screen coverage.
        const auto x=drop_lens::projected(centre.x,end.x,centre.w,end.w,r,v.now.eyes.w,v.viewport.x,nearCm);
        const auto y=drop_lens::projected(centre.y,end.y,centre.w,end.w,r,v.now.eyes.w,v.viewport.y,nearCm);
        xy=x.empty()||y.empty()?float2(-2):float2(side.x<0.f?x.low:x.high,side.y<0.f?y.low:y.high);
    }
    return {float4(xy,.5f,1.f),id,sweep,footprint};
}
struct ParticleChord {
    float enter,leave;
    float3 normal;
    float height;
};
inline ParticleChord fragmentBox(float3 eye,float3 ray,float3 h) {
    float3 inv=copysign(1.f/max(abs(ray),1.e-8f),ray);
    float3 a=(-h-eye)*inv,b=(h-eye)*inv;
    float3 lo=min(a,b),hi=max(a,b);
    float entry=max(lo.x,max(lo.y,lo.z));
    uint k=entry==lo.x ? 0u : entry==lo.y ? 1u : 2u;
    float3 n=0;
    n[k]=-copysign(1.f,ray[k]);
    return {entry,min(hi.x,min(hi.y,hi.z)),n,1.f};
}
inline ParticleChord fragmentEllipsoid(float3 eye,float3 ray,float3 h) {
    // Solve about closest approach. A large eye-to-drop distance in
    // centimetres otherwise erases the discriminant for small radii.
    float3 e=eye/h,d=ray/h;
    float inv=1.f/dot(d,d);
    float t=-dot(e,d)*inv;
    float3 offset=fma(float3(t),d,e);
    float l2=1.f-dot(offset,offset);
    if(l2<=0.f)return {1,0,0,0};
    float halfLength=sqrt(l2*inv);
    return {t-halfLength,t+halfLength,unit((offset-d*halfLength)/h),l2};
}
fragment Traversed particleScatter(SprayVarying a[[stage_in]],
        Traversed previousLayers,
        constant OrraParticleCoefficients* optical[[buffer(5)]],constant View& v[[buffer(1)]],
        constant M4& unproject[[buffer(2)]],constant LocalShadows& maps[[buffer(3)]],
        const device ParticleInstance* items[[buffer(4)]],depth2d<float> shadow[[texture(0)]],
        depth2d<float> windowMap[[texture(1)]],depth2d<float> moonMap[[texture(2)]],
        depth2d<float> other[[texture(3)]],depth2d<float> nearMoon[[texture(4)]],
        depth2d<float> nearWindow[[texture(5)]],texture3d<half> bounce[[texture(6)]],
        const device uint* transfer[[buffer(14)]],texture3d<float> heavens[[texture(42)]],texture2d<ushort> gasMap[[texture(9)]],
        depth2d<float> stroke[[texture(10)]],texture2d<half> districtCover[[texture(11)]],
        const device SurfaceDraw& layers[[buffer(9)]],depth2d<float> sceneDepth[[texture(7)]],texture2d<float> sceneColor[[texture(8)]]){
    const device ParticleInstance& q=items[a.instance];
    float2 uv=a.clip.xy/v.viewport.xy;
    float2 ndc=(uv*2.f-1.f)*float2(1,-1);
    float4 sky=unproject*float4(ndc,0,1);
    float3 eye=v.now.eyes.xyz;
    float3 dir=unit(sky.xyz-eye*sky.w);
    float cosZ=dot(dir,float3(v.now.clip[0].w,v.now.clip[1].w,v.now.clip[2].w));
    float4 inv=q.rotation*float4(-1,-1,-1,1);
    float3 local=fragmentTurn(inv,eye-q.centre.xyz);
    float3 ray=fragmentTurn(inv,dir);
    float3 h=q.extent.xyz;
    float density=q.extent.w;
    bool box=q.former.w>0.f;
    bool wholeDrop=!box&&(uint(q.centre.w)==10u||uint(q.centre.w)==15u);
    bool useLens=wholeDrop&&q.exposure.x>0.f;
    float dilation=1.f;
    if(useLens){
        dilation=a.lens.x;
        h*=dilation;
        density/=dilation*dilation;
    }else if(!box){
        float minimum=q.exposure.w*length(local)*cosZ/v.now.eyes.w;
        float k=max(1.f,minimum/max(h.x,h.y));
        h*=k;
        dilation=k;
        density/=wholeDrop?k*k:k*k*k;
    }
    float3 drag=fragmentTurn(inv,a.sweep);
    DropWindow exposure={0.f,1.f,1.f};
    if(q.exposure.x>0.f){
        exposure=dropWindow(local/h,ray/h,drag/h);
        if(exposure.weight<=0.f)discard_fragment();
        local-=drag*exposure.phase;
        density*=(wholeDrop?exposure.duty:exposure.weight)*q.exposure.z;
    }
    ParticleChord chord=box ? fragmentBox(local,ray,h) : fragmentEllipsoid(local,ray,h);
    if(useLens){
        if(chord.height<=0.f)discard_fragment();
        float3 d=ray/h, u=drag/h;
        float3 drift=u-d*(dot(u,d)/dot(d,d));
        density*=drop_lens::profile(a.lens.y,chord.height,dot(drift,drift),exposure.duty);
        // The lens spreads energy laterally. It must not make a drop
        // in back of a wall reach through the wall along the view ray.
        float centre=.5f*(chord.enter+chord.leave);
        float radius=.5f*(chord.leave-chord.enter)/dilation;
        chord.enter=centre-radius;
        chord.leave=centre+radius;
        dilation=1.f;
    }
    const float nearCm=cameraNearCm(v.now.clip);
    float front=max(chord.enter,nearCm/cosZ);
    if(front>=chord.leave)discard_fragment();
    float behind=depthCm(sceneDepth.read(uint2(a.clip.xy)),v)/cosZ;
    float thickness=min(behind,chord.leave)-front;
    if(thickness<=.00001f)discard_fragment();
    // A complete lens covers projected area. Use the real
    // time-averaged internal distance for absorption only.
    if(wholeDrop){
        density*=thickness/max(.00001f,chord.leave-chord.enter);
        thickness*=exposure.weight/(dilation*max(1.e-7f,exposure.duty));
    }
    float3 p=eye+front*dir;
    float3 n=fragmentTurn(q.rotation,chord.normal);
    if(chord.enter<0.f)n=-dir;
    ParticleLight lit=transparentParticleLight(optical,uint(q.centre.w),p,n,q.motion.w,thickness,density,
        v,maps,shadow,windowMap,moonMap,other,nearMoon,nearWindow,bounce,transfer,heavens,gasMap,stroke,districtCover,sceneDepth,sceneColor,layers,layers.volumeBase+a.instance+1u);
    float z=front*cosZ;
    if(wholeDrop){
        float3 right=drop_image::horizontal(dir,v),down=cross(right,dir);
        float3 offset=fragmentTurn(q.rotation,(local+ray*(.5f*(chord.enter+chord.leave)))/h);
        float3 travel=fragmentTurn(q.rotation,.5f*exposure.duty*drag/h);
        float radius=max(q.extent.x,q.extent.y);
        float axial=.5f*(chord.enter+chord.leave)*cosZ;
        float pixels=v.now.eyes.w*radius/max(nearCm,axial);
        lit.radiance=dropImage(lit.radiance,dir,uv,axial,radius,pixels,
            drop_image::coordinates(offset,right,down),drop_image::coordinates(travel,right,down),
            v,sceneDepth,sceneColor,optical[uint(q.centre.w)].attenuationIor.w);
    }
    float alpha=1.f-exp(-lit.opticalDepth);
    float w=alpha*max(.001f,exp(-.115f*max(0.f,z-v.focus.x+9.f)));
    float3 oldLocal=(local+front*ray)*(q.former.xyz/h);
    float4 before=v.prev.clip*float4(q.prior.xyz+fragmentTurn(q.previous,oldLocal),1);
    float2 flow=q.prior.w>0.f ? velocity(before,a.clip,v) : float2(0);
    if(q.prior.w>0.f&&q.exposure.x>0.f){
        float4 now=v.now.clip*float4(q.centre.xyz,1);
        float4 then=v.prev.clip*float4(q.prior.xyz,1);
        flow=clamp(toUV(then)-toUV(now)+v.strandLod.zw,-1.f,1.f);
    }
    // Match the original binary16 quantization on fibre-free pixels.
    // Lens dilation and opacity scaling do not extend the geometric chord.
    const half4 pigment=half4(float4(lit.radiance*w,w));
    const half4 mask=half4(float4(lit.opticalDepth,flow*w,w*(z-v.focus.x)/32.f));
    return strata::place(previousLayers,float4(pigment),float4(mask),q.prior.w>0.f,
                         v.focus.x,z,min(behind,chord.leave)*cosZ);
}
