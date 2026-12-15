// Read-only fixed-tick water state. The grid carries long gravity waves.
// Short packets contain a centre, group radius, amplitude, wave number
// and accumulated phase, all at the same tick as the simulated contacts.
inline float4 fluidField(const device float4* water,uint first,float4 cells,float2 uv) {
    float2 st=clamp(uv-.5f,float2(0),cells.zw-1.f);
    uint2 a=uint2(st),b=min(a+1u,uint2(cells.zw)-1u);
    float2 w=fract(st);
    uint y0=first+uint(cells.z)*a.y;
    uint y1=first+uint(cells.z)*b.y;
    return mix(mix(water[y0+a.x],water[y0+b.x],w.x),
               mix(water[y1+a.x],water[y1+b.x],w.x),w.y);
}

// The two adjoining half cells may have different pitches. Continue
// the same interpolant as the simulation, including the tangent slope.
inline float4 fluidBoundary(const device float4* water,float4 value,float2 p,float2 pitch,
                            uint own,uint count,uint links,uint side,float overshoot) {
    uint peer=(links>>(6u*side))&63u;
    if(peer==own || peer>=count) return value;
    float4 box=water[1u+3u*peer];
    if(box.w<=0.f) return value;
    float4 cells=water[2u+3u*peer];
    float2 uv=(p-box.xy)*cells.xy;
    float4 adjacent=fluidField(water,uint(box.w),cells,uv);
    float2 weight=2.f*cells.xy/(pitch+cells.xy);
    return mix(value,adjacent,saturate(overshoot*(side<2u?weight.x:weight.y)));
}


// Compact water pages have a positive rain clock or zero.
inline float4 fluidExtension(const device float4* water) {
    float word=water[0].w;
    if(word<0.f)return water[uint(-word)];
    return float4(word,0.f,0.f,0.f);
}

