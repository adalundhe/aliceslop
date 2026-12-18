// Angular integration of a spherical source, in the units of the scene.
// See Lighting/Research/AreaAndTraversal.md for the projection and error tests.
float3 unit(float3 v);
// A source projects into one frame for all GGX lobes at a surface.
// Squared lengths must share units. Surface, view and incident directions are unit length.
namespace emitter {
struct Width {
    float w, visibility;
};
inline Width ggx(float rough){
    float alpha=clamp(rough*rough,.022f,1.f);
    return {alpha*alpha,.5f*alpha};
}
inline float3 schlick(float vh,float3 f0){
    float t=1.f-vh,t2=t*t;
    return mix(f0,float3(1),t2*t2*t);
}
// BRDF per solid angle. The caller supplies cosine for a point light only.
inline float3 point(float3 n,float3 L,float3 V,Width lobe,float3 f0){
    float3 H=unit(V+L);
    float nh=saturate(dot(n,H)),vh=saturate(dot(V,H));
    float sine=fma(-nh,nh,1.f);
    float d=fma(1.f-lobe.w,sine,lobe.w);
    float density=lobe.w/(d*d);
    float view=mix(max(.04f,dot(n,V)),1.f,lobe.visibility);
    float light=mix(max(.002f,dot(n,L)),1.f,lobe.visibility);
    return (.07957747f*density/(view*light))*schlick(vh,f0);
}
struct Frame {
    float diffuse,nv,nl,nh,vh;
    float2 tangent;
    float k,radius2,weight,vertical,chord;
};
inline float sineSquared(float d2,float radius2){
    return min(.1936f,radius2/max(1.f,d2));
}
inline bool hidden(float nl,float sine2){
    return nl<=0.f&&nl*nl>=sine2;
}
inline Frame project(float3 n,float3 L,float3 V,float nv,float nl,float sine2){
    float diffuse=max(0.f,nl),coverage=1.f,aspect=1.f,chord=0.f;
    if(nl*nl<sine2){
        // Project the visible circular segment. The first moment and
        // its slope match at the horizon. It vanishes as (1-t)^(5/2).
        float invS=rsqrt(sine2),t=abs(nl)*invS;
        float m=saturate(1.f-t),p=m*sqrt(m);
        float a=.21220659f+sine2*(.06366198f+sine2*(.03410463f+.02595f*sine2));
        float b=-.002795f+sine2*(.121324f+.25057f*sine2);
        diffuse+=sine2*invS*p*m*(a+t*(2.5f*a-.5f+t*b));
        float segment=p*(.5f+t*(.11338f-.01317f*t));
        coverage=nl<0.f?segment:1.f-segment;
        float height=.5f+.5f*nl*invS;
        float invArea=1.f/max(1.e-8f,coverage);
        aspect=clamp(height*height*invArea,.03f,1.f);
        float shifted=diffuse*invArea;
        // Fade the chord by its support at the reflected azimuth.
        float horizontal=dot(cross(n,V),L);
        float extent=max(0.f,sine2-horizontal*horizontal/max(1.e-8f,1.f-nv*nv));
        float midpoint=max(max(0.f,nl),.5f*(nl+sqrt(extent)));
        chord=(midpoint-shifted)*extent*(invS*invS);
        float rot=sqrt((1.f-shifted*shifted)/(1.f-nl*nl));
        L=L*rot+n*(shifted-nl*rot);
        nl=shifted;
        sine2*=coverage;
    }
    float3 sum=V+L;
    float k=max(1.e-8f,.25f*dot(sum,sum));
    float inv=rsqrt(k),vh=k*inv,nh=saturate((nv+nl)*.5f*inv);
    float sine=fma(-nh,nh,1.f),d=nv-nl;
    float x2=min(sine,.25f*d*d/max(1.e-8f,1.f-k));
    // Interpolate the transverse variance toward a circular footprint
    // as the horizon and the incidence plane rotate out of alignment.
    aspect/=1.f-(1.f-aspect)*(sine-x2);
    float norm=1.f+sine2*(.25f+.15f*sine2);
    float radius2=.25f*sine2*norm*aspect;
    float weight=coverage*norm*aspect;
    return {diffuse,nv,nl,nh,vh,float2(x2,sine-x2),k*aspect*aspect,
            radius2,weight,aspect*aspect,chord};
}
// This is the direct reflected response with the cosine already integrated.
// Reject hidden() caps before shadow lookups and BRDF evaluation.
inline float3 direct(Frame f,Width lobe,float3 f0){
    float w=lobe.w,p=(1.f-w)*f.radius2;
    float2 off=(1.f-w)*f.tangent;
    float m=off.x+off.y,peak=w+m;
    // Match the two-axis kernel at one bounded estimate of its root.
    // Weight the major-axis offset by the minor-axis solution w+X.
    // Keep numerator and denominator separate to avoid a second divide.
    float anchor=w+off.x;
    float num=anchor*(f.k*peak+p),ratioDen=f.k*anchor+p;
    float span=max(1.e-30f,p*(off.x+f.k*off.y)*ratioDen+f.k*num*m);
    float r=p+p*(1.f-f.k)*off.y*(num+p*ratioDen)/span;
    float b=peak-r;
    // Positive quadratic root in a form stable for both signs of b.
    float u=max(w,max(0.f,b)+(2.f*w*r)/(sqrt(b*b+4.f*w*r)+abs(b)));
    float2 den=u*float2(1.f,f.k)+p;
    float falloff=rsqrt(den.x*den.y);
    float2 h=p*(falloff*falloff)*den.yx,t=1.f-h;
    float moment=w+dot(off,t*t);
    float along=sqrt(saturate(1.f-dot(f.tangent,h*h)));
    float vh=saturate(f.vh*along+.5f*(f.nv-f.nl)*h.x);
    float nh=saturate(f.nh*along+dot(f.tangent,h));
    float sine=fma(-nh,nh,1.f),d=fma(1.f-w,sine,w);
    float density=w*moment*falloff/(d*d);
    // An elongated kernel can see the middle of a vertical chord.
    // Fade this approximation with the anisotropy of the centroid.
    float pull=t.x*t.x*h.y;
    float shift=f.chord*t.x*pull*pull;
    vh=saturate(vh+.5f*nh*shift);
    float z=mix(f.nl,f.nv,h.x)+shift;
    float nl=saturate(mix(z,2.f*nh*vh-max(f.nv,-f.nl),f.vertical));
    float view=mix(max(.04f,f.nv),1.f,lobe.visibility);
    float light=mix(max(.002f,nl),1.f,lobe.visibility);
    float scale=.07957747f*f.weight*density*vh*nl/(view*light);
    return scale*schlick(vh,f0);
}
}
