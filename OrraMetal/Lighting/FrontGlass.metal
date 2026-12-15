// A wet filter redirects a fraction of the entrance pupil. Store
// premultiplied incident light and the displaced fraction on a smooth
// angular grid. Dry rays retain the exact current reconstructed picture.
namespace wet_lens {
constexpr sampler cone(filter::linear,mip_filter::linear,address::clamp_to_edge);

inline float3 transfer(Pencil pencil,float2 axis,float2 projection,texture2d<float> field,
                       float covered){
    const float2 size=float2(field.get_width(),field.get_height());
    const float2 scale=projection*size;
    const float2 ortho=float2(-axis.y,axis.x);
    const float area=scale.x*scale.y;
    float weight=0.f;
    float3 image=0.f;
    for(uint i=0u;i<8u;++i){
        const Stripe span=stripe(pencil,i);
        if(span.area<=0.f)continue;
        for(uint j=0u;j<6u;++j){
            const Exit q=refractAt(pencil,span,j);
            if(q.fraction<=0.f || q.ray.z<=0.f)continue;
            const float iz=1.f/max(1.e-4f,q.ray.z);
            const float2 uv=.5f+(axis*q.ray.x+ortho*q.ray.y)*projection*iz;
            const float2 outside=size*(uv-saturate(uv));
            // A finite angular cone spreads over more image area near a
            // critical ray. Outside the captured cone, extend the measured
            // edge with a growing footprint, approaching the scene mean.
            const float coneArea=q.solidAngle*area*iz*iz*iz;
            const float lod=.5f*log2(max(1.f,coneArea+4.f*dot(outside,outside)));
            image+=q.fraction*field.sample(cone,saturate(uv),level(lod)).rgb;
            weight+=q.fraction;
        }
    }
    // A fully internally reflected ray cannot escape by successive hits
    // on the same sphere. Energy returning to the barrel leaves this path.
    return image*min(1.f,covered/max(1.e-9f,weight));
}
inline float4 gatherPupil(float2 uv,const device Index& index,const device float4* caps,
                           float4 scale,float2 projection,texture2d<float> field){
    uint cell=min(uint(uv.x*float(columns)),columns-1u)+min(uint(uv.y*float(rows)),rows-1u)*columns;
    uint present=index.present[cell];
    if(!present || scale.w==1.f)return 0.f;
    const float2 point=(uv-.5f)*scale.xy;
    const float3 eye=normalize(float3((uv-.5f)/projection,1.f));
    float4 flux=0.f;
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
            const float support=scale.z+bead.z;
            if(d2>=support*support)continue;
            const float d=sqrt(d2);
            const float fraction=overlap(scale.z,bead.z,d).fraction;
            if(fraction<=0.f)continue;
            const float2 axis=d>1.e-7f?delta/d:float2(1.f,0.f);
            const float2 tangent=float2(dot(eye.xy,axis),dot(eye.xy,float2(-axis.y,axis.x)));
            const Pencil cap=pencil(scale.z,bead.z,d,bead.w,scale.w,tangent);
            flux.w+=fraction*fractionOfShutter;
            if(cap.halfWidth>0.f)flux.rgb+=fractionOfShutter*transfer(cap,axis,projection,field,fraction);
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
        texture2d<float> field[[texture(1)]]){
    const float2 uv=pixel.xy*inverseSize;
    return half4(wet_lens::gatherPupil(uv,index,caps,scale,v.now.eyes.w/v.viewport.xy,field));
}
fragment half4 rainLens(float4 pixel[[position]],constant View& v[[buffer(1)]],
        texture2d<float> frame[[texture(0)]],texture2d<float> flux[[texture(1)]]){
    const float2 uv=pixel.xy/v.viewport.xy;
    const float4 response=flux.sample(screen,uv);
    const float3 rgb=frame.sample(screen,uv).rgb*(1.f-response.w)+response.rgb;
    return displayImage(uv,rgb,v);
}