// These are the same finite, surveyed segments used by the pressure
// solver. An infinite plane here would stop the wave wrapping a post.
inline float fluidSide(float2 a,float2 b,float2 p){
    float2 r=b-a,q=p-a;
    return r.x*q.y-r.y*q.x;
}
inline bool fluidCrossing(const device float4* water,uint base,float4 mark,float2 p,float2 q){
    float2 lo=min(p,q),hi=max(p,q);
    uint first=uint(abs(mark.z)),past=uint(mark.w);
    for(uint j=first;j<past;++j){
        float4 edge=water[base+j];
        float2 a=edge.xy,b=edge.zw;
        if(any(hi<min(a,b))||any(lo>max(a,b)))continue;
        if(fluidSide(a,b,p)*fluidSide(a,b,q)<=0.f &&
           fluidSide(p,q,a)*fluidSide(p,q,b)<=0.f)return true;
    }
    return false;
}
inline bool fluidEdge(const device float4* water,uint mask,float4 cells,float2 uv){
    uint2 a=uint2(clamp(uv-.5f,float2(0.f),cells.zw-1.f)),b=min(a+1u,uint2(cells.zw)-1u);
    uint i=mask+uint(cells.z)*a.y,j=mask+uint(cells.z)*b.y;
    return any(float4(water[i+a.x].z,water[i+b.x].z,water[j+a.x].z,water[j+b.x].z)>=0.f);
}
struct FluidSupport {
    float4 weighted;
    float weight;
};
inline void fluidWeight(const device float4* water,uint local,uint remote,float4 here,
                        uint first,float2 donorPitch,float2 x,float2 home,float2 delta,
                        uint j,uint2 address,float w,thread FluidSupport& sum){
    if(w<=0.f)return;
    float2 a;
    if(remote){
        float4 record=water[remote+j];
        if(record.z==0.f || fluidCrossing(water,remote,record,x,record.xy))return;
        a=record.xy;
    }else{
        a=(float2(address)+.5f)*donorPitch;
    }
    if(local && local!=remote && fluidCrossing(water,local,here,home,a+delta))return;
    sum.weighted+=w*water[first+j];
    sum.weight+=w;
}
inline float4 fluidAdmitted(const device float4* water,uint cuts,uint i,uint count,uint links,float2 p,
                            float4 box,float4 cells,float2 uv,float2 beyond){
    float2 st=clamp(uv-.5f,float2(0),cells.zw-1.f);
    uint2 a=uint2(st),b=min(a+1u,uint2(cells.zw)-1u);
    float2 f=st-float2(a);
    float2 w=0.f;
    uint2 peer=uint2(i);
    for(uint axis=0u;axis<2u;++axis){
        if(beyond[axis]==0.f)continue;
        uint side=axis*2u+(beyond[axis]>0.f?1u:0u);
        uint other=(links>>(6u*side))&63u;
        if(other>=count||other==i||water[1u+3u*other].w<=0.f)continue;
        float pitch=water[2u+3u*other][axis];
        w[axis]=saturate(2.f*abs(beyond[axis])*pitch/(cells[axis]+pitch));
        peer[axis]=other;
    }
    uint local=uint(water[cuts+i].x);
    uint2 site=uint2(clamp(uv,float2(0.f),cells.zw-1.f));
    float4 here=local?water[local+site.y*uint(cells.z)+site.x]:float4(0.f);
    FluidSupport sum={float4(0.f),0.f};
    float residual=(1.f-w.x)*(1.f-w.y);
    for(uint corner=0;corner<4u;++corner){
        uint2 j=uint2(corner&1u?b.x:a.x,corner&2u?b.y:a.y);
        float k=residual*(corner&1u?f.x:1.f-f.x)*(corner&2u?f.y:1.f-f.y);
        fluidWeight(water,local,local,here,uint(box.w),1.f/cells.xy,p-box.xy,p-box.xy,float2(0.f),
                    uint(cells.z)*j.y+j.x,j,k,sum);
    }
    for(uint axis=0u;axis<2u;++axis){
        if(!w[axis])continue;
        uint r=peer[axis],mask=uint(water[cuts+r].x);
        float4 adj=water[1u+3u*r],dim=water[2u+3u*r];
        float share=axis?w.y:w.x*(1.f-w.y);
        uint plane=beyond[axis]<0.f?uint(dim[2u+axis])-1u:0u;
        for(uint k=0u;k<2u;++k){
            uint2 j=k?b:a;
            j[axis]=plane;
            float y=f[1u-axis];
            fluidWeight(water,local,mask,here,uint(adj.w),1.f/dim.xy,p-adj.xy,p-box.xy,adj.xy-box.xy,
                        j.y*uint(dim.z)+j.x,j,share*(k?y:1.f-y),sum);
        }
    }
    return sum.weight>0.f?sum.weighted/sum.weight:float4(0.f);
}


// No screen derivatives here. The same linked cells drive the surface
// vertex, its submitted predecessor and the receiving optical interface.
// XY are dimensionless slopes, Z is the grid elevation in cm, W aeration.
inline float4 fluidGridIn(const device float4* water,float2 p,uint i,uint count,
                          float4 box,float4 cells,float2 uv,uint links) {
    if(box.w<=0.f)return float4(0);
    uint cuts=uint(fluidExtension(water).w);
    if(cuts){
        uint mask=uint(water[cuts+i].x);
        float2 beyond=uv-clamp(uv,float2(.5f),cells.zw-.5f);
        if((mask && fluidEdge(water,mask,cells,uv)) || any(beyond!=0.f))
            return fluidAdmitted(water,cuts,i,count,links,p,box,cells,uv,beyond);
    }
    float4 s=fluidField(water,uint(box.w),cells,uv);
    float2 beyond=uv-clamp(uv,float2(.5f),cells.zw-.5f);
    if(beyond.x!=0.f)
        s=fluidBoundary(water,s,p,cells.xy,i,count,links,beyond.x<0.f?0u:1u,abs(beyond.x));
    if(beyond.y!=0.f)
        s=fluidBoundary(water,s,p,cells.xy,i,count,links,beyond.y<0.f?2u:3u,abs(beyond.y));
    return s;
}

