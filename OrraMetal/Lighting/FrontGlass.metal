// A wet filter redirects a fraction of the entrance pupil. Store
// premultiplied incident light and the displaced fraction on a smooth
// angular grid. Dry rays retain the exact current reconstructed picture.
namespace wet_lens {
constexpr sampler cone(filter::linear,mip_filter::linear,address::clamp_to_edge);

inline float3 directionOnDome(float2 uv){
    float2 q=2.f*uv-1.f;
    float r2=dot(q,q);
    // Extend the last angle into square corners for the mip chain.
    q*=rsqrt(max(1.f,r2));
    float z=saturate(1.f-r2);
    return float3(q*sqrt(1.f+z),z);
}
inline float2 domeAt(float2 planar,float z){
    return .5f+.5f*planar*rsqrt(1.f+z);
}

inline float3 directionSample(Exit q,float2 axis,float2 projection,texture2d<float> field,texture2d<float> dome){
    if(q.fraction<=0.f || q.ray.z<=0.f)return 0.f;
    const float2 size=float2(field.get_width(),field.get_height());
    const float2 scale=projection*size;
    const float2 ortho=float2(-axis.y,axis.x);
    const float area=scale.x*scale.y;
    const float domeDensity=float(dome.get_width()*dome.get_height())*.125f;
    const float iz=1.f/max(1.e-4f,q.ray.z);
    const float2 planar=axis*q.ray.x+ortho*q.ray.y;
    const float2 uv=.5f+planar*projection*iz;
    const float2 outside=size*(uv-saturate(uv));
    const float coneArea=q.solidAngle*area*iz*iz*iz;
    const float side=dot(outside,outside);
    float edge=smoothstep(0.f,4.f,side);
    float3 value=0.f;
    if(edge<1.f){
        float lod=.5f*log2(max(1.f,coneArea+4.f*side));
        value=field.sample(cone,saturate(uv),level(lod)).rgb*(1.f-edge);
    }
    // The angular film also resolves finite sources that are smaller
    // than a primary texel. Their flux replaces the unresolved part
    // of that opening. Never count the visible mantle twice.
    const float domeLod=.5f*log2(max(1.f,q.solidAngle*domeDensity));
    const float4 far=dome.sample(cone,domeAt(planar,q.ray.z),level(domeLod));
    if(far.w<1.f)value=max(value,(1.f-edge)*far.rgb);
    value+=edge*far.rgb;
    return q.fraction*value;
}
inline float3 transfer(Pencil pencil,float2 axis,float2 projection,texture2d<float> field,
                       float covered,texture2d<float> dome){
    float weight=0.f;
    float3 image=0.f;
    for(uint i=0u;i<8u;++i){
        const Stripe span=stripe(pencil,i);
        if(span.area<=0.f)continue;
        for(uint j=0u;j<6u;++j){
            const Exit q=refractAt(pencil,span,j);
            if(q.fraction<=0.f || q.ray.z<=0.f)continue;
            image+=directionSample(q,axis,projection,field,dome);
            weight+=q.fraction;
        }
    }
    return image*min(1.f,covered/max(1.e-9f,weight));
}
inline float4 gatherCrown(Crown c,float base,float2 axial,float2 projection,
                          texture2d<float> field,texture2d<float> dome){
    if(!(c.hi>c.lo))return 0.f;
    float4 result=0.f;
    for(uint panel=0u;panel<3u;++panel)
    for(uint i=0u;i<8u;++i)
    for(uint side=0u;side<2u;++side){
        const Crescent arc=crescent(c,panel,i,side!=0u);
        if(arc.area<=0.f)continue;
        for(uint j=0u;j<3u;++j){
            const Exterior q=acrossCrown(c,arc,crossCrown[j]);
            result.rgb+=directionSample(q.through,axial,projection,field,dome)
                       +directionSample(q.reflected,axial,projection,field,dome);
            result.w+=q.covered;
        }
    }
    if(result.w>0.f){
        const float corrected=intercepted(c,base,result.w);
        result.rgb*=corrected/result.w;
        result.w=corrected;
    }
    return result;
}

inline float4 gatherStream(Stream b,float2 axis,float2 projection,
                       texture2d<float> field,texture2d<float> dome){
    if(!(b.halfWidth>0.f))return 0.f;
    float3 image=0.f;
    float area=0.f;
    for(uint i=0u;i<8u;++i){
        const auto span=acrossFlow(b,i);
        if(span.area<=0.f)continue;
        area+=2.f*span.area;
        for(uint j=0u;j<6u;++j){
            const Exit q=throughFlow(b,span,j);
            image+=directionSample(q,axis,projection,field,dome);
        }
    }
    const float fraction=area/(3.14159265359f*b.p*b.p);
    const float covered=projectedFilm(b,area);
    return float4(image*(covered/max(1.e-9f,fraction)),covered);
}



// An advancing sheet has a different shape from the returning bead.
// Resolve its irregular edge and optical thickness over the aperture.
// All coordinates before projection are attached to the actual glass.
inline float4 rivulet(float4 axis,uint packed,float2 point,float3 eye,float2 projection,float pupil,float ior,
                     texture2d<float> field,texture2d<float> dome){
    const float radius=float((packed>>16)&32767u)/4096.f;
    const float h=float(packed&65535u)/262144.f;
    const float2 delta=axis.zw-axis.xy;
    const float length2=dot(delta,delta);
    if(length2<1.e-9f||h<=0.f||radius<=0.f)return 0.f;
    const float along=dot(point-axis.xy,delta)/length2;
    const float m=sqrt(length2);
    const float gap=abs(along-.5f)*m-.5f*m;
    if(gap>=pupil)return 0.f;
    const float2 n=float2(-delta.y,delta.x)/m;
    const float u=dot(point-axis.xy,n);
    if(abs(u)>radius+pupil)return 0.f;
    // Share an end plane with the next section. Its complementary
    // integral prevents a bright seam at every simulation step.
    const float inv=1.f/max(pupil,1.e-5f);
    // Integrate over the actual wet chord. A narrow thread can fall
    // between all the nodes of a quadrature over the whole pupil.
    const float lower=max(-1.f,(-radius-u)*inv);
    const float upper=min(1.f,( radius-u)*inv);
    if(lower>=upper)return 0.f;
    const float span=.5f*(upper-lower);
    const float centre=.5f*(upper+lower);
    constexpr float2 nodes[6] = {
        {-0.9324695142f,0.1713244924f},{-0.6612093865f,0.3607615730f},
        {-0.2386191861f,0.4679139346f},{ 0.2386191861f,0.4679139346f},
        { 0.6612093865f,0.3607615730f},{ 0.9324695142f,0.1713244924f}
    };
    float3 c=0.f;
    float path=0.f;
    const float3 glass=float3(eye.xy/ior,sqrt(max(.001f,1.f-dot(eye.xy,eye.xy)/(ior*ior))));
    // The same viewing cone reaches the thin path and the cap. Trace
    // through the actual parabolic cross section at each pupil station.
    const float sweep=2.f*h/radius;
    const float radiusLaw=min(1.f,pupil/radius);
    const float solidAngle=.000002f+.0012f*sweep*sweep*radiusLaw*radiusLaw;
    for(uint k=0u;k<6u;++k){
        const float2 p=nodes[k];
        const float x=centre+span*p.x;
        const float chord=sqrt(max(0.f,1.f-x*x));
        const float aperture=clamp(along*m*inv,-chord,chord)-clamp((along-1.f)*m*inv,-chord,chord);
        const float v=(u+x*pupil)/radius;
        if(abs(v)>=1.f)continue;
        const float lift=h*(1.f-v*v);
        const float w=(span/M_PI_F)*p.y*aperture*lift/(lift+.0012f);
        const float3 normal=normalize(float3(n*(sweep*v),1.f));
        const float ci=saturate(dot(normal,glass));
        const auto pass=transport::dielectric(ci,ior);
        if(pass.cosT>0.f){
            const float3 ray=ior*glass-(ior*ci-pass.cosT)*normal;
            c+=directionSample(Exit{ray,solidAngle,w*(1.f-pass.reflection)},float2(1,0),projection,field,dome);
        }
        path+=w;
    }
    return float4(c,path);
}
inline float4 filmEdge(float2 local,float radius,uint tag,float2 direction){
    const float r=max(.0001f,length(local));
    const float2 pt=local.x*direction+local.y*float2(-direction.y,direction.x);
    const float t=dot(pt,pt)>1.e-15f?atan2(pt.y,pt.x):0.f;
    const auto rim=rimAt(t,tag);
    const float2 radial=local/r;
    return float4((radial-float2(-radial.y,radial.x)*rim.derivative/rim.radius)/rim.radius,r/(radius*rim.radius),rim.radius);
}
// The outline, normal, wet height and curvature are derived from one
// height field. The ray enters through the plane but leaves above it.
// Normal is expressed in the rolling contact frame, length in mm.
struct Skin {
    float2 slope;
    float height,contact,curvature;
};
inline Skin interfaceAt(float2 p,Runner form,float radius,float4 bead,uint tag,
                        float2 axis,float strength,float recoil,float tilt) {
    const Skin miss={float2(0.f),0.f,1.f,0.f};
    const float station=runnerFrom(form,p.x/radius);
    const float line=runnerSlope(form,station);
    const float offset=p.y-radius*turnAt(form,station);
    const float v=offset*line;
    const float u=station*radius;
    if(u*u+v*v>radius*radius*2.35f)return miss;
    float4 profile=filmEdge(float2(u,v),radius,tag,axis);
    if(profile.z>=1.f)return miss;
    const float cap=1.f-bead.w*bead.w;
    const float d=profile.z;
    // Work in s = (distance / rim)^2. Each height profile has
    // unit integral on [0,1]. Redistribute water from the centre to
    // the moving contact line while retaining the total volume.
    const float t=d*d;
    const float t2=t*t,t3=t2*t,t6=t3*t3,t7=t6*t;
    const float ca=max(.0001f,1.f-cap*t);
    const float domeSlope=sqrt(cap)*d*rsqrt(ca);
    const float h=sqrt(max(0.f,(1.f-bead.w)/(1.f+bead.w)));
    const float mean=h*(3.f+h*h)/6.f;
    const float edgeMix=(.74f+.23f*strength)*smoothstep(.67f,.99f,bead.w)*recoil;
    // A single narrow mass pile-up sends the entire rim through
    // internal reflection. Split the rim between wider and tighter
    // profiles. Bound their combined slope at the wetted edge.
    const float tight=.12f+.65f*wetVariation(tag,23u);
    const float normalSlope=.85f+.70f*wetVariation(tag,22u);
    const float lip=clamp((normalSlope/max(.00001f,2.f*mean)-2.f)/
                          (mix(20.f,72.f,tight)-2.f),0.f,.78f);
    const float flat=2.f*(1.f-lip);
    const float broad=20.f*lip*(1.f-tight);
    const float narrow=72.f*lip*tight;
    const float sheet=mean*(1.f-t)*(flat+broad*t3+narrow*t7);
    const float sheetRate=2.f*mean*(flat+broad*t2*(4.f*t-3.f)+narrow*t6*(8.f*t-7.f));
    const float sheetSecond=2.f*mean*(flat+broad*t2*(28.f*t-15.f)+narrow*t6*(120.f*t-91.f));
    const float radialSlope=d*sheetRate;
    const float slope=mix(domeSlope,radialSlope,edgeMix);
    // The advancing end is fuller than the receding end. Tilt
    // the actual height, not the image. Linear tilt has zero net
    // volume on this contour (no first harmonic in q squared).
    const float lift=(sqrt(max(0.f,1.f-cap*t))-bead.w)/max(.0001f,sqrt(cap));
    const float2 radial=float2(u,v)*rsqrt(max(1.e-10f,u*u+v*v));
    const float2 along=(float2(1,0)-radial*radial.x)/profile.w+radial.x*profile.xy;

    const float2 gradient=profile.xy*slope*(1.f+tilt*d*radial.x)-tilt*mix(lift,sheet,edgeMix)*along;
    const float transverse=runnerBend(form,station)*offset/radius-line*turnSlope(form,station);
    const float2 localN=float2((gradient.x+gradient.y*transverse)/line,
                             gradient.y*line);
    const float liftMm=radius*mix(lift,sheet,edgeMix)*(1.f+tilt*d*radial.x);
    // Local angular support of a single quadrature cell. Use both
    // radial principal curvatures before contact-line distortion.
    // This recovers exactly 1/R^2 on a spherical water interface.
    const float roundRate=sqrt(cap)*rsqrt(ca);
    const float roundSecond=roundRate/ca;
    const float rate=mix(roundRate,sheetRate,edgeMix);
    const float second=mix(roundSecond,sheetSecond,edgeMix);
    const float unit=1.f/(1.f+slope*slope);
    const float curvature=abs(rate*second)*unit*unit/(radius*radius*profile.w*profile.w);
    return Skin{localN,liftMm,d,curvature};
}

inline Skin followRay(Skin wet,float2 p,float2 through,Runner form,float radius,float4 bead,uint tag,
                      float2 axis,float strength,float recoil,float tilt){
    // Intersect the oblique ray with the water surface f(p+m*z).
    // Two safeguarded Newton updates, bounded by the contact itself.
    float z=0.f;
    for(uint j=0u;j<2u;++j) {
        float change=(wet.height-z)/max(.25f,1.f+dot(wet.slope,through));
        if(abs(change)*length(through)<.0005f*radius)break;
        const float next=clamp(z+change,0.f,1.5f*radius);
        const Skin at=interfaceAt(p+next*through,form,radius,bead,tag,axis,strength,recoil,tilt);
        if(at.contact>=1.f||abs(at.height-next)>=abs(wet.height-z))break;
        z=next;
        wet=at;
    }
    return wet;
}

inline float4 lamella(float2 delta,float2 point,float2 uv,float3 eye,WetFoot f,float4 bead,float2 projection,
    float4 scale,uint tag,texture2d<float> field,texture2d<float> dome,thread float& wetted){
    const float2 axis=float2(f.x,f.y),ortho=float2(-f.y,f.x);
    const float2 local=float2(dot(axis,delta),dot(ortho,delta));
    float radius=bead.z;
    const float recoil=rimRecoil(tag);
    const float strength=rimStrength(tag);
    const float a=f.stretch;
    const float load=clamp((a-1.f)*.51f,0.f,1.f);
    const Runner form=runner(f,tag);
    const float limit=skinLimit(tag);
    if(abs(local.y)>radius*(limit/form.front+turnBound(form,limit))+scale.z||
       local.x>radius*runnerAt(form,limit)+scale.z||
       local.x<radius*runnerAt(form,-limit)-scale.z)return 0.f;
    const float3 glass=float3(eye.xy/scale.w,sqrt(max(.001f,1.f-dot(eye.xy,eye.xy)/(scale.w*scale.w))));
    float3 colour=0.f;
    float mass=0.f;
    // Finite pupil. Spiral samples are
    // deterministic under camera movement, history resets and cuts.
    const float tilt=load*(.34f+.28f*strength);
    const float2 through=float2(dot(glass.xy,axis),dot(glass.xy,ortho))/glass.z;
    constexpr uint samples=28u;
    const float subArea=3.141592654f*scale.z*scale.z/float(samples);
    for(uint k=0u;k<samples;++k){
        const float angle=2.39996323f*float(k);
        const float2 p=local+scale.z*sqrt((float(k)+.5f)/float(samples))*float2(cos(angle),sin(angle));
        Skin wet=interfaceAt(p,form,radius,bead,tag,axis,strength,recoil,tilt);
        if(wet.contact>=1.f)continue;
        wetted+=1.f/float(samples);
        const float d=wet.contact;
        wet=followRay(wet,p,through,form,radius,bead,tag,axis,strength,recoil,tilt);
        const float2 localN=wet.slope;
        const float3 n=normalize(float3(axis*localN.x+ortho*localN.y,1.f));
        const float ci=clamp(dot(n,glass),0.f,1.f);
        const auto path=transport::dielectric(ci,scale.w);


        // A very shallow sheet has a resolved, nearly undeviated
        // component. Leave it in the full resolution primary image.
        const float face=mix(.56f+.40f*strength,.13f+.32f*strength,recoil);
        const float rim=smoothstep(.43f,.97f,d);
        const float cover=mix(face,.76f+.21f*strength,rim);
        const float weight=cover/float(samples);
        // Map an area on the plate to an angular cell. At the critical
        // angle a finite ray bundle spans more than one texel. Using a
        // constant cone there produces a row of sparkles from one lamp.
        const float change=scale.w*ci-path.cosT;
        const float angular=subArea*wet.curvature*glass.z/max(.03f,ci);
        const float omega=clamp(angular*change*change/max(.04f,path.cosT),.0000001f,.5f);
        if(path.cosT>0.f){
            const float3 ray=scale.w*glass-(scale.w*ci-path.cosT)*n;
            colour+=directionSample(Exit{ray,omega,weight*(1.f-path.reflection)},float2(1,0),projection,field,dome);
        }
        // A glancing internal return may leave through the opposite
        // side of the film. Treat the second local surface as planar.
        if(path.reflection>.003f){
            const float3 inside=reflect(glass,n);
            const float3 other=normalize(float3(-n.xy,n.z));
            const float facing=dot(inside,other);
            if(facing>0.f){
                const auto exit=transport::dielectric(min(1.f,facing),scale.w);
                if(exit.cosT>0.f){
                    const float3 ray=scale.w*inside-(scale.w*facing-exit.cosT)*other;
                    colour+=directionSample(Exit{ray,max(omega,angular),weight*path.reflection*(1.f-exit.reflection)},float2(1,0),projection,field,dome);
                }
            }
        }
        mass+=weight;
    }
    return float4(colour,mass);
}


inline float4 gatherPupil(float2 uv,const device Index& index,const device float4* caps,
                           float4 scale,float2 projection,texture2d<float> field,texture2d<float> dome){
    uint cell=min(uint(uv.x*float(columns)),columns-1u)+min(uint(uv.y*float(rows)),rows-1u)*columns;
    uint present=index.present[cell];
    if(!present || scale.w==1.f)return 0.f;
    const float2 point=(uv-.5f)*scale.xy;
    const float3 eye=normalize(float3((uv-.5f)/projection,1.f));
    const float sinView=length(eye.xy);
    const float2 axial=sinView>1.e-7f?eye.xy/sinView:float2(1.f,0.f);
    const float2 lateral=float2(-axial.y,axial.x);
    float4 flux=0.f;
    float covered=0.f;
    while(present){
        const uint g=ctz(present);
        present&=present-1u;
        uint mask=index.mask[cell][g];
        while(mask){
            const uint id=g*32u+ctz(mask);
            const float4 bead=caps[id];
            const float fractionOfShutter=1.f-float(index.absent[id])*(1.f/65535.f);
            mask&=mask-1u;
            const float2 delta=point-bead.xy;
            const float d2=dot(delta,delta);
            const unsigned outline=index.outline[id];
            const uint tag=index.material[id];
            if((tag&0x80000000u)!=0u){
                // Packet::project emits every cap before the trails.
                // A trace underneath a bead shares its outer interface.
                // It can redirect only the uncovered pupil and shutter.
                if(covered>=1.f) return flux/max(1.f,flux.w);
                flux+=(1.f-covered)*rivulet(bead,tag,point,eye,projection,scale.z,scale.w,field,dome);
                continue;
            }
            if(tag!=0u){
                const WetFoot f=unpackFoot(outline,bead.w);
                float reach=bead.z*runnerBound(runner(f,tag),skinLimit(tag))+scale.z;
                if(d2<reach*reach){
                    float wetted=0.f;
                    flux+=fractionOfShutter*lamella(delta,point,uv,eye,f,bead,projection,scale,tag,field,dome,wetted);
                    covered+=fractionOfShutter*wetted;
                }
                continue;
            }
            if(outline){
                const WetFoot f=unpackFoot(outline,bead.w);
                const float reach=scale.z+bead.z*radialBound(f);
                if(d2>=reach*reach)continue;
                const float2 flow=float2(f.x,f.y);
                const float2 crossAxis=float2(-flow.y,flow.x);
                const float2 about=float2(dot(flow,delta),dot(crossAxis,delta));
                const float2 sight=float2(dot(flow,eye.xy),dot(crossAxis,eye.xy));
                const float2 g=float2(index.acceleration[0],index.acceleration[1]);
                const float2 gravity=float2(dot(flow,g)*f.stretch,dot(crossAxis,g)/f.stretch);
                const Stream b=stream(f,about,sight,boundedLoad(gravity,bead.z,bead.w),scale.z,bead.z,bead.w,scale.w);
                flux+=fractionOfShutter*gatherStream(b,flow,projection,field,dome);
                continue;
            }
            const float support=scale.z+projectedReach(bead.z,bead.w,sinView/eye.z);
            if(d2>=support*support)continue;
            const float d=sqrt(d2);
            const float fraction=overlap(scale.z,bead.z,d).fraction;
            if(fraction<1.f && sinView>bead.w){
                const float2 plane=float2(dot(delta,axial),dot(delta,lateral));
                const auto c=crown(scale.z,bead.z,plane,bead.w,scale.w,sinView,eye.z);
                flux+=fractionOfShutter*gatherCrown(c,fraction,axial,projection,field,dome);
            }
            if(fraction<=0.f)continue;
            const float2 axis=d>1.e-7f?delta/d:float2(1.f,0.f);
            const float2 tangent=float2(dot(eye.xy,axis),dot(eye.xy,float2(-axis.y,axis.x)));
            const float2 accel=float2(index.acceleration[0],index.acceleration[1]);
            const float2 localG=float2(dot(axis,accel),dot(float2(-axis.y,axis.x),accel));
            const Pencil cap=pencil(scale.z,bead.z,d,bead.w,scale.w,tangent,boundedLoad(localG,bead.z,bead.w));
            flux.w+=fraction*fractionOfShutter;
            if(cap.halfWidth>0.f)flux.rgb+=fractionOfShutter*transfer(cap,axis,projection,field,fraction,dome);
        }
    }
    return flux/max(1.f,flux.w);
}
}

