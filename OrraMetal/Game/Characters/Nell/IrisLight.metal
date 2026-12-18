// Incident light on the recessed iris and on its exterior optical film.
// Only the film sees the convex surface normal. The pigment receives
// light refracted through the curved cap onto a near-planar diaphragm.
struct IrisLight {
    float3 axis;
    float3 cap;
    float mask;
    float stroma;
};

inline float3 ocularAxis(float3 cap, float3 axis, float3 source){
    // Inward ray for a unit vector from the surface to the source.
    // At the cap edge the centre of the refracting bundle moves toward
    // the emitter. The aperture fully closes for a rear light.
    float incident=dot(axis,source);
    float3 entry=normalize(mix(cap,source,.27f));
    float3 inside=-refract(-source,entry,1.f/1.376f);
    return float3(saturate(dot(axis,inside)),smoothstep(-.12f,.34f,incident),
                  saturate(dot(cap,source)));
}
inline float irisCosine(IrisLight eye,float3 source,float outside){
    float3 ray=ocularAxis(eye.cap,eye.axis,source);
    return mix(outside,ray.x*ray.y*mix(.74f,1.f,ray.z),eye.mask);
}
// Refracted diffuse light from the lower hemisphere returns through the
// opening. Use the actual socket and ambient visibility, including hair.
// A dark pupil absorbs this term. The exterior film still reflects over it.
inline float3 irisEnvironment(IrisLight eye,float3 sky,float3 albedo,float access){
    float low=saturate(.46f-eye.axis.z);
    float3 incident=mix(sky,float3(.205f,.186f,.193f),low);
    return albedo*incident*access*(.27f+.61f*low)*eye.stroma;
}
inline float3 skyFilm(float3 ray,float3 moon,float width){
    float edge=width+.5f*fwidth(ray.z);
    float upper=smoothstep(.04f-edge,.19f+edge,ray.z);
    float horizon=1.f-smoothstep(.27f-edge,.53f+edge,ray.z);
    float scatter=saturate(.5f+.5f*dot(ray,moon));
    return float3(.018f,.026f,.042f)*upper*horizon*(.37f+.63f*scatter);
}
// Integrate a small bright light across the local pixel footprint. The
// peak falls with coverage at distance. No fixed screen-space dot.
inline float lampImage(float3 reflection,float3 source,float width){
    float3 d=reflection-source;
    float angular=width*width+.00024f;
    float3 dx=dfdx(reflection),dy=dfdy(reflection);
    float footprint=(dot(dx,dx)+dot(dy,dy))/24.f;
    float variance=angular+footprint;
    return (.0082f/variance)*exp(-.5f*dot(d,d)/variance);
}