inline float4 fluidGridAt(const device float4* water,float3 restCm) {
    uint count=uint(water[0].x);
    for(uint i=0u;i<count;++i){
        float4 box=water[1u+3u*i];
        float2 delta=restCm.xy-box.xy;
        if(abs(restCm.z-box.z)>.25f || any(delta<0.f))continue;
        float4 cells=water[2u+3u*i];
        float2 uv=delta*cells.xy;
        if(any(uv>cells.zw+.0001f))continue;
        float4 grid=fluidGridIn(water,restCm.xy,i,count,box,cells,uv,uint(water[3u+3u*i].w));
        uint directory=uint(fluidExtension(water).y);
        if(directory) {
            auto wave=fluid_gravity::sample(water,water[directory+i],delta,cells,float2(0),float2(0),true);
            grid.xyz+=float3(wave.slope,wave.heightCm);
        }
        return grid;
    }
    return float4(0);
}

// Four directional fetch powers share one exactly representable
// 24-bit number per lattice node. The surface responds to accumulated
// directional energy, so a turning gust does not rotate the pattern.
inline float4 fluidWindPower(const device float4* water,uint at,uint node) {
    uint u=uint(water[at+(node>>2u)][node&3u]);
    return float4(uint4(u,u>>6u,u>>12u,u>>18u)&63u);
}

inline float fluidWind(const device float4* water,uint index,float2 delta,float2 uv,float2 size,
                       float2 dx,float2 dy,thread float2& slope) {
    float4 info=water[index];
    uint first=uint(info.x),count=uint(info.y),base=uint(info.z);
    if(!count) return 0.f;
    uv=select(uv,size,uv>=size-.0001f);
    uint2 cell=min(uint2(uv),uint2(size)-1u);
    float2 f=saturate(uv-float2(cell));
    uint width=uint(size.x)+1u;
    uint a=cell.y*width+cell.x,b=a+width;
    float4 weights=water[first-1u];
    float4 channels=mix(mix(fluidWindPower(water,base,a),fluidWindPower(water,base,a+1u),f.x),
                        mix(fluidWindPower(water,base,b),fluidWindPower(water,base,b+1u),f.x),f.y);
    float power=dot(channels,weights);
    if(power<=0.f) return 0.f;
    float2 resolved=0;
    float trace=dot(dx,dx)+dot(dy,dy);
    float variance=0;
    for(uint j=0;j<count;++j) {
        float4 wave=water[first+j];
        if(wave.w==0.f) continue;
        float2 spread=fluid_filter::packetSpread(wave.xy,dx,dy,trace);
        // Box integral through O(dq^2), tapering to zero at Nyquist.
        // Variance excluded here or by the submission interval remains
        // in the specular footprint. No phase is evaluated out of band.
        float gain=fluid_filter::packetGain(spread);
        if(gain<=0.f) continue;
        float admitted=fluid_filter::exposure(channels,wave.xy);
        if(admitted<=0.f) continue;
        float fullyResolved=wave.w*gain*sqrt(admitted);
        float2 amplitude=wave.xy*fullyResolved;
        variance+=.5f*dot(amplitude,amplitude);
        float4 anchors=water[first-2u-(j>>1u)];
        float2 anchor=(j&1u)?anchors.zw:anchors.xy;
        resolved+=fullyResolved*fluid_filter::packet(wave.xy,wave.z,anchor,delta).slope;
    }
    slope+=resolved;
    return max(0.f,power*info.w-variance);
}

// World-anchored stratified arrivals. One candidate per cell and
// second, a randomized onset within the second, and new placement at
// the next event. The cell is twice the maximum annulus support.
// PCG3D permutation, Jarzynski and Olano, JCGT 2020, section 6.1.
inline uint3 fluidArrivalHash(uint2 cell,uint epoch) {
    uint3 v=uint3(cell,epoch)*1664525u+1013904223u;
    v.x+=v.y*v.z; v.y+=v.z*v.x; v.z+=v.x*v.y;
    v^=v>>16u;
    v.x+=v.y*v.z; v.y+=v.z*v.x; v.z+=v.x*v.y;
    return v;
}