// A small angular radiance hierarchy exists only for rays redirected
// through an occupied front element. The dry presentation pass retains
// the original full-resolution signal at every uncovered point.
fragment half4 coverRadiance(float4 pixel[[position]],texture2d<float> image[[texture(0)]],
                               constant float2& inverseSize[[buffer(2)]]){
    float3 sum=0.f;
    const float2 base=pixel.xy-.5f;
    for(uint i=0;i<8;++i)for(uint j=0;j<8;++j)
        sum+=image.sample(screen,(base+(float2(i,j)+.5f)*.125f)*inverseSize,level(0)).rgb;
    return half4(half3(sum*(1.f/64.f)),1.h);
}
fragment half4 collectCover(float4 pixel[[position]],constant View& v[[buffer(1)]],
        const device wet_lens::Index& index[[buffer(2)]],const device float4* caps[[buffer(3)]],
        constant float4& scale[[buffer(4)]],constant float2& inverseSize[[buffer(5)]],
        texture2d<float> field[[texture(1)]],texture2d<float> dome[[texture(2)]]){
    const float2 uv=pixel.xy*inverseSize;
    return half4(wet_lens::gatherPupil(uv,index,caps,scale,v.now.eyes.w/v.viewport.xy,field,dome));
}
fragment half4 rainLens(float4 pixel[[position]],constant View& v[[buffer(1)]],
        texture2d<float> frame[[texture(0)]],texture2d<float> flux[[texture(1)]]){
    const float2 uv=pixel.xy/v.viewport.xy;
    const float4 response=flux.sample(screen,uv);
    const float3 rgb=frame.sample(screen,uv).rgb*(1.f-response.w)+response.rgb;
    return displayImage(uv,rgb,v);
}

