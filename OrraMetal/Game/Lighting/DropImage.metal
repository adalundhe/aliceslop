// Shared by the physical population and the more numerous optical samples.
// Only the direct, small-source term is carried by incident. The resolved
// scene already includes its surface lighting and the intervening air.
namespace drop_image {
struct Camera {
    float3 ray, right, down;
    float distanceCm, axial, back;
    float3 here;
};
inline float3 image(thread const Camera& camera,float3 start,float3 ray,
        constant View& v,depth2d<float> sceneDepth,texture2d<float> sceneColor){
    // Reproject onto the local back plane. A foreground texel in any
    // of the colour footprint, or a ray leaving the view, invalidates
    // this sample. Failed samples transmit the unbent pixel.
    float4 a=v.now.clip*float4(start,0.f);
    float4 d=v.now.clip*float4(ray,0.f);
    if(d.w<=.001f||a.w>=camera.back)return camera.here;
    float2 uv=.5f+float2(.5f,-.5f)*(a.xy+d.xy*((camera.back-a.w)/d.w))/camera.back;
    float2 edge=min(uv,1.f-uv)*v.viewport.xy;
    float margin=min(edge.x,edge.y);
    if(margin<=.5f)return camera.here;
    float4 z=sceneDepth.gather(screen,uv);
    float near=depthCm(max(max(z.x,z.y),max(z.z,z.w)),v);
    float visible=smoothstep(0.f,max(.01f,.001f*camera.axial),near-max(camera.axial,a.w));
    float weight=visible*smoothstep(.5f,2.f,margin)*smoothstep(.001f,.05f,d.w);
    return mix(camera.here,sceneColor.sample(screen,uv,level(0.f)).rgb,weight);
}
inline float3 through(thread const Camera& camera,float2 offset,float radiusCm,float eta,
        constant View& v,depth2d<float> sceneDepth,texture2d<float> sceneColor){
    offset*=rsqrt(max(1.f,dot(offset,offset)));
    auto s=transport::waterSphere(dot(offset,offset),eta);
    float3 side=offset.x*camera.right+offset.y*camera.down;
    float3 first=camera.ray*(camera.distanceCm-radiusCm*s.cosI);
    float3 inside=camera.ray*s.insideAxis+side*s.insideSide;
    float pathCm=2.f*radiusCm*s.cosT;
    float3 outgoing=camera.ray*s.exitAxis+side*s.exitSide;
    float3 reflected=camera.ray*s.reflectedAxis+side*s.reflectedSide;
    float3 behind=image(camera,first+inside*pathCm,outgoing,v,sceneDepth,sceneColor);
    float3 outside=image(camera,first,reflected,v,sceneDepth,sceneColor);
    // All paths with the same parity share an exit sample. The directions
    // of the higher orders are unresolved, but their energy is retained.
    float3 tau=exp(-transport::pureWaterAbsorption()*pathCm);
    float f=s.fresnel;
    float3 q=tau*f;
    float3 trans=tau*(1.f-f)*(1.f-f)/max(float3(1.e-6f),1.f-q*q);
    return trans*behind+(f+q*trans)*outside;
}
inline float2 coordinates(float3 offset,float3 right,float3 down){
    return float2(dot(offset,right),dot(offset,down));
}
inline float3 horizontal(float3 ray,constant View& v){
    float3 right=float3(v.now.clip[0].x,v.now.clip[1].x,v.now.clip[2].x);
    return unit(right-ray*dot(ray,right));
}
}
inline float3 dropImage(float3 incident,float3 eyeRay,float2 uv,float axial,float radiusCm,
        float projectedRadiusPx,float2 screenOffset,float2 visibleSweep,constant View& v,
        depth2d<float> sceneDepth,texture2d<float> sceneColor,float ior){
    uint2 pixel=min(uint2(v.viewport.xy)-1u,uint2(max(float2(0),uv*v.viewport.xy)));
    float3 here=sceneColor.read(pixel).rgb;
    float back=depthCm(sceneDepth.read(pixel),v);
    if(axial>=back||radiusCm<=0.f)return here;
    float3 right=drop_image::horizontal(eyeRay,v);
    float cosZ=dot(eyeRay,float3(v.now.clip[0].w,v.now.clip[1].w,v.now.clip[2].w));
    if(cosZ<=0.f)return here;
    drop_image::Camera camera={eyeRay,right,cross(right,eyeRay),axial/cosZ,axial,back,here};
    // Two equal-weight Gauss points on the surviving shutter interval.
    // Contract subpixel offsets by the fraction of the disc resolved by
    // the sensor. A stationary or very short interval has one centre ray.
    float resolution=projectedRadiusPx*rsqrt(projectedRadiusPx*projectedRadiusPx+1.f/3.f);
    float2 centre=screenOffset*resolution;
    float2 delta=visibleSweep*(resolution*.57735026919f);
    float3 image;
    if(dot(delta,delta)>.0001f){
        image=.5f*(drop_image::through(camera,centre-delta,radiusCm,1.f/ior,v,sceneDepth,sceneColor)
                  +drop_image::through(camera,centre+delta,radiusCm,1.f/ior,v,sceneDepth,sceneColor));
    }else image=drop_image::through(camera,centre,radiusCm,1.f/ior,v,sceneDepth,sceneColor);
    return max(float3(0),image+incident);
}