// Each non-uniform reach stores the actual 4 by 4 open samples per
// hydraulic cell. The same bits control physical intake and new rings.
inline bool fluidSky(const device float4* water,uint code,float2 uv,float2 size,float ageTicks) {
    uint at=code>>7u;
    if(!at) return true;
    uint2 sub=uint2(clamp(uv*4.f,float2(0),size*4.f-1.f));
    uint j=(sub.y>>2u)*uint(size.x)+(sub.x>>2u);
    uint bits=uint(water[at+(j>>2u)][j&3u]);
    if((bits>>16u) && ageTicks>=float((bits>>16u)-1u)) return false;
    return (bits&(1u<<((sub.x&3u)+4u*(sub.y&3u))))!=0u;
}

inline bool fluidSourceSky(const device float4* water,uint directory,uint owner,uint count,
                           uint links,uint code,float2 p,float2 uv,float4 cells,float ageTicks) {
    if(all(uv>=0.f) && all(uv<=cells.zw))
        return fluidSky(water,code,uv,cells.zw,ageTicks);
    uint side=uv.x<0.f?0u:uv.x>cells.z?1u:uv.y<0.f?2u:3u;
    uint peer=(links>>(6u*side))&63u;
    if(peer==owner || peer>=count) return false;
    uint other=uint(water[directory+4u*peer+3u].x);
    if(ageTicks>=float(other&127u)) return false;
    float4 adjacent=water[2u+3u*peer];
    float2 at=(p-water[1u+3u*peer].xy)*adjacent.xy;
    return all(at>=0.f) && all(at<=adjacent.zw) && fluidSky(water,other,at,adjacent.zw,ageTicks);
}

inline float fluidRain(const device float4* water,uint directory,uint owner,uint count,
                       uint links,float2 p,float2 delta,float2 uv,float4 cells,fluid_filter::Pixel pixel,
                       thread float2& gradient) {
    uint index=directory+4u*owner;
    float4 info=water[index+3u];
    uint code=uint(info.x);
    if(info.y<=0.f || !fluidSky(water,code,uv,cells.zw,-1.f)) return 0.f;
    float4 band=water[index+1u]; // pitch, wave number, omega, group speed
    float k2=band.y*band.y;
    if(info.z<=0.f || fluid_filter::unresolved(pixel,k2,.5f*band.x)) return info.y;
    float4 shape=water[index+2u];
    float4 origin=water[index];
    uint history=uint(fluidExtension(water).x);
    float4 timing=water[history]; // tick in epoch, epoch, ticks and seconds per epoch
    float2 xy=origin.zw+delta/band.x;
    int2 base=int2(floor(xy-.5f));
    for(uint i=0u;i<4u;++i) {
        int2 cell=base+int2(i&1u,i>>1u);
        uint2 key=as_type<uint2>(int2(origin.xy)+cell);
        float jitter=float(fluidArrivalHash(key,0x9d366179u).z>>8u)*(1.f/16777216.f);
        float elapsed=timing.x-timing.z*jitter;
        bool prior=elapsed<0.f;
        float ageTicks=elapsed+(prior?timing.z:0.f);
        if(ageTicks>=float(code&127u)) continue;
        uint epoch=(uint(timing.y)-(prior?1u:0u))&0xffffffu;
        float3 eventPoint=float3(fluidArrivalHash(key,epoch)>>8u)*(1.f/16777216.f);
        uint t=uint(timing.x+timing.z)-1u-uint(ageTicks);
        if(t>=uint(timing.z)) t-=uint(timing.z);
        float flux=water[history+1u+(t>>2u)][t&3u];
        if(eventPoint.z>=flux*info.w) continue;
        float age=ageTicks*(timing.w/timing.z);
        float2 offset=(xy-float2(cell)-eventPoint.xy)*band.x;
        float r=length(offset), radius=band.w*age;
        float u=(r-radius)/shape.w;
        if(abs(u)>=1.f) continue;
        if(!fluidSourceSky(water,directory,owner,count,links,code,p-offset,
                           uv-offset*cells.xy,cells,ageTicks)) continue;
        float2 direction=offset/max(.2f,r);
        float gain=fluid_filter::radial(pixel,direction,r,k2);
        if(gain<=0.f) continue;
        float fade=smoothstep(0.f,.04f,age)*(1.f-smoothstep(.85f,1.f,age/timing.w));
        float amp=min(shape.y,shape.x*rsqrt(max(.5f*shape.w,radius)))*exp(-shape.z*age);
        float envelope=1.f-u*u;
        float phase=band.y*r-band.z*age+1.57079633f;
        float slope=-amp*gain*fade*envelope*(band.y*envelope*sin(phase)+4.f*u*cos(phase)/shape.w);
        gradient+=slope*direction;
    }
    // Unresolved physical variance survives the pixel and time filters.
    return max(0.f,info.y-info.z*fluid_filter::meanPower(pixel,k2));
}