// The front filter intercepts rays from outside the frame. Parameterize
// its forward hemisphere by an equal-area disk. A texel subtends
// 8/(size.x*size.y) sr away from the outer border, including the pole.
fragment half4 coverDome(float4 pixel[[position]],constant View& v[[buffer(1)]],
        constant float& invSide[[buffer(6)]],texture2d<float> frame[[texture(0)]],
        const device uint* grid[[buffer(2)]],const device float4* fixtures[[buffer(3)]],
        constant LocalShadows& maps[[buffer(5)]],const device ushort* fixtureIDs[[buffer(8)]],
        constant DistrictMedia& medium[[buffer(10)]],const device uint* transfer[[buffer(14)]],
        depth2d<float> moonDepth[[texture(29)]],depth2d<float> windowMap[[texture(31)]],
        depth2d<float> nearMoon[[texture(33)]],depth2d<float> nearWindow[[texture(34)]],
        texture3d<half> indirect[[texture(35)]],texture2d<ushort> gasMap[[texture(36)]],
        texture2d<half> districtCover[[texture(39)]],depth2d<float> stroke[[texture(40)]],
        texture3d<float> heavens[[texture(42)]],ORRA_RAY_ARGUMENTS){
    const float2 uv=pixel.xy*invSide;
    const float3 d=wet_lens::directionOnDome(uv);
    const float2 forwardUV=.5f+(d.xy/max(.001f,d.z))*(v.now.eyes.w/v.viewport.xy);
    const bool onScreen=d.z>.001f&&all(forwardUV>=0.f)&&all(forwardUV<=1.f);
    // Reconstruct orthogonal camera rows without the temporal offsets.
    // Increasing image y is down, but the second row of clip is up.
    const float4x4 axes=transpose(v.now.clip);
    const float3 forward=unit(axes[3].xyz);
    const float3 right=unit(axes[0].xyz-forward*dot(axes[0].xyz,forward));
    const float3 up=unit(axes[1].xyz-forward*dot(axes[1].xyz,forward));
    const float3 dir=unit(d.x*right-d.y*up+d.z*forward);
    const float3 start=v.now.eyes.xyz;
    const float span=2.8284271f*invSide;
    float3 incoming=onScreen?frame.sample(screen,forwardUV).rgb:air::environment(dir,v);
    if(!onScreen&&orraRaysEnabled){
        auto h=orraTrace(ORRA_RAY_SCENE,start,dir,2.f,3150.f);
        if(h.valid){
            float3 c=secondary::radiance(h,dir,span,medium,v,maps,moonDepth,nearMoon,
                windowMap,nearWindow,indirect,transfer,heavens,grid,fixtureIDs,fixtures,
                gasMap,stroke,districtCover);
            incoming=air::path(c,start,h.position,v,false);
        }else if(v.bolt.w>0.f){
            incoming+=storm::channel(start,dir,span,v,maps);
        }
    }
    // Compute the radiant aperture at the glass. Projected power
    // from the same district records lights both the street and a
    // meniscus looking back at a lamp. The smooth radial kernel in
    // projected sine squared integrates to pi*area/2 over the disc.
    // A lamp remains visible beyond its local pavement illumination
    // volume. Query along the outgoing ray instead of only at the eye.
    // Each source belongs to just one interval. Angular support fits
    // within the extra space on either side of its midpoint.
    constexpr float finish=3150.f;
    constexpr uint intervals=4u;
    constexpr float spacing=finish/float(intervals);
    float3 source=0.f;
    for (uint i=0u;i<intervals;++i){
      const float lower=float(i)*spacing,upper=lower+spacing;
      const uint2 list=fine::range(grid,start+dir*(lower+.5f*spacing));
      for(uint j=list.x;j<list.y;++j){
        const uint slot=fixtureIDs[j];
        const float4 lamp=fixtures[slot];
        const float3 delta=lamp.xyz-start;
        const float distance2=dot(delta,delta);
        if(lamp.w<=0.f||distance2>=upper*upper||distance2<max(lower*lower,.0001f))continue;
        if(!orraRaysEnabled&&(distance2>=float(LightReachCm*LightReachCm)||
           abs(delta.z)>=bake::GasHeightEndCm))continue;
        const float3 ray=delta*rsqrt(distance2);
        const float alignment=dot(ray,dir);
        if(alignment<=0.f)continue;
        const float4 optic=fixture::read(fixtures,maps.fixtureCount,slot);
        const float area=2.f*(emitter::sineSquared(distance2,optic.w*optic.w)+span*span);
        const float sine2=max(0.f,1.f-alignment*alignment);
        if(sine2>=area)continue;
        const float open=gas::access(gasMap,slot,-delta);
        if(open<=0.f)continue;
        if(orraRaysEnabled){
            // A ray can reach the lit glass in front of this very
            // mantle. A different fixture or its opaque frame still
            // screens the source. Hit addresses are one based.
            const auto hit=orraTrace(ORRA_RAY_SCENE,start,ray,2.f,sqrt(distance2));
            if(hit.valid&&!(hit.material==45u&&hit.emitter==slot+1u&&
                          !hit.casementRecord&&any(hit.emission>0.f)))continue;
        }
        const float4 beam=fixture::direction(fixtures,maps.fixtureCount,slot);
        const float nearField=gasRadiance(distance2,abs(delta.z),lamp.w);
        const float power=orraRaysEnabled?max(nearField,bake::gasPower(distance2,lamp.w)*bake::GasFarGain*
                                  (1.f-smoothstep(2750.f,finish,sqrt(distance2)))):nearField;
        const float gain=fixture::outgoing(beam,-ray)*power;
        const float through=air::segment(start,lamp.xyz,v,false).w;
        source+=optic.xyz*(gain*open*through*smoothstep(0.f,1.f,1.f-sine2/area)*(.63661977237f/area));
      }
    }
    return half4(half3(max(incoming,source)),any(source>incoming)?0.h:1.h);
}