inline float fluidFinish(const device float4* water,float3 p,thread float3& n,
                        thread float3& albedo,thread float& rough,float elevationCm) {
    rough=.24f;
    float2 dx=dfdx(p.xy),dy=dfdy(p.xy);
    fluid_filter::Pixel pixel=fluid_filter::footprint(dx,dy);
    if(n.z<.5f) return 0.f;
    uint count=uint(water[0].x);
    for(uint i=0;i<count;++i) {
        float4 box=water[1+3*i];
        float2 delta=p.xy-box.xy;
        if(abs(p.z-box.z)>.25f || any(delta<0.f)) continue;
        float4 cells=water[2+3*i];
        float2 uv=delta*cells.xy;
        if(any(uv>cells.zw+.0001f)) continue;
        float4 detail=water[3+3*i];
        float4 surface=fluidGridIn(water,p.xy,i,count,box,cells,uv,uint(detail.w));
        float2 gradient=surface.xy;
        for(uint j=0;j<uint(detail.x);++j) {
            uint base=uint(detail.y)+2*j;
            float4 wave=water[base];
            float2 d=delta-wave.xy;
            float r=length(d);
            float2 carrier=water[base+1].xy;
            float k=carrier.x;
            float u=(r-wave.z)*k*.09f;
            if(abs(u)>=1.f) continue;
            float2 direction=d/max(.35f,r);
            float gain=fluid_filter::radial(pixel,direction,r,k*k);
            if(gain<=0.f) continue;
            float attenuation=(1.f-u*u)*gain;
            // Derivative of a compact travelling wave envelope.
            float phase=k*r-carrier.y;
            float slope=-wave.w*k*attenuation*((1.f-u*u)*sin(phase)+.36f*u*cos(phase));
            gradient+=slope*direction;
        }
        uint directory=uint(water[0].y);
        float missing=directory?fluidWind(water,directory+i,delta,uv,cells.zw,dx,dy,gradient):0.f;
        uint rain=uint(water[0].z);
        if(rain) missing+=fluidRain(water,rain,i,count,uint(detail.w),p.xy,delta,uv,cells,pixel,gradient);
        // The rest chart is common to shading and displacement. Replace
        // the mesh aperture by the true fragment footprint only for the
        // derivative. The under-resolved variance remains in the BRDF.
        float4 extension=fluidExtension(water);
        if(extension.y>0.f){
            auto wave=fluid_gravity::sample(water,water[uint(extension.y)+i],delta,cells,dx,dy,false);
            gradient+=wave.slope;
            missing+=wave.missing;

        }
        if(extension.z>0.f){
            float4 shore=water[uint(extension.z)+i];
            auto wall=fluid_margin::nearest(water,shore,delta,uv,uint(cells.z),uint(cells.w),elevationCm);
            if(wall.extinctionCm>0.f) {
                // Impermeable straight wall. A mirror wave cancels the
                // wall-normal derivative. Preserve the tangential train.
                float response=1.f-smoothstep(0.f,wall.extinctionCm,wall.gapCm);
                gradient-=response*dot(gradient,wall.inward)*wall.inward;
                gradient+=fluid_margin::contact(wall,dx,dy,shore.w);
            }
        }
        float foam=saturate(surface.w)*smoothstep(0.f,1.f,max(0.f,detail.z+elevationCm));
        n=normalize(n-float3(gradient,0));
        rough+=.18f*foam+.06f*saturate(length(gradient));
        if(missing>0.f) {
            float alpha=rough*rough;
            rough=sqrt(sqrt(alpha*alpha+.5f*missing));
        }
        const float coverage=.55f*foam;
        albedo=mix(albedo,float3(.71f,.77f,.80f),coverage);
        return coverage;
    }
    return 0.f;
}
