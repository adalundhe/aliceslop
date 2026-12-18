// Shared Blender surface functions are prepended from the generated
// NellEyeOptics and NellSkinOptics sources by the host.
struct Vertex {float4 p,n,c,uv;};
// Partial MSAA coverage can leave the pixel centre outside the triangle.
// Interpolate surface attributes inside coverage before nonlinear shading.
struct Varying {
    float4 clip [[position]];
    float4 prev; // Match the pixel centre used by velocity().
    // The chart footprint uses the spacing of pixel centres. Material
    // coordinates still lie inside the covered portion of the triangle.
    float2 planeCm;
    float3 world [[centroid_perspective]];
    float3 bindCm [[centroid_perspective]];
    float4 n [[centroid_perspective]];
    float4 c [[centroid_perspective]];
    float2 uv [[centroid_perspective]];
    float mat [[flat]];
    float actor [[flat]];
    float reply [[flat]];
    float2 piece [[flat]];
    half3 restNormal [[centroid_perspective]];
    half2 filmSite [[centroid_perspective]];
    half tissue [[flat]];
    uint recipients [[flat]];
    half3 section [[centroid_perspective]];
    half4 exposure [[centroid_perspective]];
    half2 stress [[centroid_perspective]];
    half4 creases [[centroid_perspective]];
    half oil [[centroid_perspective]];
    float ashCm [[centroid_perspective]];
};
struct Out {
    float4 clip [[position]],prev;
    float2 planeCm;
    float3 world,bindCm;
    float4 n,c;
    float2 uv;
    float mat [[flat]],actor [[flat]],reply [[flat]];
    float2 piece [[flat]];
    half3 restNormal;
    half2 filmSite;
    half tissue [[flat]];
    uint recipients [[flat]];
    half3 section;
    half4 exposure;
    half2 stress;
    half4 creases;
    half oil;
    float ashCm;
    float retained [[clip_distance]] [1];
};
struct Surface {
    half4 color [[color(0)]];
    half2 motion [[color(1)]];
    half4 skinLight [[color(2)]];
};
constexpr sampler chart(filter::linear,mip_filter::linear,address::clamp_to_edge,max_anisotropy(16));
constexpr sampler tile(filter::linear,mip_filter::linear,address::repeat,max_anisotropy(16));
constexpr sampler screen(filter::linear,address::clamp_to_edge);
constexpr sampler pointDepth(filter::nearest,address::clamp_to_edge);
constexpr sampler compare(filter::linear,address::clamp_to_edge,compare_func::greater_equal);
float3 unit(float3 v){return v*rsqrt(max(dot(v,v),1.e-12f));}
inline float cameraNearCm(float4x4 clip){
    return engine::render::post::depthCentimetres(engine::render::post::finitePerspectiveRange(clip),1.f);
}
float2 toUV(float4 p){return .5f+p.xy*float2(.5,-.5)/max(.01f,p.w);}
float2 velocity(float4 prev,float4 frag,constant View& v){
    // Correct before storing in half precision. Dense locks accumulate
    // thousands of weighted velocities into a common coverage buffer.
    return clamp(toUV(prev)-frag.xy/v.viewport.xy+v.strandLod.zw,-1.f,1.f);
}
float3 offset(const device packed_short3 *take, float row,constant Pose& pose){
    if(row<0.f)return 0.f;
    int key=int(pose.frame.x), stride=int(pose.frame.y),idx=int(row);
    // Monotone cubic for each NP01 point. Time is the authored 24 Hz clock.
    float3 a=float3(take[((key+191)%192)*stride+idx]);
    float3 b=float3(take[key*stride+idx]);
    float3 c=float3(take[((key+1)%192)*stride+idx]);
    float3 d=float3(take[((key+2)%192)*stride+idx]);
    float3 l=select(float3(0),sign(c-b)*min(.5f*abs(c-a),2.f*min(abs(b-a),abs(c-b))),(b-a)*(c-b)>0.f);
    float3 r=select(float3(0),sign(c-b)*min(.5f*abs(d-b),2.f*min(abs(c-b),abs(d-c))),(c-b)*(d-c)>0.f);
    float t=fract(pose.frame.x);
    return .0005f*(mix(b,c,t*t*(3.f-2.f*t))+t*(1.f-t)*((1.f-t)*l-t*r));
}
M4 interpolate(M4 a,M4 b,float t){return a*(1.f-t)+b*t;}
// Carry the sleeve cap with the collarbone, preserving the same
// shoulder socket as the rotating upper arm (all distances in cm).
M4 shoulder(constant Pose& s,float side){
    float4 socket=float4(AxialSurface::armRoot(side),1.f);
    M4 link=s.bones[1];
    link[3]+=s.bones[side<0.f?3:6]*socket-link*socket;
    return link;
}
// Match DressMotion::elbowArc. Transport the cross-section along
// the shortest rotation shared by the two carriers. The 3.75 cm end
// ramps keep the attachment tangent to both straight portions.
M4 elbowArc(M4 fore,M4 upper,float3 elbow,float3 p,float side){
    float h=dot(p-elbow,normalize(float3(-.22f,-.21f*side,.955f)));
    if(h<=-12.f)return fore;
    if(h>=13.f)return upper;
    float u=(h+12.f)*.04f;
    constexpr float f=.15f;
    float t=(u<f ? u*u/(2.f*f) : u>1.f-f ? 1.f-f-(1.f-u)*(1.f-u)/(2.f*f):u-.5f*f)/(1.f-f);
    float3 spin=0.f;
    float c=-1.f;
    for(int k=0;k<3;k++){
        spin+=cross(fore[k].xyz,upper[k].xyz);
        c+=dot(fore[k].xyz,upper[k].xyz);
    }
    float twice=length(spin);
    if(twice<.000001f)return fore;
    float3 axis=spin/twice;
    float a=t*atan2(twice,c);
    float ca=cos(a),sa=sin(a);
    M4 turn=fore;
    for(int k=0;k<3;k++){
        float3 x=fore[k].xyz;
        turn[k].xyz=ca*x+sa*cross(axis,x)+(1.f-ca)*dot(axis,x)*axis;
    }
    turn[3].xyz+=(fore*float4(elbow,1.f)-turn*float4(elbow,1.f)).xyz;
    return turn;
}
M4 bone(constant Pose &s, int part, float3 p){
    float z=p.z;
    if(part==4){
        M4 neck=interpolate(s.bones[1],s.bones[15],smoothstep(141.f,146.5f,z));
        return interpolate(neck,s.bones[2],smoothstep(146.5f,149.f,z));
    }
    if(part==3)return AxialSurface::frame(s.bones,p);
    if(part==7)return s.bones[0];
    if(part==5||part==6){
        int i=part==5?9:12;
        // The top of the thigh shares the pelvic attachment. Letting it
        // rotate rigidly around the hip pushes it through the waist in flexion.
        M4 lower=interpolate(s.bones[i+2],s.bones[i+1],smoothstep(8.f,17.f,z));
        M4 upper=interpolate(s.bones[i],s.bones[0],smoothstep(69.f,86.f,z));
        return interpolate(lower,upper,smoothstep(40.f,51.f,z));
    }
    int i=part==1?3:6;
    float side=part==1?-1.f:1.f;
    float3 wrist=float3(8.015,26.673*side,88.668);
    float3 elbow=AxialSurface::armBend(side);
    float fore=dot(p-wrist,normalize(elbow-wrist));
    M4 arm=interpolate(s.bones[i+2],elbowArc(s.bones[i+1],s.bones[i],elbow,p,side),smoothstep(-2.f,3.f,fore));
    if(z<=127.f)return arm;
    float cap=smoothstep(127.f,139.f,z)*(1.f-.6f*smoothstep(14.f,22.f,abs(p.y)));
    float seam=.36f*(1.f-smoothstep(8.f,14.f,abs(p.y)));
    M4 fitted=interpolate(arm,interpolate(shoulder(s,side),s.bones[1],seam),cap);
    return SleeveArc::carry(fitted,arm,s.bones[1],s.bones[i],s.bones[1],side,z);
}
float3 tissue(constant Pose& pose,int part,float3 p,float3 n) {
    int k=p.y>0.f?1:0;
    // The motor owns the time response. Excursions in cm are art controls.
    if(part==3)return AxialSurface::local(p,pose.muscle,pose.frame.z);
    if(part==5||part==6){
        float thigh=smoothstep(49.f,62.f,p.z)*(1.f-smoothstep(71.f,86.f,p.z));
        p.xy+=n.xy*.33f*pose.muscle[2][k]*thigh;
    }
    return p;
}
float3 drape(float3 p,constant NeckPose& controls,thread float3 &normal){
    ClothSurface patch=clothSurface(controls.skirt,p);
    normal=unit(patch.carry(normal));
    return patch.cm;
}
// Compress the folded upper courses below a moving oval stone. Carry
// the sewn normal by the cofactor of that same displacement field.
inline float3 laceUnderStone(float3 p,float3 centre,float3 up,thread float3& n){
    float3 delta=p-centre;
    float h=dot(delta,up);
    float3 radial=delta-up*h;
    float4 dent=trimIndent(h,dot(radial,radial));
    if(dent.x==0.f)return p;
    float3 grad=dent.y*up+dent.z*radial;
    n=unit(n*(1.f-dent.y)+grad*dot(n,up));
    return p-up*dent.x;
}
inline float3 pendantPoint(float3 p,float4 spin,float side,thread float3& n){
    float3 pin=float3(.6f,7.1f*side,149.1f);
    float3 v=p-pin;
    n=unit(n+2.f*cross(spin.xyz,cross(spin.xyz,n)+spin.w*n));
    return p+2.f*cross(spin.xyz,cross(spin.xyz,v)+spin.w*v);
}


float4 deform(constant Pose& pose,Vertex v,const device packed_short3* take,
              constant NeckPose& neck,const device NeckSite* sites,thread float3 &n,
              uint id,const device uint* links,const device FaceDelta* fields,constant LidSupport& lids,bool shading) {
    const bool cervical=v.uv.w<0.f;
    const int part=cervical?4:int(v.uv.w);
    if(mountChart(v.uv)){
        const float4x4 m=pose.model*pose.bones[part==1?4:7];
        n=unit((m*float4(v.n.xyz,0.f)).xyz);
        return m*float4(v.p.xyz,1.f);
    }
    float3 delta=offset(take,v.uv.z,pose);
    float3 p=v.p.xyz;
    if(part==3||((part==1||part==2)&&v.uv.z>=0.f)){
        // OF01 and NY01 are in recorded actor space, both in 10 micron
        // units. Return to the first fitted frame with the skeleton.
        float seam=smoothstep(186.f,192.f,pose.frame.x);
        if(seam>0.f)delta=mix(delta,.0005f*float3(take[int(v.uv.z)]),seam);
        M4 live=bone(pose,part,p);
        M4 carry=part==3?interpolate(neck.transport[0],neck.transport[1],smoothstep(91.f,117.f,p.z)):
            interpolate(neck.transport[part+1],neck.transport[1],.6f*smoothstep(127.f,139.f,p.z));
        if(part!=3 && p.z>127.f)
            carry=SleeveArc::carry(carry,neck.transport[part+1],neck.transport[1],
                                   pose.bones[part==1?3:6],pose.bones[1],part==1?-1.f:1.f,p.z);
        float share=neck.weights.x*(part==3?1.f:smoothstep(115.f,123.f,p.z));
        float4 dynamic=live*float4(tissue(pose,part,p,v.n.xyz),1);
        float4 authored=carry*float4(p+2.f*delta,1);
        // Use the live rotated normals for the sewn trim as well as the panels.
        float3 localNormal=unit((live*float4(v.n.xyz,0)).xyz);
        float4 dressed=mix(dynamic,authored,share);
        if(part==3&&p.z>138.f){
            float3 up=pose.bones[1][2].xyz;
            for(int side=0;side<2;++side)
                dressed.xyz=laceUnderStone(dressed.xyz,neck.collar.stone[side].xyz,up,localNormal);
        }
        n=unit((pose.model*float4(localNormal,0)).xyz);
        return pose.model*dressed;
    }
    float3 local=p+delta;
	M4 m = pose.model * ( part == 8									   ? neck.carried
						  : ( part == 4 && !cervical && v.p.w != 5.f ) ? pose.bones[2]
																	   : bone( pose, part, local ) );
	float3 bindNormal=v.n.xyz;
    if(part==4 && (v.p.w==7.f||v.p.w==8.f) && v.uv.z==-2.f){
        int side=int(p.y>0.f);
        local=pendantPoint(local,neck.collar.swing[side],side?1.f:-1.f,bindNormal);
    }
    if(part==4 && neck.face.gate.x>0.f){
        if(v.p.w==12.f)local=turnGlobe(neck.face,local);
        else if(links[id])local=flexSite(neck.face,links[id],fields,p,delta,shading,bindNormal);
    }
    if(part==4&&v.p.w==11.f)local=supportLid(local,p,lids);
    if(part==7)local=drape(local,neck,bindNormal);
    n=unit((m*float4(bindNormal,0)).xyz);
    float4 live=m*float4(tissue(pose,part,local,bindNormal),1);
    if(!cervical)return live;
    NeckSite site=sites[int(-1.f-v.uv.w)];
    float4 real=float4(0,0,0,site.upper.w),dual=0;
    for(int i=0;i<7;++i){
        float weight=i<4?site.lower[i]:site.upper[i-4];
        real+=neck.spin[i]*weight;
        dual+=neck.dual[i]*weight;
    }
    float inv=1.f/max(dot(real,real),1.e-7f);
    float3 r=real.xyz;
    local+=site.restore.xyz;
    float3 rotation=2.f*cross(r,cross(r,local)+real.w*local);
    float3 shift=real.w*dual.xyz-dual.w*r+cross(r,dual.xyz);
    float3 normal=bindNormal+2.f*inv*cross(r,cross(r,bindNormal)+real.w*bindNormal);
    // NC01 and NC02 map into the recorded skull frame. Transport
    // that frame on the matching rib and cervical links as well as the
    // head. Applying skull yaw at the base raises the flared lower lip
    // of the neck by several centimetres through the stationary jacket.
    float4 quiet=float4(local+(rotation+shift)*inv,1);
    float4 authored=pose.bones[2]*quiet;
    float4 mid=neck.collar.bend*quiet;
    float4 root=neck.collar.root*quiet;
    float4 movement=float4(local-site.restore.xyz,1);
    float4 linkRoot=pose.bones[1]*movement;
    float4 linkMid=pose.bones[15]*movement;
    float4 linkHead=pose.bones[2]*movement;
    float4 a=mix(linkRoot,root,neck.weights.x);
    float4 b=mix(linkMid,mid,neck.weights.x);
    float4 c=mix(linkHead,authored,neck.weights.x);
    float join=smoothstep(142.12f,147.3f,p.z);
    float attach=max(site.upper.w,smoothstep(145.5f,150.85f,p.z));
    float4 point=mix(mix(a,b,join),c,attach);
    float4 localNormal=float4(normal,0);
    float4 facingNormal=float4(bindNormal,0);
    float3 n0=mix((pose.bones[1]*facingNormal).xyz,(neck.collar.root*localNormal).xyz,neck.weights.x);
    float3 n1=mix((pose.bones[15]*facingNormal).xyz,(neck.collar.bend*localNormal).xyz,neck.weights.x);
    float3 n2=(pose.bones[2]*mix(facingNormal,localNormal,neck.weights.x)).xyz;
    n=unit((pose.model*float4(mix(mix(n0,n1,join),n2,attach),0)).xyz);
    // A separate seat for the broad, open lower section. Its visible
    // surface ends above this reserve. Beneath the silk the lip turns
    // in and down, in the body frame, even during a deep compression.
    float tuck=(1.f-smoothstep(140.55f,143.43f,p.z));
    float3 facing=pose.bones[1][2].xyz;
    float3 inset=float3(-.072f*(p.x+1.75f),-.071f*p.y,-.34f);
    float exposed=dot((point-a).xyz,facing);
    point.xyz+=tuck*((pose.bones[1]*float4(inset,0)).xyz-facing*max(exposed,0.f));
    return pose.model*point;
}

// Current and last submitted frames use the same local deformation.
// Collapse the answered echo continuously about the raised bell.
float4 actorPoint(Vertex a,constant Object& obj,bool previous,thread float3& normal,constant FingerHistory& fingers,constant GalleryHistory& locks,int variant=-1){
    normal=a.n.xyz;
    if(obj.joints.info.x==0.f)return float4(a.p.xyz,1.f);
    int action=variant<0?int(obj.joints.info.y):variant;
    float group=a.uv.w,weight=a.uv.z;
    float4 drive=previous?obj.joints.priorTissue:obj.joints.tissue;
    BodyLoad load=previous?obj.joints.priorLoad:obj.joints.load;
    float3 p=a.p.xyz;
    if(action==4){
        if(previous)return float4(ashPoint(p,a.uv,a.c.w,fingers.previous,false,normal),1.f);
        return float4(ashPoint(p,a.uv,a.c.w,fingers.now,true,normal),1.f);
    }
    if(action==3){
        if(previous)return float4(vowPoint(p,a.uv,fingers.previous,false),1.f);
        normal=vowPoint(normal,a.uv,fingers.now,true);
        return float4(vowPoint(p,a.uv,fingers.now,false),1.f);
    }
    if(action==2){
        if(previous)return float4(pillarPoint(p,a.uv,fingers.previous,false),1.f);
        normal=pillarPoint(normal,a.uv,fingers.now,true);
        return float4(pillarPoint(p,a.uv,fingers.now,false),1.f);
    }
    if(action==12){
        if(previous)return float4(kilnPoint(p,a.uv,fingers.previous,false),1.f);
        normal=kilnPoint(normal,a.uv,fingers.now,true);
        return float4(kilnPoint(p,a.uv,fingers.now,false),1.f);
    }
    if(action==30){
        if(previous)return float4(ferryPoint(p,a.uv,fingers.previous,false),1.f);
        normal=ferryPoint(normal,a.uv,fingers.now,true);
        return float4(ferryPoint(p,a.uv,fingers.now,false),1.f);
    }
    if(action==31){
        if(previous)return float4(rookPoint(p,normal,a.uv,fingers.previous,false),1.f);
        normal=rookPoint(p,normal,a.uv,fingers.now,true);
        return float4(rookPoint(p,normal,a.uv,fingers.now,false),1.f);
    }
    if(action==22){
        if(previous)return float4(courtPoint(p,a.uv,fingers.previous,false),1.f);
        normal=courtPoint(normal,a.uv,fingers.now,true);
        return float4(courtPoint(p,a.uv,fingers.now,false),1.f);
    }
    if(action==23){
        if(previous)return float4(galleryPoint(p,a.uv,fingers.previous,locks.previous,false),1.f);
        normal=galleryPoint(normal,a.uv,fingers.now,locks.now,true);
        return float4(galleryPoint(p,a.uv,fingers.now,locks.now,false),1.f);
    }
    if(weight!=0.f && action!=21){
        p+=tissueOffset(p,a.p.w,group,weight,action,drive,false);
        if(!previous)normal+=tissueOffset(normal,a.p.w,group,weight,action,drive,true);
    }
    if(action==19||action==21||action==36)
        p+=responseOffset(a.p,a.uv,action,drive,previous?obj.joints.priorResponse:obj.joints.response);
    if(action==21 && group==3.f){
        if(!previous)normal+=listenerLoad(normal,p,a.uv,load,drive.y,true);
        p+=listenerLoad(p,p,a.uv,load,drive.y,false);
    }
    if(action==21 && group<=2.f && a.uv.y>=200.f){
        int side=int(group)-1;
        if(previous){
            p=foldPoint(p,normal,a.uv,a.c.w,side,fingers.previous,false);
            p+=palmLoad(p,p,side,load,fingers.previous,false);
        }else{
            p=foldPoint(p,normal,a.uv,a.c.w,side,fingers.now,false);
            normal=foldPoint(p,normal,a.uv,a.c.w,side,fingers.now,true);
            normal+=palmLoad(normal,p,side,load,fingers.now,true);
            p+=palmLoad(p,p,side,load,fingers.now,false);
        }
        if(previous) p=fingerPoint(p,a.uv,fingers.previous,false);
        else {
            p=fingerPoint(p,a.uv,fingers.now,false);
            normal=normalize(fingerPoint(normal,a.uv,fingers.now,true));
        }
    }
    float4 point=float4(p,1);
    if(group>=1.f&&group<=obj.joints.info.x){
        int id=int(group)-1;
        point=(previous?obj.joints.prev[id]:obj.joints.now[id])*point;
        if(!previous)normal=(obj.joints.now[id]*float4(normal,0)).xyz;
    }
    if(drive.w>0.f&&action==19){
        // The court bows as the ears of the balance come to rest.
        // Only after the acknowledgement does the court fold shut
        // along its centre seam. Keep the floor and the post planted.
        float age=drive.w;
        float bow=.39f*smoothstep(.025f,.306f,age)-.15f*smoothstep(.35f,.584f,age);
        float incline=group==4.f?bow:0.f;
        float2x2 nod=float2x2(float2(cos(incline),-sin(incline)),float2(sin(incline),cos(incline)));
        float2 hinge=float2(9,142);
        point.xz=hinge+nod*(point.xz-hinge);
        normal.xz=nod*normal.xz;
        float bowWeight=smoothstep(55.f,105.f,p.z)*(1.f-smoothstep(124.f,149.f,p.z));
        if(group==0.f&&(a.uv.y==-12.f||a.uv.y<=-13.f||a.uv.y>=32.f)){
            point.xz+=bow*bowWeight*float2(7.f,-17.f);
        }
        // The two posts ring down together under the weight. Keep all
        // the metal at full scale until the moving ash front reaches it.
        float recoil=smoothstep(.34f,.56f,age)-smoothstep(.56f,.88f,age);
        point.z-=recoil*6.f*smoothstep(0.f,123.f,p.z);
    }else if(drive.w>0.f && action==21){
        // The thumbs drop away from the eyes. Centre and shadow lose the
        // same surface as the last few finger joints turn to cinders.
        float sink=smoothstep(.08f,.93f,drive.w);
        float tilt=group<=2.f ? (group==1.f?1.f:-1.f) : 0.f;
        point.xyz+=sink*float3(-81.f,tilt*45.f,tilt==0.f?-34.f:23.f);
    }else if(drive.w>0.f){
        float4 centre=(previous?obj.joints.prev[2]:obj.joints.now[2])*float4(36.25f,-29.1f,106.f,1.f);
        float t=smoothstep(.065f,.996f,drive.w);
        float s=sin(1.9f*t),c=cos(1.9f*t);
        float2x2 spin=float2x2(float2(c,s),float2(-s,c));
        float3 d=point.xyz-centre.xyz;
        d.xy=spin*d.xy;
        point.xyz=centre.xyz+d*(1.f-t);
        normal.xy=spin*normal.xy;
    }
    return point;
}
// A centimetre field on the undistorted surface. Clip in both
// projections at exactly the same place, with no stochastic alpha.
float ashFront(float3 p,constant Object& obj,int variant=-1){
    float action=variant<0?obj.joints.info.y:float(variant);
    if(action==2.f&&obj.joints.tissue.w>.061f){
        // Tarnish eats out from the flanges into each separate casting.
        float wear=sin(.34f*p.x+1.7f*sin(.39f*p.y))*2.9f+sin(.23f*p.z)*3.6f;
        return 87.f+wear-p.z-.47f*abs(p.y)-194.f*smoothstep(.061f,.968f,obj.joints.tissue.w);
    }
    if(action==12.f && obj.joints.tissue.w>.67f){
        float edge=sin(.51f*p.x+.13f*p.z)*2.1f+cos(.77f*p.y+.212f*p.x)*2.6f;
        return 93.f-abs(p.x)+edge-103.f*smoothstep(.67f,.993f,obj.joints.tissue.w);
    }
    if(action==31.f && obj.joints.tissue.w>.815f){
        float fade=smoothstep(.815f,.993f,obj.joints.tissue.w);
        float edge=sin(.19f*p.x+.16f*p.y)*3.f+sin(.23f*p.z+.42f*p.y)*2.f;
        return 141.f-abs(p.x)+edge-154.f*fade;
    }
    if(action==21.f && obj.joints.tissue.w>.175f){
        float fade=smoothstep(.175f,.977f,obj.joints.tissue.w);
        float edge=sin(.23f*p.x+.19f*p.y)*6.f+sin(.47f*p.y+.12f*p.z)*4.f;
        return 410.f-p.z+edge-.25f*abs(p.y)-472.f*fade;
    }
    if(action!=19.f||obj.joints.tissue.w<=.23f)return 512.f;
    float3 w=sin(p.zxy*float3(.42f,.38f,.23f)+p*.094f);
    float seam=abs(p.y)*.15f+8.f*sin(.16f*p.y+.041f*p.z+1.3f*w.y)
              +3.f*w.x+2.6f*w.z+4.f*cos(p.x*.29f+w.y);
    float age=smoothstep(.23f,.993f,obj.joints.tissue.w);
    return p.z+seam+28.f-375.f*age;
}
// Compute both endpoints once for all projections. The gas, moon,
// window and contact maps and the colour pass see identical geometry.
struct SubmittedSite { float4 world,prior,normal; };
struct SurfaceRow {float4 rest; uint site,first,count,material;};
inline SubmittedSite solveSite(uint id,Vertex a,constant View& v,
    const device packed_short3* take,constant NeckFrames& chain,const device NeckSite *sites,
    const device uint* links,const device FaceDelta* fields,constant LidHistory& lids){
    SubmittedSite s;
    float3 n,m;
    s.world=deform(v.now,a,take,chain.now,sites,n,id,links,fields,lids.now,true);
    s.prior=deform(v.prev,a,take,chain.prev,sites,m,id,links,fields,lids.previous,false);
    s.normal=float4(n,0);
    return s;
}
inline float3 settingTurn(float4 q,float3 p){
    return p+2.f*cross(q.xyz,cross(q.xyz,p)+q.w*p);
}
inline SubmittedSite mountedSite(Vertex a,constant View& v,Setting now,Setting prior){
    SubmittedSite s;
    s.world=v.now.model*float4(settingTurn(now.q,a.p.xyz)+now.offset.xyz,1.f);
    s.prior=v.prev.model*float4(settingTurn(prior.q,a.p.xyz)+prior.offset.xyz,1.f);
    s.normal=float4(unit((v.now.model*float4(settingTurn(now.q,a.n.xyz),0.f)).xyz),0.f);
    return s;
}

kernel void solveNell(uint id[[thread_position_in_grid]],const device Vertex* mesh[[buffer(0)]],
    constant View& v[[buffer(1)]],device SubmittedSite* solved[[buffer(2)]],
    const device packed_short3* take[[buffer(3)]],constant NeckFrames& chain[[buffer(4)]],
    const device NeckSite *sites[[buffer(5)]],const device uint* links[[buffer(7)]],
    const device FaceDelta* fields[[buffer(8)]],constant LidHistory& lids[[buffer(6)]],
    constant SettingBand& band0[[buffer(9)]],constant SettingBand& band1[[buffer(10)]],
    constant SettingEnd& band2[[buffer(11)]]){
    Vertex a=mesh[id];
    if(a.c.w<0.f&&(a.uv.w==3.f||a.uv.w==7.f)&&(a.p.w==7.f||a.p.w==8.f)){
        uint k=uint(-1.f-a.c.w);
        if(k<56)solved[id]=mountedSite(a,v,band0.now[k],band0.prior[k]);
        else if(k<112)solved[id]=mountedSite(a,v,band1.now[k-56],band1.prior[k-56]);
        else solved[id]=mountedSite(a,v,band2.now[k-112],band2.prior[k-112]);
        return;
    }

    solved[id]=solveSite(id,mesh[id],v,take,chain,sites,links,fields,lids);
}
// Separate compact dispatches. The large portrait kernel never binds a
// glove palette and no depth or light pass has its own deformation path.
struct KnuckleFrame { float4 local, prior, normal, oldNormal; };
struct HandRange { uint first, skin; };

kernel void solveGloves(uint k[[thread_position_in_grid]],
    const device Vertex* mesh[[buffer(0)]], constant View& v[[buffer(1)]],
    device SubmittedSite* solved[[buffer(2)]], constant HandHistory& hands[[buffer(11)]],
    const device HandBind* bind[[buffer(12)]], const device HandDelta* changes[[buffer(13)]],
    device KnuckleFrame* raw[[buffer(14)]], constant HandRange& range[[buffer(15)]]){
    uint id=range.first+k;
    Vertex a=mesh[id];
    uint side=uint(a.uv.w)-1u;
    float3 n=a.n.xyz, m=n;
    HandBind b=bind[k];
    float3 p=glovePoint(hands.now.side[side],b,changes,a.p.xyz,n);
    float3 prior=glovePoint(hands.previous.side[side],b,changes,a.p.xyz,m);
    if(k<range.skin){
        raw[k]={float4(p,1.f),float4(prior,1.f),float4(unit(n),0.f),float4(unit(m),0.f)};
    }else{
        uint ray=max(uint(b.a),uint(b.b))/4u;
        uint gain=ray>4||(!b.a&&!b.b)?25u:5u+ray;
        float pinch=hands.now.side[side].gain[gain/4u][gain%4u];
        solved[id]={v.now.model*float4(p,1.f),v.prev.model*float4(prior,1.f),
            float4(unit((v.now.model*float4(n,0.f)).xyz),pinch)};
    }
}
// Distances are evaluated before the world translation. 0.1 mm creases
// must not depend on the distance from the current floating origin.
kernel void gatherKnuckles(uint k[[thread_position_in_grid]],constant View& v[[buffer(1)]],
    device SubmittedSite* solved[[buffer(2)]], const device KnuckleFrame* raw[[buffer(14)]],
    constant HandRange& range[[buffer(15)]], const device KnuckleSite* lines[[buffer(16)]]){
    auto r=raw[k];
    float load=0.f;
    if(lines[k].inverseLower>0.f){
        uint i=lines[k].lower-range.first,j=lines[k].upper-range.first;
        SkinGather now=gloveGather(lines[k],distance(raw[i].local.xyz,r.local.xyz),distance(raw[j].local.xyz,r.local.xyz));
        SkinGather past=gloveGather(lines[k],distance(raw[i].prior.xyz,r.prior.xyz),distance(raw[j].prior.xyz,r.prior.xyz));
        r.local.xyz+=r.normal.xyz*now.shift;
        r.prior.xyz+=r.oldNormal.xyz*past.shift;
        load=now.load;
    }
    solved[range.first+k]={v.now.model*r.local,v.prev.model*r.prior,
        float4(unit((v.now.model*r.normal).xyz),load)};
}

// Both samples arrive from fixed simulation ticks. All geometry passes
// consume exactly one written site. Pressure in w is the signed strain
// of the underlying panel. The current fan reorients the actual threads.
struct FabricPin {uint site,ab,cd,st;};
struct FabricSample {float4 now,prior;};
kernel void cutCloth(uint lane[[thread_position_in_grid]],
                     constant View& v[[buffer(1)]],device SubmittedSite* solved[[buffer(2)]],
                     const device FabricPin* pins[[buffer(17)]],
                     const device FabricSample* frame[[buffer(18)]]){
    const auto pin=pins[lane];
    const auto a=frame[pin.ab&65535],b=frame[pin.ab>>16];
    const auto c=frame[pin.cd&65535],d=frame[pin.cd>>16];
    const float u=float(pin.st&65535)/65535.f,w=float(pin.st>>16)/65535.f;
    const float4 current=mix(mix(a.now,b.now,u),mix(c.now,d.now,u),w);
    const float4 prior=mix(mix(a.prior,b.prior,u),mix(c.prior,d.prior,u),w);
    device SubmittedSite& q=solved[pin.site];
    q.world+=v.now.model*float4(current.xyz,0.f);
    q.prior+=v.prev.model*float4(prior.xyz,0.f);
    q.normal.w=1.f+current.w;
}
// Backing and thread reach here after their own chart, wind and panel
// displacements. Keep each four-sided section rigid relative to its
// moving centre. A loose end inherits one translation from its root.
inline float3 trimTarget(StitchTie tie,float3 a,float3 b,float3 c){
    float3 x=b-a,y=c-a;
    return a+tie.s*x+tie.t*y+tie.heightCm*unit(cross(x,y));
}
// Follow the best rotation of two stretched material directions.
// The section remains round while the centreline follows the fold.
struct PipeFrame {
    float3 x,y,z;
};
inline PipeFrame pipeFrame(float3 a,float3 b,float3 c){
    float3 n=unit(cross(b-a,c-a)),x=unit(b-a);
    return {x,cross(n,x),n};
}
inline PipeFrame pipeTurn(PipeFrame rest,float3 ab,float3 ac,
                          float3 p,float3 q,float3 r){
    float3 z=unit(cross(q-p,r-p));
    float3 u=(q-p)/dot(ab,rest.x);
    float3 v=(r-p-u*dot(ac,rest.x))/dot(ac,rest.y);
    float3 x=unit(u+cross(v,z));
    return {x,cross(z,x),z};
}
inline float3 pipePlace(PipeFrame f,float3 local){
    return f.x*local.x+f.y*local.y+f.z*local.z;
}
// Both times read only the real backing. No thread ever reads
// the result of a neighbouring invocation in this dispatch.
inline float3 spanPull(StitchBridge span,float3 root,float3 end,float3 a,float3 b,float3 c){
    float3 u=b-a,v=c-a,n=unit(cross(u,v));
    float3 seat=a+span.s*u+span.t*v+span.heightCm*n;
    return root+n*clamp(dot(n,seat-(root+(end-root)/3.f)),0.f,span.travelCm);
}
kernel void sewTrim(uint i[[thread_position_in_grid]],const device Vertex* mesh[[buffer(0)]],
                    device SubmittedSite* solved[[buffer(2)]],
                    const device StitchTie* ties[[buffer(3)]],
                    const device uint* copies[[buffer(4)]],
                    const device StitchBridge* bridges[[buffer(5)]],
                    const device ushort* bridgeIndex[[buffer(6)]]){
    const StitchTie tie=ties[i];
    const device uint* span=copies+tie.first;
    const device SubmittedSite& a=solved[tie.a];
    const device SubmittedSite& b=solved[tie.b];
    const device SubmittedSite& c=solved[tie.c];
    if(tie.profile==RolledPiping){
        const float3 pa=mesh[tie.a].p.xyz,pb=mesh[tie.b].p.xyz,pc=mesh[tie.c].p.xyz;
        const PipeFrame rest=pipeFrame(pa,pb,pc);
        const PipeFrame now=pipeTurn(rest,pb-pa,pc-pa,a.world.xyz,b.world.xyz,c.world.xyz);
        const PipeFrame old=pipeTurn(rest,pb-pa,pc-pa,a.prior.xyz,b.prior.xyz,c.prior.xyz);
        float3 target=trimTarget(tie,a.world.xyz,b.world.xyz,c.world.xyz);
        float3 last=trimTarget(tie,a.prior.xyz,b.prior.xyz,c.prior.xyz);
        const uint key=bridgeIndex[i];
        if(key){
            const StitchBridge link=bridges[key-1];
            const StitchTie peer=ties[link.other];
            const device SubmittedSite& d=solved[peer.a];
            const device SubmittedSite& e=solved[peer.b];
            const device SubmittedSite& f=solved[peer.c];
            const device SubmittedSite& x=solved[link.a];
            const device SubmittedSite& y=solved[link.b];
            const device SubmittedSite& z=solved[link.c];
            target=spanPull(link,target,trimTarget(peer,d.world.xyz,e.world.xyz,f.world.xyz),
                            x.world.xyz,y.world.xyz,z.world.xyz);
            last=spanPull(link,last,trimTarget(peer,d.prior.xyz,e.prior.xyz,f.prior.xyz),
                          x.prior.xyz,y.prior.xyz,z.prior.xyz);
        }
        float3 root=0.f;
        for(uint k=0;k<4;++k)root+=mesh[span[k]].p.xyz;
        for(uint k=0;k<tie.count;++k){
            device SubmittedSite& v=solved[span[k]];
            const float3 d=mesh[span[k]].p.xyz-.25f*root;
            const float3 local(dot(rest.x,d),dot(rest.y,d),dot(rest.z,d));
            v.world.xyz=target+pipePlace(now,local);
            v.prior.xyz=last+pipePlace(old,local);
        }
        return;
    }
    float3 centre=0.f,old=0.f;
    for(uint k=0;k<4;++k){
        const device SubmittedSite& v=solved[span[k]];
        centre+=v.world.xyz;
        old+=v.prior.xyz;
    }
    const float3 current=trimTarget(tie,a.world.xyz,b.world.xyz,c.world.xyz)-.25f*centre;
    const float3 previous=trimTarget(tie,a.prior.xyz,b.prior.xyz,c.prior.xyz)-.25f*old;
    for(uint k=0;k<tie.count;++k){
        device SubmittedSite& v=solved[span[k]];
        v.world.xyz+=current;
        v.prior.xyz+=previous;
    }
}
// Applied after flesh, before computing the final animated normals.
// Every site belongs to the fibre. The three support points are skin,
// so there is no read/write aliasing between threads in this dispatch.
inline float3 seatFibre(SurfacePin pin,float3 axis,float3 raw,float3 a,float3 b,float3 c){
    float3 along=b-a,up=c-a;
    float3 base=a+pin.seat.x*along+pin.seat.y*up+axis*pin.seat.z;
    float3 n=unit(cross(along,up));
    float3 slide=raw-base;
    slide-=n*dot(slide,n);
    float scale=rsqrt(1.f+dot(slide,slide)*400.f);
    return base+slide*(scale*pin.seat.w);
}
kernel void mountFibres(uint i[[thread_position_in_grid]],const device Vertex* mesh[[buffer(0)]],
    constant View& view[[buffer(1)]],
    device SubmittedSite* solved[[buffer(2)]],const device SurfacePin* pins[[buffer(3)]]){
    SurfacePin pin=pins[i];
    device SubmittedSite& q=solved[pin.site];
    const device SubmittedSite& a=solved[pin.a];
    const device SubmittedSite& b=solved[pin.b];
    const device SubmittedSite& c=solved[pin.c];
    float4 ray=float4(normalize(mesh[pin.site].p.xy),0,0);
    float3 axis=(view.now.model*(view.now.bones[2]*ray)).xyz;
    float3 old=(view.prev.model*(view.prev.bones[2]*ray)).xyz;
    q.world.xyz=seatFibre(pin,axis,q.world.xyz,a.world.xyz,b.world.xyz,c.world.xyz);
    q.prior.xyz=seatFibre(pin,old,q.prior.xyz,a.prior.xyz,b.prior.xyz,c.prior.xyz);
}
// Preserve the source interpolation of the cut. Local curvature, raised
// stitches, settings and facets follow the fully solved support. Both
// instants are evaluated from their own changing frames.
inline float3 trimPoint(ReliefMount cut,float3 a,float3 b,float3 c,thread float3& n){
    const float3 s=b-a,t=c-a;
    const float3 x=unit(s),z=unit(cross(s,t)),y=cross(z,x);
    n=unit(x*cut.grain.x+y*cut.grain.y+z*cut.grain.z);
    return a+s*cut.place.x+t*cut.place.y+z*cut.place.z;
}
inline SubmittedSite trimFit(ReliefMount cut,const device SubmittedSite* solved){
    const SubmittedSite a=solved[cut.a],b=solved[cut.b],c=solved[cut.c];
    float3 n,prior;
    float3 p=trimPoint(cut,a.world.xyz,b.world.xyz,c.world.xyz,n);
    float3 q=trimPoint(cut,a.prior.xyz,b.prior.xyz,c.prior.xyz,prior);
    float2 weights=saturate(cut.place.xy);
    weights/=max(1.f,weights.x+weights.y);
    float strain=a.normal.w+weights.x*(b.normal.w-a.normal.w)+weights.y*(c.normal.w-a.normal.w);
    return SubmittedSite{float4(p,1.f),float4(q,1.f),float4(n,strain)};
}
// Read only the already posed, unmodified supports. Each target has
// one writer. Evaluating from the fixed bind or from the previous
// frame would either suppress the tension or leave a one-tick lag.
struct FoldHistory {float3 now,prior;};
kernel void measureTissue(uint id[[thread_position_in_grid]],
                            const device SubmittedSite* skin[[buffer(2)]],
                            const device furrow::Gauge* field[[buffer(3)]],
                            device FoldHistory* changes[[buffer(4)]]){
    const auto g=field[id];
    const auto a=skin[g.across0],b=skin[g.across1];
    const auto c=skin[g.along0],d=skin[g.along1];
    changes[id]=FoldHistory{
        furrow::shift(g,b.world.xyz-a.world.xyz,d.world.xyz-c.world.xyz),
        furrow::shift(g,b.prior.xyz-a.prior.xyz,d.prior.xyz-c.prior.xyz)};
}
kernel void moveTissue(uint id[[thread_position_in_grid]],
                        device SubmittedSite* skin[[buffer(2)]],
                        const device furrow::Gauge* field[[buffer(3)]],
                        const device FoldHistory* changes[[buffer(4)]]){
    const auto site=field[id].site;
    skin[site].world.xyz+=changes[id].now;
    skin[site].prior.xyz+=changes[id].prior;
}

kernel void fitOrnaments(uint i[[thread_position_in_grid]],
                         device SubmittedSite* solved[[buffer(2)]],
                         const device ReliefMount* mounts[[buffer(3)]]){
    ReliefMount cut=mounts[i];
    SubmittedSite p=trimFit(cut,solved);
    if(cut.place.w>0.f){
        const SubmittedSite next=trimFit(mounts[uint(cut.place.w)],solved);
        p.world.xyz=mix(p.world.xyz,next.world.xyz,cut.grain.w);
        p.prior.xyz=mix(p.prior.xyz,next.prior.xyz,cut.grain.w);
        p.normal=mix(p.normal,next.normal,cut.grain.w);
        p.normal.xyz=unit(p.normal.xyz);
    }
    solved[cut.base+i]=p;
}
// Rotate the smoothed rest normal through the change in oriented
// area of the final welded fan. This includes the independent 24 Hz
// resting take, the globe-facing lid arc and concurrent muscle loads.
// Each thread owns its normal. Only immutable positions are shared.
kernel void settlePortrait(uint index[[thread_position_in_grid]],const device Vertex* mesh[[buffer(0)]],
    constant View& v[[buffer(1)]],device SubmittedSite* solved[[buffer(2)]],
    const device SurfaceRow* rows[[buffer(3)]],const device uint2* pairs[[buffer(4)]]){
    const auto row=rows[index];
    const float3 p=solved[row.site].world.xyz;
    float3 area=0.f;
    for(uint k=row.first;k<row.first+row.count;k++){
        uint2 pair=pairs[k];
        area+=cross(solved[pair.x].world.xyz-p,solved[pair.y].world.xyz-p);
    }
    const float span=length(area);
    if(span<row.rest.w*.0001f)return;
    const bool sewing=row.material<=6u;
    const float4x4 skull=v.now.model*(sewing?bone(v.now,int(mesh[row.site].uv.w),mesh[row.site].p.xyz):v.now.bones[2]);
    const float3 r=unit((skull*float4(row.rest.xyz,0.f)).xyz);
    // A skirt site without a welded fan retains the analytic normal
    // supplied by drape. On a complete skirt fan its displaced area
    // already includes that bend. Start the transfer on the hip carrier.
    const bool draped=sewing&&mesh[row.site].uv.w==7.f;
    const float3 n=sewing&&!draped?solved[row.site].normal.xyz:
                   unit((skull*float4(mesh[row.site].n.xyz,0.f)).xyz);
    const float3 s=area/span;
    const float3 axis=cross(r,s);
    const float cosine=dot(r,s);
    const float3 a=cross(axis,n);
    const float3 moved=cosine<-.999f?s:unit(n+a+cross(axis,a)/(1.f+cosine));
    solved[row.site].normal=float4(moved,sewing?solved[row.site].normal.w:span/row.rest.w);
}
inline float retainedCm(Vertex a, constant Object& obj,constant FingerHistory& fingers,float ashCm,int variant=-1){
    float action=variant<0?obj.joints.info.y:float(variant);
    if(obj.state.x==2.f&&action==21.f&&a.uv.w>0.f&&a.uv.w<3.f)
        return min(ashCm,separationDistance(a.uv,fingers.now));
    if(obj.state.x==2.f&&action==31.f&&a.uv.w>0.f)
        return min(ashCm,rookRetainedCm(a.p.xyz,int(a.uv.z),fingers.now));
    if(obj.state.x==2.f&&action==12.f)
        return min(ashCm,kilnRetainedCm(a.uv,fingers.now));
    if(obj.state.x==2.f&&action==4.f)
        return min(ashCm,ashRetained(a.p.xyz,a.uv,a.c.w,fingers.now));
    if(obj.state.x==2.f&&action==23.f&&obj.joints.tissue.w>.12f) {
        // The spectator unravels from the hem towards the hairline.
        // Draw and shadow cut the same bind-space contour.
        float h=a.uv.y>=1000.f ? 473.f-107.f*a.uv.z : a.p.z;
        float fringe=6.f*sin(.23f*a.p.x+.11f*a.p.y+2.f*sin(.11f*h));
        float front=mix(-9.f,496.f,smoothstep(.12f,.99f,obj.joints.tissue.w));
        return min(ashCm,h+fringe-front);
    }
    return ashCm;
}
inline Out projectSurface(Vertex a,SubmittedSite site,constant View& v,constant Object& obj,constant FingerHistory& fingers,constant GalleryHistory& locks,int variant=-1,int domain=-1,thread float4* publishedPrior=nullptr){
    float kind=domain<0?obj.state.x:(domain==StreetDomain?0.f:(domain==CastDomain?2.f:1.f));
    float rigAction=variant<0?obj.joints.info.y:float(variant);
    Out o;
    float3 n,m;float4 world,old;
    if(kind==1.f) {
        world=site.world;old=site.prior;n=site.normal.xyz;
    }else if(domain==StreetDomain&&obj.state.z!=0.f){
        world=obj.model*float4(a.p.xyz,1.f);
        old=obj.state.z>0.f?obj.prior*float4(a.p.xyz,1.f):world+float4(v.originDelta.xyz,0);
        n=(obj.model*float4(a.n.xyz,0.f)).xyz;
    }else if(domain==StreetDomain){
        world=float4(a.p.xyz+obj.model[3].xyz,1.f);
        old=world+float4(v.originDelta.xyz,0);
        n=a.n.xyz;
    }else{
        world=obj.model*actorPoint(a,obj,false,n,fingers,locks,variant);
        old=kind==2.f?obj.prior*actorPoint(a,obj,true,m,fingers,locks,variant):world+float4(v.originDelta.xyz,0);
        n=(obj.model*float4(n,0)).xyz;
    }
    if(publishedPrior)*publishedPrior=old;
    o.clip=v.now.clip*world;o.prev=v.prev.clip*old;
    o.ashCm=domain==StreetDomain?1000.f:ashFront(a.p.xyz,obj,variant);
    o.retained[0]=domain==StreetDomain?1.f:retainedCm(a,obj,fingers,o.ashCm,variant);
    o.bindCm=a.p.xyz;
    o.restNormal=half3(a.n.xyz);
    o.filmSite=0;o.tissue=0.h;o.section=0.h;
    o.recipients=kind==1.f?nellSites(a.p,a.uv):0u;
    o.exposure=half4(obj.exposure);
    if(kind==1.f&&(a.p.w==2.f||a.p.w==3.f||a.p.w==4.f||a.p.w==6.f)){
        float row=clamp((94.f-a.p.z)*.032f+.70f,0.f,3.f);
        int k=min(int(row),2);
        o.filmSite.x=half(mix(obj.absorbed[k],obj.absorbed[k+1],row-float(k)));
    }
    o.stress=0;
    o.creases=0;o.oil=0;
    if(kind==1.f)o.stress.x=half(clamp(site.normal.w,0.f,4.f));
    if(kind==2.f){
        int group=int(a.uv.w),feature=int(rigAction);
        float4 load=obj.joints.load.pressure;
        float4 pull=obj.joints.load.strain;
        if(feature==21&&group>=1&&group<=3&&!sectionCap(a.uv)) {
            float up=0.f;
            if(group<=2) {
                PalmAxes h=fingers.now.pad[group-1];
                up=dot(a.p.xyz-h.centre.xyz,h.up.xyz);
            }
            o.recipients=markBit(applauseSite(a.uv,up));
        }else if(feature==12) {
            o.recipients=markBit(kilnSite(a.uv));
            o.stress=half2(load.z,load.w);
        }else if(feature==3) {
            o.recipients=markBit(vowSite(group));
        }else if(feature==2) {
            o.recipients=markBit(pillarSite(group,int(a.uv.x+.5f)));
        }else if(feature==23) {
            o.recipients=markBit(group);
        }else if(feature==22) {
            o.recipients=markBit(courtSite(int(a.p.w),group,int(a.uv.y)));
        }else if(feature==31&&group>0) {
            int link=int(a.uv.z);
            if((link>=0&&link<=25)||link==30||(link>=31&&link<=35)||link==56||link==76)
                o.recipients=markBit(int(rookPart(link,int(a.p.w))));
        }
        // Classify each authored site before the reply tint, palm chart
        // or actor LOD rewrites the source tags. Never interpret the
        // packed alternate crease normal in c.w as a wound.
        if(feature==21&&group>0&&group<=2) {
            if((a.p.w==39.f&&a.uv.z<=0.f&&a.uv.x==0.f)||(sectionCap(a.uv)&&a.c.w<=1.f)) {
                float marrow=sectionCap(a.uv)?0.f:saturate(-a.uv.z);
                o.section=half3(saturate(max(4.2f*abs(a.c.w),marrow)),saturate(a.c.w),marrow);
            } else if(carpalBundle(a.uv.z)||a.uv.z==336.f) {
                o.tissue=half(a.uv.z==357.f?VesselLayer:a.uv.z==358.f?FatLayer:
                              a.uv.z==359.f?MuscleLayer:CollagenLayer);
            }
        }
        if(obj.joints.info.x==0.f&&a.p.w==39.f&&a.uv.z<0.f){
            o.filmSite.x=half(a.uv.z); // rigid archive pigment family
        }else if(feature==21&&group>0&&group<=2&&(a.p.w==39.f||a.p.w==35.f)){
            int sheet=int(.125f*a.uv.z+.5f);
            bool wrist=sectionCap(a.uv)||(a.uv.z<=0.f&&a.uv.x==0.f&&a.c.w!=0.f);
            bool split=sheet>=37&&sheet<=40&&a.n.w<.502f;
            bool hood=sheet==17&&a.c.g<.142f;
            bool lifted=a.uv.z==353.f;
            float groove=sheet>=1&&sheet<=40?smoothstep(.024f,.48f,8.f*float(sheet)-a.uv.z):0.f;
            if(a.uv.z==352.f)groove=1.f; // actual recessed nail folds
            if(a.p.w==35.f){
                // Project onto each distal ray. The plate root falls
                // 0.62-1.06 local pad radii beyond its distal pivot.
                int end=3*clamp(int(a.uv.y)-200,0,9)+2;
                float4 pivot=fingers.now.link[end].pivot;
                float3 axis=unit(pivot.xyz-fingers.now.link[end-1].pivot.xyz);
                float along=dot(a.p.xyz-pivot.xyz,axis)/max(.01f,pivot.w);
                groove=1.f-smoothstep(.86f,1.45f,along);
            }
            o.filmSite=half2(half(groove),half(!(wrist||split||hood||lifted)));
        }else if(feature==21&&group==3&&a.p.w==39.f){
            // Leave the socket, inner cleft and cut cranial surfaces alone.
            o.filmSite.y=half(a.uv.y==300.f);
        }else if(feature==31){
            // ORK1 uses 58 for both cheek and raw tissue. Only the pale
            // cere on link 2 is intact. 59 is leg scute or orbital trim.
            bool cheek=a.p.w==58.f&&a.uv.z==2.f&&a.c.g>.025f&&a.c.r<1.58f*a.c.g;
            bool scute=a.p.w==59.f&&a.uv.z!=2.f;
            o.filmSite.y=half(cheek||scute);
        }
        if(feature==4)o.stress=half2(fingers.now.link[int(a.uv.z)/6].pivot.y,
                                    ashInjury(a.uv,a.c.w,fingers.now));
        if(feature==21){
            if(group<3&&group>0){
                float flex=fingers.now.link[3*clamp(int(a.uv.y)-200,0,9)].shift.w;
                float joint=1.f-smoothstep(.22f,.53f,abs(fract(a.uv.x)-.5f));
                o.stress=half2(group==1?load.x:load.y,flex*joint);
            }else o.stress=half2(load.z,load.w);
        }else if(feature==22){
            o.stress=half2(load.x,load.z);
        }else if(feature==2){
            o.stress=half2(group==5?abs(load.y):0.f,pull.z);
        }else if(feature==23){
            o.stress=half2(max(load.x,load.y),max(load.z,load.w));
        }else if(feature==31){
            o.stress=half2(rookWear(a.p.xyz,int(a.uv.z),int(a.p.w),obj.joints.load),
                           group==2?pull.x:group==3?pull.y:0.f);
        }else if(feature==30){
            o.stress=half2(pull.xy);
            if(a.p.w!=39.f)o.filmSite.x=half(world.z-obj.model[3].z);
            if(group==1||group==2){
                o.filmSite.y=half(ferryFall(a.p.y,fingers.now.sheet[5],fingers.now.sheet[6]).x);
                o.recipients=markBit(ferryChannel(a.p.y));
            }
        }
    }
    o.planeCm=world.xy;
    o.world=world.xyz;o.n=float4(n,a.n.w);o.c=a.c;o.uv=a.uv.xy;
    if(kind==1.f&&a.p.w>=2.f&&a.p.w<=4.f){
        // SF01. Expand at authored corners, then interpolate each control.
        // x strain is the value submitted by the coupled garment solve.
        uint code=uint(a.c.w);
        o.creases=half4(float4(code&63u,(code>>6)&63u,(code>>12)&31u,(code>>17)&31u)*
                         float4(1.f/63.f,1.f/63.f,1.f/31.f,1.f/31.f));
        o.c.w=float((code>>22)&1u);
        o.stress.y=half((code>>23)&1u);
        // The tissue section is unused on textiles. Leave its first
        // lane at zero and reuse the other two for side and cap labels.
        const auto threadSite=threadSurface::read(a.n.w);
        o.n.w=threadSite.roughness;
        o.section.yz=half2(half(threadSite.rail),half(threadSite.band));
    }
    // The shared chart also serves foliage. Only bird packets supply
    // a positive coat multiplier. Eyes and bill retain their own pigments.
    if(kind==2.f&&a.p.w==34.f&&obj.joints.info.y==-1.f&&obj.joints.response.y>0.f){
        float4 coat=obj.joints.response;
        float chroma=max(a.c.x,max(a.c.y,a.c.z))-min(a.c.x,min(a.c.y,a.c.z));
        float feathers=smoothstep(.013f,.051f,a.c.y)*(1.f-smoothstep(.12f,.25f,chroma));
        o.c.xyz*=mix(float3(1.f),coat.xyz,feathers);
        o.c.xyz*=1.f-.48f*coat.w*(1.f-smoothstep(.35f,4.f,a.p.z));
    }
    o.mat=a.p.w;o.actor=kind;o.reply=0.f;
    // TissueSite.hpp. Preserve any positive emission and the signed
    // tissue or crease fields of Last Applause. Decode before the reply
    // light. One flat code follows the same corner as the base material.
    if(o.actor==2.f&&a.c.w<=-17.f&&a.c.w>=-22.f&&floor(a.c.w)==a.c.w){
        int actor=int(rigAction);
        // The Bell Provost and the unengaged Widow draw the same
        // sculpture through the rigid cast path without an action.
        bool rigidWidow=obj.joints.info.x==0.f&&(a.p.w==39.f||a.p.w==40.f);
        if((actor>=5&&actor<=11)||(actor>=14&&actor<=20)||actor==36||rigidWidow){
            o.tissue=half(-16.f-a.c.w);
            o.c.w=0.f;
        }
    }
    o.piece=float2(kind==2.f?rigAction:0.f,a.uv.w);
    if(domain==StreetDomain&&a.p.w==47.f&&a.uv.w==10.f&&a.uv.z!=0.f){
        const auto fitted=orra::joiner::decode(a.uv.z);
        o.piece.x=fitted.key;
        o.filmSite=half2(fitted.local);
    }
    if(domain==StreetDomain&&a.p.w==45.f&&a.uv.w<0.f)
        o.piece.y=a.uv.w-obj.state.y;
    if(domain==StreetDomain&&a.p.w==45.f&&a.uv.z<=-65536.f){
        o.piece.x=-float(uint(-a.uv.z)>>16u);
        o.filmSite=half2(casement::chart(a.uv.z));
    }
    if(o.actor==1.f&&(a.p.w==7.f||a.p.w==8.f)){
        // An embossed hip ornament is static on the waist. It shares
        // the brass finish with the independently moving settings.
        const bool embossed=a.uv.w==7.f&&a.uv.z==-5.f&&a.p.w==7.f;
        if(embossed||((a.uv.w==3.f||a.uv.w==7.f)&&a.c.w<0.f)){
            o.piece.x=1.f;
            o.c.w=0.f;
        }else if(a.uv.w==4.f){
            o.piece.x=a.uv.z==-3.f?2.f:3.f;
            // An ORR2 swinging pendant binds its backing and bezel to the
            // stone's motion. The surface receives a conductor response.
            if(a.uv.z==-2.f&&a.p.w==8.f&&a.c.w<0.f){
                o.mat=7.f;
                o.n.w=.255f;
                o.c.w=0.f;
            }
        }
    }
    // Only unarticulated cut faces carry the signed tissue field.
    // A crease vertex uses w to transmit an octahedral normal.
    if(o.piece.x==21.f&&a.uv.w<3.f&&!(a.p.w==39.f&&a.uv.z<=0.f&&a.uv.x==0.f)&&!(sectionCap(a.uv)&&a.c.w<=1.f))o.c.w=0.f;
    if(o.piece.x==21.f&&a.uv.w<3.f&&a.p.w==39.f&&!sectionCap(a.uv)){
        o.creases=half4(palmChart(a.p,a.n.xyz,a.uv,fingers.now,int(a.uv.w)-1,o.uv));
        if(a.uv.z==352.f||a.uv.z==353.f)o.oil=half(2.f);
        if(a.uv.z>292.f&&a.uv.z<324.f)
            o.oil=half((a.uv.z<308.f?-1.f:1.f)*(1.f-smoothstep(.358f,.502f,a.n.w)));
    }
    if(o.piece.x==21.f&&a.uv.w>=1.f&&a.uv.w<=2.f&&
       (o.tissue>0.h||(o.section.x>0.h&&!sectionCap(a.uv)))){
        PalmAxes axes=fingers.now.pad[int(a.uv.w)-1];
        float3 d=a.p.xyz-axes.centre.xyz;
        o.creases=half4(dot(d,axes.front.xyz),dot(d,axes.side.xyz),dot(d,axes.up.xyz)+125.f,-1.f);
    }
    if(o.piece.x==23.f){
        o.uv.x=4.f*fract(a.uv.x);
        o.uv.y=a.uv.y==106.f || a.uv.y>=1000.f?a.uv.y:0.f;
    }
    if(o.actor==2.f){
        if(v.strandLod.y==23.f)o.bindCm=obj.model[3].xyz; // actor pivot for the motion readback
        // Only the Widow's worn brass replies. A shared mesh can play a different role.
        float t=obj.joints.tissue.w;
        if(obj.state.w>.5f){
            bool bell=a.uv.z==1.f&&a.p.w==33.f&&a.uv.w==3.f;
            o.reply=bell?obj.state.y*(1.f-smoothstep(.03f,.82f,t)):0.f;
        }else if(rigAction==4.f){
            // Only the ommatidia carry the response. Erase link codes.
            o.c.w=a.p.w==51.f?obj.state.y*.197f:0.f;
        }else if(rigAction==3.f){
            // Only the offered palm, the broken flower at the breast
            // and its matching pale glass answer the player.
            if(a.p.w==53.f){
                if(a.uv.w==5.f)o.c.w=.47f*obj.state.y;
                if(a.uv.w==28.f)o.c.w=.31f*obj.state.y;
                if(a.uv.w==16.f&&a.uv.x==11.f)o.c.w=.134f*obj.state.y;
            }
        }else if(rigAction==2.f){
            // A reply travels along the surviving enamel, leaving the
            // hollow and the iron under the same street lighting.
            if(a.p.w==65.f&&(a.uv.w!=29.f||obj.joints.load.loss.x<=0.f))o.c.w+=.137f*obj.state.y;
        }else if(rigAction==12.f){
            if(a.p.w==34.f)o.c.w*=.162f+1.23f*obj.joints.load.pressure.z+.23f*obj.state.y;
        }else if(rigAction==19.f){
            float lead=obj.joints.info.z>1.f?3.f:2.f;
            if(a.uv.w==lead&&a.uv.y==53.f)o.c.w+=obj.state.y*1.47f;
        }else if(rigAction==21.f){
            if(a.p.w==34.f) o.c.w+=obj.state.y*.94f;
            if(a.p.w==40.f && a.uv.w==4.f) o.c.w+=obj.state.y*.012f;
        }else if((rigAction!=22.f&&rigAction!=23.f&&rigAction!=31.f)||a.p.w==34.f)
            o.c.w+=obj.state.y*.24f;
        if(t>0.f&&rigAction!=22.f)o.c.rgb*=mix(float3(1),float3(.49f,.16f,.055f),smoothstep(.03f,.88f,t));
        if(obj.state.z==0.f)o.actor=3.f;
    }
    return o;
}
constant uint surfaceDomain [[function_constant(1)]];
constant int surfaceRig [[function_constant(2)]];
constant bool debugMaterials [[function_constant(3)]];
vertex Out chartedGeometry(uint id[[vertex_id]],const device Vertex* mesh[[buffer(0)]],
    constant View& v[[buffer(1)]],constant Object& obj[[buffer(2)]],
    const device SubmittedSite* solved[[buffer(3)]],constant FingerHistory& fingers[[buffer(6)]],constant GalleryHistory& locks[[buffer(9)]],
    const device HandPaint* chartData[[buffer(11)]],
    const device float4* water[[buffer(12)]],const device float4* priorWater[[buffer(13)]]){
    const bool character=surfaceDomain==CharacterDomain||surfaceDomain==ComplexionDomain;
    SubmittedSite s={};
    if(character)s=solved[id];
    Vertex a=mesh[id];
    const bool shore=surfaceDomain==StreetDomain&&orra::shore::marked(a.p.w,a.uv.w);
    const float strip=a.uv.w;
    if(shore)a.uv.w=orra::shore::stock(a.p.w,strip);
    Out o=projectSurface(a,s,v,obj,fingers,locks,surfaceRig,int(surfaceDomain));
    // The flat lane is the datum tag on street stock only. A cast
    // vertex continues to carry its independent response here.
    if(shore){
        o.reply=strip;
        // No contact-paint mask on town stock. Carry its hydraulic
        // address flat, without touching the board or stone UV chart.
        const auto local=orra::shore::owner(strip);
        o.recipients=local?uint(obj.state.w)+local:0u;
    }
    // A mobile casting keeps its own iron texture and its linked wet
    // receiver. The last column of obj.model is the axle in render space.
    if(surfaceDomain==StreetDomain&&obj.state.z!=0.f&&a.p.w==44.f&&obj.state.w>0.f){
        o.reply=orra::shore::attached(obj.absorbed.x,uint(obj.state.w));
        o.recipients=uint(obj.state.w);
    }
    if(surfaceDomain==StreetDomain&&a.p.w==48.f)
        o.reply=a.uv.z>0.f?obj.state.w+a.uv.z:0.f;
    // All open liquid skins follow their actual grid, including channels
    // shallower than a centimetre. The declared depth is an initial fill,
    // not a switch for motion. Keep depth separate from the large world Z
    // so a submillimetre film can still reach the real bed.
    if(surfaceDomain==StreetDomain&&a.p.w==48.f&&a.uv.w>0.f&&a.n.z>.5f){
        float3 rest=o.world;
        float3 old=rest+v.originDelta.xyz;
        const float head=fluidGridAt(water,rest).z;
        const float last=fluidGridAt(priorWater,old).z;
        // Interpolate signed fill against the triangles actually drawn.
        // The flat material depth cannot describe a receding shoreline.
        const float depth=a.uv.w+head;
        o.bindCm=float3(a.uv.w+last,depth,rest.z);
        o.retained[0]=depth==0.f?-FLT_MIN:depth;
        o.world.z+=head;
        old.z+=last;
        o.clip=v.now.clip*float4(o.world,1.f);
        o.prev=v.prev.clip*float4(old,1.f);
    }
    // Preserve the authored cross-sections for geometry diagnostics.
    // Their posed strands enter radiance and light-space coverage once.
    if(character&&a.p.w==14.f&&(a.c.w== -2.f||a.c.w>=0.f)){
        int view=int(v.strandLod.y);
        if(view==0||(view>=4&&view<=9))o.retained[0]=-1.f;
    }
    if(character&&gloveChart(a.uv)){
        o.piece.x=-1.f;
        o.stress.x=half(s.normal.w);
        if(a.p.w!=6.f){
            const HandPaint paint=chartData[uint(-2.f-a.uv.z)];
            o.creases=half4(paint.lines);
            o.stress.y=half(paint.finish.x);
            // NW01 shares the HC01 split site. Keep each channel separate.
            o.oil=half(paint.finish.y);
            o.filmSite=half2(paint.finish.zw);
        }
    }
    return o;
}
// Isolated triangles for the NY01/OF01 and sparse-field omission
// checks. They have no adjacent fan and cannot test final lid shading.
vertex Out probeSite(uint id[[vertex_id]],const device Vertex* mesh[[buffer(0)]],
    constant View& v[[buffer(1)]],constant Object& obj[[buffer(2)]],const device packed_short3* take[[buffer(3)]],
    constant NeckFrames& chain[[buffer(4)]],const device NeckSite *sites[[buffer(5)]],
    constant FingerHistory& fingers[[buffer(6)]],constant GalleryHistory& locks[[buffer(9)]],const device uint* links[[buffer(7)]],
    const device FaceDelta* fields[[buffer(8)]],constant LidHistory& lids[[buffer(10)]]){
    SubmittedSite s={};
    if(obj.state.x==1.f)s=solveSite(id,mesh[id],v,take,chain,sites,links,fields,lids);
    return projectSurface(mesh[id],s,v,obj,fingers,locks);
}
// City meshes have no skinning or dissolution. Keep the exact same
// translated position in static colour and every caster projection.
vertex float4 staticDepth(uint id[[vertex_id]],const device Vertex* mesh[[buffer(0)]],
    constant View& v[[buffer(1)]],constant Object& obj[[buffer(2)]]){
    return v.sun*float4(mesh[id].p.xyz+obj.model[3].xyz,1.f);
}
struct ShadowVertex {
    float4 clip [[position]];
    float retained [[clip_distance]] [1];
};
vertex ShadowVertex shadeDepth(uint id[[vertex_id]],const device Vertex* mesh[[buffer(0)]],
    constant View& v[[buffer(1)]],constant Object& obj[[buffer(2)]],
    const device SubmittedSite* solved[[buffer(3)]],constant FingerHistory& fingers[[buffer(6)]],constant GalleryHistory& locks[[buffer(9)]]){
    Vertex a=mesh[id];float3 n;
    ShadowVertex o;
    o.retained[0]=retainedCm(a,obj,fingers,ashFront(a.p.xyz,obj,surfaceRig),surfaceRig);
    // Original tubes are the carriers of real procedural follicles.
    // Their physical widths live in the short-fibre volume at shading.
    if(obj.state.x==1.f&&a.p.w==14.f&&(a.c.w==-2.f||a.c.w>=0.f))o.retained[0]=-1.f;
    o.clip=v.sun*(obj.state.x==1.f?solved[id].world:obj.model*actorPoint(a,obj,false,n,fingers,locks,surfaceRig));
    return o;
}
// In each axis fold a box of three bilinear PCF evaluations into two.
// The centre weight stays constant as the footprint crosses texel centres.
inline float boxVisibility(depth2d<float> map,float2 uv,float depth){
    float2 side=float2(map.get_width(),map.get_height());
    float2 at=uv*side-.5f;
    float2 base=floor(at)+.5f;
    auto x=transport::box(fract(at.x)),y=transport::box(fract(at.y));
    float2 a=(base+float2(x.a,y.a))/side,b=(base+float2(x.b,y.b))/side;
    float lo=mix(map.sample_compare(compare,a,depth),map.sample_compare(compare,float2(b.x,a.y),depth),x.weightB);
    float hi=mix(map.sample_compare(compare,float2(a.x,b.y),depth),map.sample_compare(compare,b,depth),x.weightB);
    return mix(lo,hi,y.weightB);
}
inline float gasRadiance(float d2,float separation,float strength){
    return bake::gasRadiance(d2,separation,strength);
}
inline float shade(float3 p,constant M4& projection,depth2d<float> depth,
                   texture2d<ushort> gasMap,uint slot,float3 source){
    float4 h=projection*float4(p,1);
    if(h.w<=0.f||h.z<=0.f||h.z>=h.w)return gas::access(gasMap,slot,p-source);
    float edge=max(abs(h.x),abs(h.y))/h.w;
    if(edge>=1.f)return gas::access(gasMap,slot,p-source);
    float pc=boxVisibility(depth,toUV(h),h.z/h.w+.000035f);
    if(edge<=.91f)return pc;
    return mix(pc,gas::access(gasMap,slot,p-source),smoothstep(.91f,1.f,edge));
}

// Distance between first entry in the selected gas map and this
// fragment along its lamp ray. Evaluate per-texel depth thickness via 4-tap
// gather so shadow-map depth never interpolates across silhouettes.
float3 tissueLight(float3 p,float distanceCm,constant M4& projection,depth2d<float> map){
    float4 h=projection*float4(p,1);
    if(h.w<=52.f||h.w>=2800.f||any(abs(h.xy)>=h.w))return 0.f;
    const float2 side=float2(map.get_width(),map.get_height());
    const float2 grid=toUV(h)*side-.5f;
    const float2 t=fract(grid);
    const float4 z=map.gather(pointDepth,(floor(grid)+1.f)/side);
    const float4 front=52.f*2800.f/(52.f+2748.f*z);
    const float4 cm=distanceCm*(1.f-front/h.w);
    const float4 safeCm=clamp(cm,0.f,4.5f);
    const float4 valid=select(float4(0.f),smoothstep(float4(0.f),float4(.19f),safeCm),cm<=4.5f);
    const float4 w=float4((1.f-t.x)*t.y,t.x*t.y,t.x*(1.f-t.y),(1.f-t.x)*(1.f-t.y))*valid;
    if(w.x+w.y+w.z+w.w<=0.f)return 0.f;
    return w.x*exp(-float3(.94f,2.6f,4.1f)*safeCm.x)+
           w.y*exp(-float3(.94f,2.6f,4.1f)*safeCm.y)+
           w.z*exp(-float3(.94f,2.6f,4.1f)*safeCm.z)+
           w.w*exp(-float3(.94f,2.6f,4.1f)*safeCm.w);
}
float2 gasShadows(float3 p,constant View& v,constant LocalShadows& maps,
                  depth2d<float> depth,depth2d<float> other,texture2d<ushort> gasMap){
    float2 visibility=0.f;
    if(maps.weights.x>0.f)visibility.x=shade(p,v.sun,depth,gasMap,maps.lampIDs[0],v.light[0].xyz);
    if(maps.weights.y>0.f)visibility.y=shade(p,maps.other,other,gasMap,maps.lampIDs[1],v.light[1].xyz);
    return visibility;
}
// Query the local map first. Avoid the street lookup when the receiver is
// wholly within its high-resolution region. Both sample the same casters.
inline float2 closeShadow(float3 p,constant M4& projection,depth2d<float> map,float weight,bool sun){
    if(weight<=0.f)return 0.f;
    float4 h=projection*float4(p,1.f);
    if(h.w<=0.f||h.z<=0.f||h.z>=h.w)return 0.f;
    float edge=max(abs(h.x),abs(h.y))/h.w;
    if(edge>=.98f)return 0.f;
    float bias=sun?.10f/8400.f:.10f*WindowNearCm/(h.w*h.w);
    return float2(boxVisibility(map,toUV(h),h.z/h.w+bias),weight*(1.f-smoothstep(.72f,.98f,edge)));
}
inline float moonLight(float3 p,float3 n,constant View& v,constant LocalShadows& maps,
                       depth2d<float> map,depth2d<float> nearMap){
    float2 local=closeShadow(p,maps.moon,nearMap,maps.weights.z,true);
    if(local.y>=1.f)return local.x;
    float4 h=v.moon*float4(p+1.2f*n,1);
    float edge=max(abs(h.x),abs(h.y));
    float wide=1.f;
    if(edge<1.f&&h.z>0.f&&h.z<1.f)
        wide=mix(boxVisibility(map,toUV(h),h.z+.000085f),1.f,smoothstep(.84f,1.f,edge));
    return mix(wide,local.x,local.y);
}

float3 distribution(float3 n,float3 l,float3 view,float rough,float3 f0){
    return emitter::point(n,l,view,emitter::ggx(rough),f0);
}

// Preserve the authored colour of each socket, foil insert and bevel.
// Isotropic footprint from the largest eigenvalue of the screen-space
// normal covariance. Add variance to GGX alpha squared before converting
// back to the perceptual roughness used by distribution().
inline float settingWidth(float rough,float3 dx,float3 dy){
    float a=dot(dx,dx),b=dot(dx,dy),c=dot(dy,dy);
    float largest=.5f*(a+c+sqrt(max(0.f,(a-c)*(a-c)+4.f*b*b)));
    float alpha=rough*rough;
    return sqrt(sqrt(alpha*alpha+min(.18f,.115f*largest)));
}
struct SettingFinish {
    float3 pigment,f0,back;
    float conductor,width;
};
inline SettingFinish settingFinish(bool gem,bool comb,float3 dye,float3 dx,float3 dy){
    SettingFinish f;
    if(gem){
        // The tiny pale cap of the ORR2 crystal is foil under glass.
        // It returns the current incident light. It has no emission.
        float window=smoothstep(.28f,.67f,dye.r);
        float3 colour=mix(dye,sqrt(max(dye,.0001f))*float3(.17f,.40f,.36f),window);
        f.pigment=colour*(.65f-.27f*window);
        f.f0=float3(.043f);
        f.back=clamp(sqrt(max(colour,.0001f))*(.44f+.33f*window),.02f,.73f);
        f.conductor=0.f;
        f.width=settingWidth(mix(comb?.172f:.192f,.156f,window),dx,dy);
    }else{
        // Oxidised bed, worn lips and standing beads have separate
        // source colours. Leave the dark seat visible between rings.
        float edge=smoothstep(.08f,.74f,dye.r);
        f.pigment=dye;
        f.f0=mix(dye*.61f,dye*.63f+float3(.35f,.294f,.193f),edge);
        f.back=0.f;
        f.conductor=.76f+.21f*edge;
        f.width=settingWidth(mix(.403f,comb?.204f:.224f,edge),dx,dy);
    }
    return f;
}
inline float3 settingReturn(bool gem,float3 n,float3 l,float3 v,float rough,float3 f0,float3 backing){
    float3 front=distribution(n,l,v,rough,f0);
    if(!gem)return front;
    // Compact two-interface approximation. Through coloured glass the
    // shallow foil's broader lobe loses energy on both crossings. The
    // white surface response remains independent of the tint beneath.
    float nv=saturate(dot(n,v)),nl=saturate(dot(n,l));
    float enter=.957f*(1.f-pow(1.f-nl,5.f));
    float leave=.957f*(1.f-pow(1.f-nv,5.f));
    float path=.5f*(rsqrt(.574f+.426f*nv*nv)+rsqrt(.574f+.426f*nl*nl));
    float3 foil=pow(backing,float3(path));
    return front+enter*leave*distribution(n,l,v,.32f+.42f*rough,foil);
}
// Read the production material on submitted comb and pendant normals in
// the Metal test. The fragment path below uses these same functions.
struct SettingRay {float4 normal,view,light,pigment,dx,dy;};
kernel void readSetting(uint id[[thread_position_in_grid]],const device SettingRay* rays[[buffer(0)]],
                        device float4* readings[[buffer(1)]]){
    SettingRay s=rays[id];
    bool gem=s.normal.w>0.f;
    auto f=settingFinish(gem,s.view.w>0.f,s.pigment.xyz,s.dx.xyz,s.dy.xyz);
    float3 n=unit(s.normal.xyz),l=unit(s.light.xyz),v=unit(s.view.xyz);
    float3 response=settingReturn(gem,n,l,v,f.width,f.f0,f.back)*saturate(dot(n,l));
    readings[id]=float4(response*s.light.w,f.width);
}

// Matched to Art/nell_skin_optics.py. Specular already integrates the
// coat. The narrow peak and broad shoulder share one normal reflectance.
float3 threadReturn(float3 n,float3 l,float3 v,float r,float3 f0,float4 warp);
float3 skinReflection(float3 n,float3 l,float3 view,float rough,float3 f0,float scatter,float4 axis){
    float narrow=mix(1.f,.54f,saturate((scatter-.10f)*10.f));
    // Reuse the existing equal-area elliptical GGX kernel on the dry
    // cuticle only. Orthogonal tangent widths have a constant product.
    if(axis.w>0.f){
        axis.xyz=unit(axis.xyz-n*dot(n,axis.xyz));
        float3 top=threadReturn(n,l,view,rough*narrow,f0,axis);
        return mix(distribution(n,l,view,rough,f0),top,.24f);
    }
    return mix(distribution(n,l,view,rough,f0),distribution(n,l,view,rough*narrow,f0),.24f);
}
// Transform the painted slopes with the inverse surface differential.
// For a rigid surface this is the identity. A compressed furrow steepens
// across its width but retains the relief running along its length.
inline float3 tissueRelief(float3 p,float3 rest,float3 n,float3 detail){
    float3 x=dfdx(p),y=dfdy(p),a=dfdx(rest),b=dfdy(rest);
    float3 U=cross(y,n),W=cross(n,x);
    float d=dot(U,x);
    float inverse=d/(d*d+1.e-15f);
    float3 slope=detail-n*dot(n,detail);
    float3 origin=(a*dot(U,slope)+b*dot(W,slope))*inverse;
    float3 pushed=(U*dot(a,origin)+W*dot(b,origin))*inverse;
    float area=length(cross(x,y));
    float support=smoothstep(.14f,.61f,abs(d)/max(area,1.e-10f));
    float3 shift=pushed-slope;
    return unit(detail+shift*(.5f*support*min(1.f,.13f/max(1.e-6f,length(shift)))));
}
// Wrap diffuse irradiance through the shallow tissue only. The squared
// denominator normalises each band over a sphere of incident directions.
inline float3 tissueCosine(float nl,float scatter){
    const float3 radius=float3(.48f,.21f,.10f);
    float3 width=1.f+radius;
    float3 integrated=max(0.f,nl+radius)/(width*width);
    return mix(float3(saturate(nl)),integrated,saturate(scatter));
}
// Real upper and lower lid skin, lashes and the protected orbit retain
// their original pigment, optical coefficients and fold response. Positions
// are in the fitted NP01 frame, in cm. Fade the boundary across the malar.
// The first input is the same Rest influence used to blend the two charts.
inline float frontSkin(float rest,float3 cm,float lid){
    float2 delta=float2(abs(cm.y),cm.z)-float2(3.13f,155.30f);
    float2 orbit=delta/float2(1.97f,1.11f);
    float clear=smoothstep(.95f,2.24f,dot(orbit,orbit));
    return rest*clear*(1.f-smoothstep(.01f,.21f,lid));
}

// A skin pore is a converging pair of normals on the same chart.
// Transform their divergence back into Rest coordinates, including the
// orientation of mirrored charts. A collapsed or distant chart is flat.
inline float poreRelief(float2 uv,float2 slope){
    float2 dx=2048.f*dfdx(uv),dy=2048.f*dfdy(uv);
    float2 u=dfdx(slope),v=dfdy(slope);
    float det=dx.x*dy.y-dx.y*dy.x;
    float span=max(dot(dx,dx),dot(dy,dy));
    float trace=u.x*dy.y-v.x*dx.y+v.y*dx.x-u.y*dy.x;
    float convergence=-trace*det/(det*det+.009f*span*span+1.e-9f);
    return clamp(convergence,-.22f,.22f)*(1.f-smoothstep(1.44f,12.25f,span));
}

// Pigment below the specular interface. The broad vascular tint stays in
// WindowTone. Preserve the high frequency pigment on each ridge, remove
// part of the correlated RGB carrier at 0.3 to 3 mm and retain both the
// face-scale tone and the warm scatter field. A brow hair is never skin.
inline float3 basalSkin(float3 skin,float3 medium,float3 wide,float flush,float sockets){
    float3 granules=skin-medium;
    float3 mid=medium-wide;
    float neutral=clamp(mid.g,-.048f,.048f);
    float3 carrier=neutral*float3(1.30f,1.f,.894f);
    float3 foundation=skin-.71f*carrier+.18f*granules;
    float vascular=saturate(flush+.29f*sockets);
    float3 tint=mix(float3(1.175f,1.112f,.969f),float3(1.152f,1.056f,.927f),vascular);
    return max(float3(.001f),foundation*tint);
}

// The two authored maps share each site's original outline. The wider
// sample contributes a local stain in a group, but does not grow new
// freckles or cut pores out of the diffuse light. Thickness is in
// relative optical density and decreases at the edge of a pale mark.
inline float stainCoverage(float mark,float broad,float group){
    float density=smoothstep(.006f,.117f,group);
    float thickness=.81f*mark+.16f*broad+.03f*group;
    float pooled=mix(.91f,1.27f,density);
    return min(.67f,thickness*pooled);
}

// Two fixed bands on the original Rest projection. The warp is the
// quarter turn of the deformed chart's U tangent as in NellTextile.ush.
float fabricThread(float2 p){
    float f=max(length(dfdx(p)),length(dfdy(p))),h=0.f;
    for(int k=0;k<2;k++){
        float2 cell=floor(p),s=fract(p);
        s=s*s*(3.f-2.f*s);
        float4 r=fract((dot(cell,float2(1,157))+float4(0,1,157,158))*.1031f);
        r*=r+33.33f;
        float2 row=mix(fract(2.f*r.xz*r.xz),fract(2.f*r.yw*r.yw),s.x);
        h+=(mix(row.x,row.y,s.y)-.5f)*(k==0?.685f:.315f)*(1.f-smoothstep(.34f,.95f,f));
        p=2.f*p+float2(5.8,3.4);
        f*=2.f;
    }
    return h;
}
// Unit mean-square slope in the cut chart. A cross-section stays fixed
// to its yarn as the underlying panel is bent or stretched. A complete
// footprint keeps the second moment after the mean normal has vanished.
struct WeaveSample {
    float2 slope,normalized;
    float spanCm,exposed,variance,second,resolved,profile;
};
inline WeaveSample sampleWeave(texture2d<float> field,float2 uv,bool wool,bool silk,float lace,float gain){
    const auto cut=orra::graph::WeaveProfile::evaluate({wool?1.f:0.f,silk?1.f:0.f,lace});
    const float2 count=wool?float2(48,32):silk?float2(80,40):lace>.5f?float2(40,24):float2(48,24);
    const float2 repeat=float2(cut.endsPerCm,cut.picksPerCm)*(cut.spanCm/count);
    const float2 dx=dfdx(uv)*repeat,dy=dfdy(uv)*repeat;
    const float footprint=960.f*sqrt(max(dot(dx,dx),dot(dy,dy)));
    const float seen=1.f-smoothstep(10.f,24.f,footprint);
    const float2 quadrant=float2(silk||lace>.5f?1.f:0.f,wool||silk?0.f:1.f);
    constexpr float zero=128.f/255.f;
    float4 mean=float4(zero,zero,zero,1.f/16.f);
    if(seen>0.f){
        // dy/dx above are unwrapped. Mips 0..4 use exact periodic guard
        // bands, including their bilinear margin at the four corners.
        const float2 site=(quadrant*1024.f+32.f+960.f*fract(uv*repeat))*(1.f/2048.f);
        const float mip=log2(clamp(footprint,1.f,16.f));
        mean=mix(mean,field.sample(chart,site,level(mip)),seen);
    }
    const float2 rg=8.f*(mean.rg-zero);
    const float rms=gain*cut.slopeRms;
    const float spread=max(0.f,16.f*mean.a-dot(rg,rg))*rms*rms;
    return {rg*rms,rg,cut.spanCm,2.f*(mean.b-zero),spread,mean.a,seen,
            .125f+.25f*quadrant.x+.5f*quadrant.y};
}
// Add the metric yarn slope to the existing height derivative once.
// Use the deformed Jacobian for all terms, preserving the same bound.
inline float3 clothGradient(float3 p,float3 n,float2 uv,float heightCm,float seamCm,WeaveSample t){
    const float3 dx=dfdx(p),dy=dfdy(p);
    const float3 r=cross(dy,n),s=cross(n,dx);
    const float det=dot(dx,r);
    float2 h=float2(dfdx(heightCm),dfdy(heightCm));
    // Filter each directional seam slope by the physical footprint of
    // that pixel. A foreshortened axis needn't erase the resolved one.
    float2 area=float2(dot(dx,dx),dot(dy,dy));
    h+=float2(dfdx(seamCm),dfdy(seamCm))*(.0324f/(.0324f+area));
    h+=t.spanCm*float2(dot(t.slope,dfdx(uv)),dot(t.slope,dfdy(uv)));
    const float3 g=(r*h.x+s*h.y)*(det/(det*det+1.e-14f));
    return g*min(1.f,.24f/max(.00001f,length(g)));
}
// Integrate the same elliptical distribution over the broad source.
// Project the two roughness axes into the view meridian. The encoded
// warp is an unoriented line through the surface, so either sign agrees.
inline float3 wovenSkyReturn(float3 n,float3 v,float nv,float rough,float3 f0,float4 warp){
    float along=dot(v,warp.xyz),across=dot(v,cross(n,warp.xyz));
    float axis=.9f*warp.w,alpha=rough*rough;
    float projected=alpha*sqrt(max(.0f,1.f+axis*(along*along/(1.f-axis)-across*across)));
    const auto response=orra::graph::ThreadEnergy::evaluate({nv,alpha,projected});
    return mix(float3(response.zeroFresnel),float3(response.unitFresnel),f0);
}
float3 threadReturn(float3 n,float3 l,float3 v,float r,float3 f0,float4 warp){
    float3 h=unit(v+l);
    float nV=max(.04f,dot(n,v)),nL=max(.002f,dot(n,l));
    float a=max(.022f,r*r),aspect=sqrt(1.f-.9f*warp.w);
    float3 x=warp.xyz,y=cross(n,x);
    float3 axes=float3(dot(h,x)*aspect/a,dot(h,y)/(a*aspect),saturate(dot(n,h)));
    float d=dot(axes,axes);
    float g=1.f/(mix(nL,1.f,.5f*a)*mix(nV,1.f,.5f*a));
    return (.07957747f*g/max(1.e-6f,d*d*a*a))*mix(f0,float3(1),pow(1.f-saturate(dot(v,h)),5.f));
}
float3 localNormal(float3 p,float3 n,float2 uv,float3 m,float scale){
    float3 a=dfdx(p),b=dfdy(p);
    float2 u=dfdx(uv),w=dfdy(uv);
    float s=sign(u.x*w.y-w.x*u.y);
    float3 x=unit(a*w.y-b*u.y)*s,y=unit(b*u.x-a*w.x)*s;
    return unit(n+scale*(x*m.x+y*m.y));
}
// Reconstruct the height gradient in centimetres in the current surface
// tangent plane. Keep detail attached to the bind chart while the head turns.
float3 sideGradient(float3 p,float3 n,float ridge){
    float3 dx=dfdx(p),dy=dfdy(p);
    float3 r=cross(dy,n),s=cross(n,dx);
    float det=dot(dx,r);
    float3 slope=(r*dfdx(ridge)+s*dfdy(ridge))*.013965f;
    slope*=det/(det*det+1.e-14f);
    return slope*min(1.f,.24f/max(.00001f,length(slope)));
}
// Dry cutaneous relief lives in millimetres in the same fitted bind frame
// as the anatomical side fields. Three oblique projections let the grain
// turn into concave folds and continue under the jaw without UV poles.
// Only signed material residuals repeat. Region masks stay on the body.
struct CutaneousDetail {
    float3 normalOffset;
    float grain, melanin, region;
};
inline CutaneousDetail skinGrain(texture2d<float> atlas, float3 mm, float3 normal,
                                 float3 world, float3 n) {
    constexpr sampler sampleGrain(coord::normalized,address::repeat,filter::linear,
                                  mip_filter::linear,max_anisotropy(16));
    constexpr float3 u = float3(.8f,-.6f,0.f);
    constexpr float3 v = float3(.519615242f,.692820323f,.5f);
    constexpr float3 w = float3(-.3f,-.4f,.866025404f);
    float3 uvw = float3(dot(u,mm),dot(v,mm),dot(w,mm))*(1.f/180.f);
    float3 a = float3(dot(u,normal),dot(v,normal),dot(w,normal));
    a *= a;
    a *= a;
    a /= max(1.e-7f,a.x+a.y+a.z);
    const float4 bias = float4(128.f/255.f,128.f/255.f,128.f/255.f,0.f);
    float4 yz = atlas.sample(sampleGrain,uvw.yz+float2(.18f,.32f))-bias;
    float4 zx = atlas.sample(sampleGrain,uvw.zx+float2(.59f,.91f))-bias;
    float4 xy = atlas.sample(sampleGrain,uvw.xy+float2(.73f,.27f))-bias;
    // Keep high-frequency contrast through an oblique blend but let
    // individual pigment deposits thin instead of duplicating their mass.
    float restore = rsqrt(max(.3333f,dot(a,a)));
    float3 projected = float3(a.y*zx.g+a.z*xy.r, a.z*xy.g+a.x*yz.r, a.x*yz.g+a.y*zx.r);
    float3 restSlope = (u*projected.x+v*projected.y+w*projected.z)*(restore*(255.f/384.f));
    float3 X = dfdx(world), Y = dfdy(world);
    float3 P = cross(Y,n), Q = cross(n,X);
    float det = dot(P,X);
    float3 offset = P*dot(dfdx(mm),restSlope) + Q*dot(dfdy(mm),restSlope);
    offset *= .1f*det/(det*det+1.e-14f);
    offset *= min(1.f,.235f*rsqrt(max(1.e-9f,dot(offset,offset))));
    float2 material = yz.ba*a.x + zx.ba*a.y + xy.ba*a.z;
    material.y *= mix(1.f, restore, .58f);
    // At 180 mm per tile the sixth mip spans 5.625 mm per cell.
    // Average the blue pigment carrier independently of fine freckle coverage.
    float3 carrier = float3(atlas.sample(sampleGrain,uvw.yz+float2(.18f,.32f),level(6.f)).b,
                            atlas.sample(sampleGrain,uvw.zx+float2(.59f,.91f),level(6.f)).b,
                            atlas.sample(sampleGrain,uvw.xy+float2(.73f,.27f),level(6.f)).b);
    float region = smoothstep(-.031f,.032f,(dot(carrier,a)-bias.b)*restore);
    return {offset, material.x * (restore*(255.f/1440.f)), material.y, region};
}

// Four scales of anchored relief on the procession. The cell edge is
// the distance to a bisector, not an outline painted around each seed.
// One warp splits into dry glaze, outer skin and exposed fascia.
float2 workshopSeed(float2 i){
    uint2 u=as_type<uint2>(int2(i));
    u=u.x*uint2(254928713u,198491317u)+u.y*uint2(26334457u,6542989u);
    u=(u^(u>>16u))*uint2(2246822519u,3266489917u);
    return float2(u^(u>>13u))*(1.f/4294967296.f);
}
float2 workshopField(float2 xy){
    float2 cell=floor(xy), f=fract(xy);
    f=f*f*(3.f-2.f*f);
    return mix(mix(workshopSeed(cell),workshopSeed(cell+float2(1,0)),f.x),
               mix(workshopSeed(cell+float2(0,1)),workshopSeed(cell+1.f),f.x),f.y)-.5f;
}
// Small adhered lenses on a moving, porous receiver. All lengths in
// centimetres, normals in the posed world. Occupancy comes from the
// simulation. This local appearance model does not advance the exposure.
namespace mantle {
struct Cap {
    float3 slope;
    float cover,edge,focus,change;
};
struct Film {
    float3 n;
    float area,rough,cap,rim,focus,change;
};
inline Cap bead(float3 q,float3 down,float pitch,float cell,float contact,float elongation) {
    // Hash the undeformed material volume. Keep the entire support within
    // the cell so no adjacent triangle needs the same tangent convention.
    float3 chart=q/cell;
    uint3 k=as_type<uint3>(int3(floor(chart)));
    uint h=k.x*2246822519u+k.y*3266489917u+k.z*668265263u;
    uint3 u=(h^(h>>16))*uint3(1597334677u,374761393u,277803737u);
    float3 x=float3(u^(u>>13))*(1.f/4294967296.f);
    float turn=fract(dot(x,float3(4.157f,19.631f,7.239f)));
    float radius=(.105f+.125f*turn)*sqrt(saturate(contact));
    // Limit the downhill stretch to the space left at this location.
    float3 centre=.32f+.36f*x;
    float3 v=fract(chart)-centre;
    float square=max(1.e-6f,radius*radius);
    float a=dot(v,down);
    float reduction=1.f-1.f/(1.f+elongation);
    float3 grad=v-reduction*a*down;
    // The edge uphill recedes as the leading tip spreads. The first
    // derivative is continuous through the equator. Bound the shift
    // inside the seeded footprint even at full saturation.
    float local=a/max(radius,.0001f);
    float d=dot(v,grad)/square*(1.f+.19f*saturate(-local)*saturate(-local));
    float size=max(.00001f,cell*radius);
    float aa=clamp(pitch/size,.074f,1.5f);
    float fade=1.f-smoothstep(.74f,2.13f,aa*1.43f);
    float support=fade*(1.f-smoothstep(1.f-aa,1.f+aa,d));
    // Shallow spherical segment. Its central slope vanishes, the
    // highlight and the darker contact line occupy different locations.
    float curb=smoothstep(.58f,1.08f,d);
    float3 slope=grad*(.87f*support*radius/square)*rsqrt(max(.45f,1.f-.49f*d));
    return {slope,support,support*curb,0.f,0.f};
}
// Relative area of an incident pencil of light through a thin cap.
// This is an axial approximation. A stripe has one curved direction,
// a bead has two. Both maps meet the clear surface with unit slope.
// r_in = r * [1 + a*(1-r²)²], radii measured in contact radii.
// Differentiation gives the radial and circumferential stretches below.
// Each integral on the complete footprint is one, including the rim.
inline float convergence(float core,float roundness,float footprint){
    float slope=mix(.38f,1.14f,roundness);
    float depth=1.f-rsqrt(1.f+slope*slope/.45f);
    float bend=depth*(1.f-1.f/1.333f);
    float a=(bend/(1.f-bend))*(1.f-smoothstep(.125f,.83f,footprint));
    float radial=1.f+a*core*(5.f*core-4.f);
    float hoop=1.f+a*core*core;
    // On the shoulder of a bead use the same power in the radial
    // measure and its Jacobian. This also preserves each blended cross-section.
    float transverse=roundness==0.f?1.f:roundness==1.f?hoop:pow(hoop,roundness);
    return radial*transverse-1.f;
}
// Resolve a sparse swept film in the object's material space. The leading
// cap is rounder than the wet path it leaves. Coverage is a union: folded
// or coincident portions cannot add more than one water interface.
// A skin sample and the air interface above it can have different
// correspondences. Compare the leading caps at this material site across
// actual submissions. Preserve the accepted skin history on the quiet path.
inline float4 front(float4 head,float3 q,float pitch){
    if(head.w<=0.f)return 0.f;
    float3 d=(q-head.xyz)/head.w;
    float square=dot(d,d);
    if(square>=4.f)return 0.f;
    float aa=clamp(pitch/head.w,.032f,1.49f);
    float fill=(1.f-smoothstep(.81f,1.45f,aa))*(1.f-smoothstep(.93f-aa,.99f+aa,square));
    return float4(fill*d,fill);
}
// Saturated footprints can tie. Choose by distance and then local
// direction so reordering an identical set cannot invalidate history.
inline bool nearerFront(float4 a,float4 b) {
    if(a.w!=b.w)return a.w>b.w;
    if(a.w==0.f)return false;
    float x=dot(a.xyz,a.xyz),y=dot(b.xyz,b.xyz);
    if(x!=y)return x<y;
    if(a.x!=b.x)return a.x<b.x;
    return a.y!=b.y?a.y<b.y:a.z<b.z;
}
inline Cap stream(constant FilmTracks& tracks,float3 q,float pitch) {
    Cap result={};
    float2 tile=(q.yz-float2(-8.f,144.f))*.5f;
    if(any(tile<0.f)||tile.x>=FilmColumns||tile.y>=FilmRows)return result;
    uint mask=tracks.cells[uint(tile.y)*FilmColumns+uint(tile.x)];
    float4 first=0.f,last=0.f,chosen=0.f;
    while(mask){
        uint slot=ctz(mask);
        mask&=mask-1u;
        constant FilmLine& line=tracks.lines[slot];
        float4 previous=line.points[0];
        // The packet is packed afresh, so slots do not identify heads.
        // Both fields are unions. Compare the nearest visible cap, even
        // when a different drop is first on the next submission.
        float4 prior=front(tracks.prior[slot],q,pitch);
        float4 now=front(previous,q,pitch);
        if(nearerFront(prior,first))first=prior;
        if(nearerFront(now,last))last=now;
        for(uint k=0;k<FilmSamples;++k){
            float4 point=line.points[k];
            if(point.w<=0.f)break;
            float3 end=point.xyz-previous.xyz;
            float3 to=q-previous.xyz;
            float t=saturate(dot(end,to)/max(1.e-8f,dot(end,end)));
            float3 d=to-end*t;
            float r=mix(previous.w,point.w,t);
            previous=point;
            float r2=r*r;
            if(dot(d,d)>=4.f*r2)continue;
            float aa=clamp(pitch/r,.032f,1.49f);
            float u=dot(d,d)/max(r2,1.e-8f);
            float bead=(k==0?1.f:k==1?1.f-t:0.f);
            float support=(1.f-smoothstep(.81f,1.45f,aa))*(1.f-smoothstep(.93f-aa,.99f+aa,u));
            float core=saturate(1.f-u);
            float share=support*(.46f+.32f*bead+.22f*core);
            if(share>result.cover||(share==result.cover&&share>0.f&&nearerFront(float4(d/r,bead),chosen))){
                chosen=float4(d/r,bead);
                result.slope=d*(share*(.38f+.76f*bead)/r)*rsqrt(max(.40f,1.f-.55f*u));
                result.cover=share;
                result.edge=share*smoothstep(.46f,.98f,u);
                result.focus=convergence(core,bead,aa);
            }
        }
    }
    float4 difference=last-first;
    result.change=max(abs(difference.w),length(difference.xyz));
    return result;
}
inline Film resolve(float3 q,float3 p,float3 geometric,float3 n,float4 load,
                    float retention,float uptake,float sealed,float smoothness,float scale,
                    constant FilmTracks& tracks,bool onSkin){
    Film water={};
    water.n=n;
    const float3 dx=dfdx(p),dy=dfdy(p),rx=dfdx(q),ry=dfdy(q);
    const float pitch=max(length(rx),length(ry));
    const float3 r=cross(dy,geometric),s=cross(geometric,dx);
    const float det=dot(dx,r);
    const float reciprocal=det/(det*det+1.e-13f);
    // Pull world gravity back onto the present material patch. It
    // compresses to zero over level skin, preserving circular beads.
    float3 gravity=-(rx*r.z+ry*s.z)*reciprocal;
    gravity*=rsqrt(max(1.f,dot(gravity,gravity)));
    float wet=saturate(load.x);
    float fresh=saturate(load.z);
    float roughness=1.f-smoothness;
    // Correlated coarse and fine field. Never seed in world or screen space.
    float3 site=q/scale+float3(7.418f,-17.36f,4.33f);
    float2 drift=workshopField(site.xy+.538f*site.zx+.391f*site.yz);
    float2 fine=workshopField((site.yz+.637f*site.xy-.451f*site.zx)*4.01f+.59f*drift);
    float breakup=drift.x+.58f*fine.y*(1.f-smoothstep(.08f,.27f,pitch/scale));
    float pit=saturate(retention*(1.f+.33f*drift.y)+.26f*sealed);
    // First wet the hollows. A cloth surface must fill the yarn before
    // it can support a connected highlight. Metal has no absorbed share.
    float exposed=smoothstep(-.58f,.69f,geometric.z);
    float loadLoss=saturate(.38f*load.w+.36f*load.y);
    float available=wet*saturate(.35f+.46f*exposed+.62f*pit)*(1.f-loadLoss);
    float held=mix(uptake,wet,sealed);
    float collect=available*(.21f+.79f*held)*(.73f+.27f*fresh);
    float cover=collect*smoothstep(-.18f,.29f,breakup+.7f*collect-.22f);
    // The valleys between fine facial creases hold a broken film. Preserve
    // the separate cap and run coverage when the broad patch breaks up.
    if(onSkin)cover*=.676f;
    float size=available*(.21f+.79f*fresh)*(.4f+.6f*smoothness);
    float cling=saturate(1.38f*size*mix(.58f,1.f,held));
    Cap lens=bead(site,gravity,pitch/scale,.691f,cling,.64f);
    Cap pin=bead(site.zxy+float3(4.96f,-5.67f,12.68f),gravity.zxy,pitch/scale,.337f,cling,.23f);
    float beadShare=1.f-(1.f-lens.cover)*(1.f-pin.cover);
    float3 gradient=lens.slope+(1.f-lens.cover)*pin.slope.yzx;
    Cap line={};
    if(onSkin)line=stream(tracks,q,pitch);
    // Trail slopes are already weighted by coverage.
    gradient=gradient*(1.f-line.cover)+line.slope;
    beadShare+=line.cover*(1.f-beadShare);
    float3 offset=(r*dot(gradient,rx)+s*dot(gradient,ry))*reciprocal;
    offset*=rsqrt(max(1.f,dot(offset,offset)*.46f));
    float3 level=unit(mix(n,geometric,.46f*cover+.41f*beadShare));
    water.n=unit(level+offset);
    water.cap=beadShare;
    water.focus=line.focus;
    water.change=line.change;
    water.rim=max(line.edge,max(lens.edge,pin.edge*(1.f-lens.cover)));
    water.area=saturate(cover+beadShare*(1.f-cover));
    water.rough=mix(.207f+.16f*roughness,.161f+.061f*roughness,beadShare);
    // Transfer unresolved slope variance into width, preventing a bright
    // one-pixel spark on an otherwise distant moving surface.
    float3 nx=dfdx(water.n),ny=dfdy(water.n);
    float weight=onSkin?mix(.024f,1.f/12.f,beadShare):.024f;
    float footprint=min(.034f,(dot(nx,nx)+dot(ny,ny))*weight);
    water.rough=sqrt(sqrt(pow(water.rough,4.f)+footprint));
    return water;
}
// Water bridges the narrow furrows on a fleshy lip. There is already a
// fitted mucosal film at the seam. Count only the newly covered fraction
// of the air interface here. Keep the tissue relief where it is resolvable.
inline Film vermilion(float3 geometric,float3 tissue,float amount,float margin,
                      float furrow,float matte) {
    Film f={};
    float hold=saturate(.55f+.27f*furrow+.52f*(.5f-matte));
    float patch=smoothstep(.12f,.78f,hold+.32f*amount);
    f.area=saturate(amount*(.32f+.68f*patch)*(1.f-.90f*margin));
    f.n=unit(mix(tissue,geometric,.12f+.30f*f.area));
    // A thin layer still follows the tissue creases beneath it.
    float width=mix(.219f,.180f,saturate(.26f*hold+.9f*amount));
    float3 dx=dfdx(f.n),dy=dfdy(f.n);
    float variance=min(.027f,(dot(dx,dx)+dot(dy,dy))*(1.f/12.f));
    f.rough=sqrt(sqrt(pow(width,4.f)+variance));
    return f;
}
inline float3 source(Film f,float3 L,float3 V,float aperture) {
    if(f.area<=0.f)return float3(0.f);
    float nl=dot(f.n,L),nv=dot(f.n,V);
    if(nv<=0.f||emitter::hidden(nl,aperture))return float3(0.f);
    // Relative index 1.333 at an air / water interface. Project the
    // source onto the cap, not onto the diffuse substrate underneath.
    auto incidence=emitter::project(f.n,L,V,nv,nl,aperture);
    float3 spec=emitter::direct(incidence,emitter::ggx(f.rough),float3(.02037f));
    return M_PI_F*f.area*spec;
}
}

float shellLine(float2 xy){
    float2 base=floor(xy), local=xy-base;
    float2 p=0.f,q=0.f;
    float a=9.f,b=9.f;
    for(int j=-1;j<2;j++) for(int i=-1;i<2;i++){
        float2 c=float2(i,j);
        float2 offset=c+.18f+.64f*workshopSeed(c+base)-local;
        float r=dot(offset,offset);
        if(r<a){b=a;q=p;a=r;p=offset;}
        else if(r<b){b=r;q=offset;}
    }
    return .5f*(b-a)/max(.22f,distance(q,p));
}
// A skin surface needs three scales in the same light. The connected
// structure and expression are vertices. Here the two sides of a crease
// get different responses: dry torn epidermis vs. the exposed bed. The
// last layer breaks up a broad highlight into small interrupted deposits.
// All distance inputs are in cm in the actor's rest frame.
// The same rest-space texel must remain on a knuckle as it flexes.
// Use each orthographic patch where its projected area is largest.
// Derivatives are explicit so selecting a face never changes the mip
// level taken by its neighbours. Tile sizes below are physical cm.
float3 restMaterial(texture2d<float> field,float3 p,float3 normal,float cm,float3 offset){
    float3 t=p/cm+offset;
    float3 dx=dfdx(t),dy=dfdy(t);
    float3 a=normal*normal;
    float3 w=a*a*a;
    w*=1.f/max(.000002f,w.x+w.y+w.z);
    // Magnify a fraction of a mip to retain short interrupted folds
    // through the camera reconstruction. No animated noise or dither.
    dx*=.86f;dy*=.86f;
    float3 r=field.sample(tile,t.yz,gradient2d(dx.yz,dy.yz)).rgb*w.x;
    r+=field.sample(tile,t.xz,gradient2d(dx.xz,dy.xz)).rgb*w.y;
    r+=field.sample(tile,t.xy,gradient2d(dx.xy,dy.xy)).rgb*w.z;
    return r;
}
void brokenCoat(float3 p,float3 sample,int mat,float3 baseN,thread float3& albedo,
              thread float& rough,thread float3& n,thread float& metal){
    float worn=sample.b;
    float dark=saturate(sample.g*1.42f-.351f);
    float oxidation=mat==33?dark*.65f:0.f;
    float amount=mat==38?1.f:.67f;
    float3 strata=mix(float3(1.02f,.97f,.935f),float3(.65f,.54f,.42f),dark);
    albedo*=strata*(1.128f+.65f*(sample.r-.54f)-.306f*worn*amount);
    albedo=mix(albedo,float3(.028f,.065f,.061f),oxidation*oxidation);
    rough=clamp(rough+.125f*dark+.21f*worn-.071f*sample.r,.158f,.92f);
    metal*=1.f-oxidation*.76f;
    n=unit(n-sideGradient(p,baseN,(sample.r-1.15f*worn)*4.16f*amount));
}
FinishLight damagedSurface(float3 p,float3 q,float2 st,float footprint,int mat,bool hand,
                           float3 skin,float3 stain,float3 fibres,thread float3& base,thread float& rough,
                           thread float3& normal,thread float& scatter){
    // Two oblique projections in undeformed centimetres prevent the
    // pigment and the surface relief stretching along the same axis.
    float2 along=float2(q.z+.319f*q.x,.816f*q.y-.469f*q.x+.138f*q.z);
    float2 body=workshopField(st*.054f+along*.029f);
    // Break up the low-frequency projection with independent rest-plane
    // fields. Their blend weights are evaluated in bind space.
    body=.44f*body+.56f*(stain.rb-float2(.41f,.48f));
    float2 warp=st+3.62f*body+1.2f*workshopField(along*.179f);
    float2 bed=.43f*workshopField(warp*.269f)+.85f*(skin.gr-.5f);
    float2 grainUV=st+bed*.221f+body*.877f;
    float2 deposits=.53f*workshopField(grainUV*1.23f+along*.33f)+.89f*(skin.rb-float2(.5f,.84f));
    float2 pores=.29f*workshopField(grainUV*3.49f+along.yx*1.17f)+1.31f*(skin.rg-.5f);
    float2 flecks=workshopField((along-.14f*bed)*7.1f);
    float micro=1.f-smoothstep(.069f,.278f,footprint);
    float middle=1.f-smoothstep(.24f,.93f,footprint);
    float small=1.f-smoothstep(.072f,.31f,footprint);
    flecks*=micro;
    pores*=small;
    deposits*=middle;
    float vessel=bed.x+.38f*body.y+.059f*deposits.y;
    float w=clamp(.55f*fwidth(vessel),.005f,.135f);
    float capillary=(hand?.5f:1.f)*(1.f-smoothstep(.013f-w,.027f+w,abs(vessel)))*
                      smoothstep(-.13f,.126f,-body.x+.15f*deposits.x)*middle;
    float seep=smoothstep(.20f,.593f,body.y+.46f*bed.y+.81f*deposits.y+.37f*pores.x);
    float dry=smoothstep(-.053f,.312f,bed.y-.66f*body.x+deposits.x*.301f);
    float pock=smoothstep(.19f,.45f,.9f*pores.y+deposits.x*.38f+.52f*flecks.y)*small;
    float pepper=smoothstep(.223f,.43f,pores.x*.714f+flecks.x+.327f*deposits.x)*small;
    float thin=mat==40?1.f:0.f;
    float tensile=length(dfdx(q))+length(dfdy(q));
    float projected=length(dfdx(p))+length(dfdy(p));
    float compressed=saturate(3.7f*(tensile-projected)/max(.07f,tensile));
    // A recessed broken branch of the dermal field. Follow the
    // connected pore edges only under compression. A periodic wave here
    // used to carry one row of grooves from ear to ear across the nose.
    float split=smoothstep(.17f,.74f,1.f-skin.b+.33f*deposits.x);
    float valley=split*(.142f+.27f*dry+.68f*compressed)*small;
    float marl=.71f*deposits.y+.65f*pores.x+.52f*flecks.y;
    float grime=smoothstep(.037f,.62f,body.x+.46f*bed.y+marl+.2f*valley);
    float frost=smoothstep(.121f,.54f,-.5f*body.x-.43f*bed.y+.79f*marl);
    float ash=.37f*dry+.19f*frost;
    float thinLayer=1.f-.74f*thin;
    float bloom=smoothstep(.42f,.735f,stain.r+.09f*body.y);
    float edge=stain.g*(.74f+.19f*dry)*thinLayer*(hand?.53f:1.f);
    float pocket=saturate(1.f-skin.b+.15f*(.52f-skin.r));
    float peeled=saturate((fibres.g-.412f)*1.84f);
    float ridge=.78f*(fibres.b-.5f)+.42f*(fibres.r-.52f);
    float film=smoothstep(.24f,.74f,skin.g);
    float oil=saturate(.14f+.87f*seep-.68f*dry-.59f*pock+.18f*body.y+.43f*marl);
    float shine=mix(oil*film,saturate(.715f+.42f*bed.x+.31f*deposits.x-.51f*pock+.366f*ridge-.28f*peeled),thin);
    // Keep the value structure of the sculpt. Subsurface bruising shifts
    // hue and the centres of tiny pits stay dry even on a shiny cheek.
    float luma=dot(base,float3(.23f,.66f,.11f));
    base=mix(base,float3(luma),.137f+.18f*ash+.165f*float(hand));
    base*=max(.41f,1.f+.121f*bed.y+.179f*marl+.236f*(skin.r-.5f)-.16f*pock-.32f*pepper-
                           .187f*valley-.216f*grime+.148f*frost);
    base*=mix(float3(1.04f,1.012f,.97f),float3(.734f,.81f,.944f),smoothstep(-.12f,.48f,body.x+.37f*bed.x));
    base*=1.f-capillary*float3(.37f,.46f,.19f)-seep*float3(.109f,.27f,.194f);
    base+=luma*frost*dry*float3(.119f,.117f,.091f);
    // Bruises are transparent under intact dry skin. Tiny vessels
    // branch into the perimeter of the dark patch, and fresh edges
    // catch light. Do not key a single gloss value off red pigment.
    float3 diffuseTint=mix(float3(1.098f,1.077f,1.018f),float3(.812f,.668f,.762f),bloom);
    base*=mix(diffuseTint,float3(.941f,.802f,.788f),thin);
    base*=1.f-float3(.284f,.496f,.256f)*edge;
    base*=.892f+.30f*stain.b-.531f*pocket+.134f*film+.085f*thin*peeled+.43f*thin*ridge;
    base+=luma*float3(.154f,.046f,.033f)*seep*stain.g;
    scatter=mix(.218f,.172f,thin)*saturate(1.f-.38f*dry-.29f*grime+.16f*seep);
    float height=.49f*deposits.y+.58f*pores.x+.22f*flecks.y-.59f*pock+.39f*frost-
                 .77f*valley+.15f*capillary-.13f*pepper;
    float relief=height*(.91f-.51f*thin)+(skin.r-.49f)*3.27f*thinLayer-
                 1.08f*pocket*thinLayer+.42f*edge+thin*(1.69f*ridge-.78f*peeled);
    normal=unit(normal-sideGradient(p,normal,relief*(hand?2.8f:1.84f)));
    rough=clamp(mix(.493f,.363f,thin)+.62f*(rough-.462f)+.162f*dry-.146f*shine+
                .143f*grime+.141f*pores.x+.105f*deposits.y+.12f*pock+.056f*(1.f-middle),.206f,.898f);
    float access=saturate(1.f-.46f*pock-.35f*valley-.22f*pepper);
    return FinishLight{mix(.0221f,.034f,thin)*access,shine*.49f*access,
                       mix(.271f,.157f,thin)+.037f*marl+.074f*(1.f-small),access};
}
float3 wetReturn(FinishLight f,float3 n,float3 L,float3 V){
    float3 glare=distribution(n,L,V,f.width,float3(.025f));
    return f.coat*min(glare,3.78f);
}


void creatureSurface(float3 p,float3 bind,float2 st,float footprint,int mat,
                     thread float3& albedo,thread float& rough,thread float3& n,thread float& scatter){
    // Rotate the two smaller charts so that a plane edge-on to the
    // broad pigmentation still has pitting across its full width.
    float2 uv=st+float2(.11f*bind.z,-.16f*bind.y);
    float2 large=workshopField(uv*.126f);
    float2 w=uv+1.56f*large;
    float2 blotch=workshopField(w*.436f);
    float2 whorl=w+.63f*blotch;
    float2 small=workshopField(whorl*1.82f+bind.xz*.68f)*(1.f-smoothstep(.12f,.38f,footprint));
    float2 pore=workshopField((bind.xy+float2(bind.z,-.36f*bind.z))*5.4f+.96f*small)*
        (1.f-smoothstep(.05f,.21f,footprint));
    float hollow=smoothstep(.17f,.65f,.73f*blotch.x+.34f*large.y+small.y+.64f*pore.x);
    float density=large.y*.77f+.49f*blotch.y+.39f*small.x;
    float relief=.21f*small.y+.29f*pore.x-.62f*hollow;
    if(mat==38){
        float depth=shellLine(whorl*float2(.278f,.34f)+.043f*small);
        float aa=clamp(footprint*.166f,.004f,.26f);
        float edge=(1.f-smoothstep(.006f-aa,.023f+aa,depth))*
                   (1.f-smoothstep(.092f,.46f,footprint))*smoothstep(-.12f,.37f,density);
        float rim=smoothstep(.015f,.081f,depth)*(1.f-smoothstep(.072f,.14f,depth))*edge;
        float oxide=saturate(.33f*density+.75f*hollow+.61f*edge);
        albedo*=1.f+float3(.17f,.22f,.22f)*density-float3(.42f,.68f,.83f)*oxide-.39f*edge;
        rough=clamp(rough+.123f*oxide+.11f*small.x-.066f*large.x,.19f,.79f);
        relief+=.35f*rim-1.42f*edge+.31f*small.x;
    }else{
        float wet=float(mat==40);
        float supply=blotch.x+.25f*large.x+.091f*small.x;
        float dx=min(.27f,.013f+footprint*.238f);
        float vein=(1.f-smoothstep(.003f-dx,.021f+dx,abs(supply)))*
                    smoothstep(-.18f,.25f,large.y-.38f*blotch.y)*(1.f-smoothstep(.14f,.57f,footprint));
        float stretch=length(dfdx(bind))+length(dfdy(bind));
        float current=length(dfdx(p))+length(dfdy(p));
        float crease=saturate((stretch-current)/max(.02f,stretch)*3.f);
        float rhythm=whorl.x+whorl.y*.38f+blotch.y*.38f+small.x*.063f;
        float2 f=float2(2.25f,4.74f)*rhythm;
        float2 ribs=cos(2.f*M_PI_F*f)*(1.f-smoothstep(.19f,.51f,fwidth(f)));
        float fibre=dot(ribs,float2(.64f,.36f))*(.66f+.58f*blotch.y);
        float membrane=smoothstep(.018f,.49f,blotch.y*.58f+small.y*.43f+large.x-.61f*large.y);
        albedo*=1.f+float3(.27f,.56f,.49f)*density-float3(.31f,.55f,.48f)*hollow
            -vein*float3(.26f,.49f,.23f)+.12f*wet*fibre-.06f*crease;
        albedo=mix(albedo,albedo*float3(1.31f,1.67f,1.42f),membrane*(.46f+.52f*wet));
        scatter=mix(.35f,.236f,wet)+.05f*large.y-.05f*hollow;
        rough=clamp(rough+.086f*density+.08f*pore.y-.082f*membrane+.082f*hollow+
                   .052f*smoothstep(.14f,.71f,footprint),mix(.31f,.139f,wet),mix(.68f,.35f,wet));
        relief=relief*(.83f-.48f*wet)+fibre*(.048f+.162f*wet+.16f*crease)+.24f*vein+.19f*membrane;
    }
    n=unit(n-sideGradient(p,n,relief));
}
namespace keratin {
// 0..63: original 32 cm crown. 65..190: brow and lash. 193..254:
// cheek and jaw. Empty planes 64, 191, 192, 255 preserve zero borders.
// A factor four in depth leaves old local sample positions exact.
inline float3 capUV(float3 coordinates){
    return float3(coordinates.xy,min(.25f*coordinates.z,64.5f/256.f));
}
struct Field {
    float3 low;
    float inverse;
    int first,depth;
};
inline Field small(){
    return {float3(4.4f,152.2f,-6.3f),10.f,65,126};
}
inline Field soft(){
    return {float3(-2.f,-8.f,143.f),4.f,193,62};
}
inline float3 address(Field chart,float3 q){
    float3 ijk=(q-chart.low)*chart.inverse;
    ijk.z=clamp(ijk.z,-.5f,float(chart.depth)+.5f)+float(chart.first);
    return ijk*float3(1.f/64.f,1.f/64.f,1.f/256.f);
}
// Only thin local fibres are stored here. Integrate their projected
// area at their own pitch, preserving independent long-hair shadows.
inline float opticalDepth(texture3d<float> grid,float3 p,float3 axis){
    constexpr sampler border(filter::linear,address::clamp_to_zero);
    float mass=0.f;
    if(p.x>3.65f&&p.z>151.85f&&p.z<158.65f&&abs(p.y)<7.6f){
        float line=0.f;
        for(int k=0;k<12;k++){
            float3 q=p+(float(k)+.5f)*.125f*axis;
            line+=grid.sample(border,address(small(),q.xzy),level(0.f)).r;
        }
        mass+=.125f*line;
    }
    if(p.x>-.20f&&p.z>143.5f&&p.z<155.8f){
        float line=0.f;
        for(int k=0;k<4;k++){
            float3 q=p+(float(k)+.5f)*.25f*axis;
            line+=grid.sample(border,address(soft(),q),level(0.f)).r;
        }
        mass+=.25f*line;
    }
    return mass;
}
}
// Integrate the contact-deformed crown and loose temple shafts, independent of
// screen-space coverage, density LOD and temporal jitter. Dynamic lower
// locks are deliberately absent from this volume.
float crownLight(texture3d<float> crown,float3 start,float3 direction){
    constexpr sampler linearZero(filter::linear,address::clamp_to_zero);
    float3 uv=(start-float3(-.5f*CrownCm,-.5f*CrownCm,CrownBaseCm))/float(CrownCm);
    float3 step=direction/float(CrownSide);
    float depth=0.f;
    for(int j=0;j<14;++j)
        depth+=crown.sample(linearZero,keratin::capUV(uv+(float(j)+.5f)*step),level(0.f)).r;
    // Half-centimetre samples. A scalar extinction approximation for
    // partially transmitting, mostly parallel fibres.
    float fine=keratin::opticalDepth(crown,start,direction);
    return exp(-float(CrownCm)/float(CrownSide)*.65f*depth-.65f*fine);
}
// One projected source for the arched opening. The central depth
// test is shared across the small solid angle of the pane. Soften the
// projector boundary and darken its reverse side before tracing.
float3 windowWeights(float t){
    return float3(.5f*(.5f-t)*(.5f-t),.75f-t*t,.5f*(.5f+t)*(.5f+t));
}
// Each point of the quadratic filter tests the local receiver plane
// at the texel centre. The bounded transition is in projected texels.
// Hair has no receiver surface in the depth pass and supplies N=0.
float2 windowLight(float3 p,float3 N,bool curved,constant View& v,depth2d<float> shadow,
                   constant LocalShadows& maps,depth2d<float> fine){
    if(v.windowSource.w==0.f)return 0.f;
    float3 d=v.windowSource.xyz-p;
    if(d.y<=0.f||dot(d,d)>=float(WindowReachCm*WindowReachCm))return 0.f;
    float4 h=v.windowShadow*float4(p,1.f);
    if(h.w<=WindowNearCm)return 0.f;
    float2 uv=toUV(h);
    float edge=2.f*max(abs(uv.x-.5f),abs(uv.y-.5f));
    if(edge>=1.f)return 0.f;
    float distance=length(d);
    float power=v.windowSource.w*windowPower(distance,d.y/distance,edge);
    float2 local=closeShadow(p,maps.window,fine,maps.weights.w,false);
    if(local.y>=1.f)return float2(power,local.x);
    int size=int(shadow.get_width());
    float2 coord=uv*float(size);
    int2 centre=int2(coord);
    float2 phase=coord-(float2(centre)+.5f);
    float3 wx=windowWeights(phase.x),wy=windowWeights(phase.y);
    float3 projected=(v.windowShadow*float4(N,0.f)).xyz/WindowScale;
    float plane=-dot(N,d);
    float2 slope=float2(windowDepthSlope(projected.x,plane),-windowDepthSlope(projected.y,plane));
    float z=h.z/h.w;
    float stepNDC=2.f/float(size);
    float stepZ=(z+WindowNearCm/(WindowFarCm-WindowNearCm))*stepNDC/WindowScale;
    // As the plane turns parallel to the ray its intersection can be
    // behind the light. Fade the gradient before it changes sign.
    float2 depthStep=clamp(slope*stepNDC,-2.5f*stepZ,2.5f*stepZ)
                       * smoothstep(.06f,.36f,abs(plane)/distance);
    // The facial features are smaller than one texel at the street.
    // Their local tangents do not describe neighbouring receivers.
    float curvedWeight=curved?smoothstep(.6f,1.6f,h.w*stepNDC/WindowScale):0.f;
    depthStep*=1.f-curvedWeight;
    float width=mix(.46f,1.15f,curvedWeight);
    float sum=0.f;
    for(int y=-1;y<=1;++y)for(int x=-1;x<=1;++x){
        int2 uvIndex=clamp(centre+int2(x,y),0,size-1);
        float expected=z+dot(depthStep,float2(x,y)-phase);
        float gap=shadow.read(uint2(uvIndex))-expected;
        sum+=wx[x+1]*wy[y+1]*(1.f-smoothstep(.045f*stepZ,width*stepZ,gap));
    }
    return float2(power,mix(sum,local.x,local.y));
}
// Signed opening from the two independently moving margins, in mm.
float4 lidAt(const device V4* line,float w){
    int first=0,last=40;
    while(last-first>1){
        int mid=(first+last)/2;
        if(w<line[mid].y)last=mid;else first=mid;
    }
    float4 a=line[first],b=line[last];
    return mix(a,b,saturate((w-a.y)/(b.y-a.y)));
}
float filmSlope(float2 gap,float2 response){
    float rim=smoothstep(-.4f,.14f,gap.x)*(1.f-smoothstep(.14f,.86f,gap.x));
    float front=(gap.x-response.y)/1.5f;
    float wave=front*(1.f-smoothstep(0.f,1.f,abs(front)))*smoothstep(0.f,.58f,gap.x);
    return response.x*smoothstep(.18f,1.38f,gap.y)*(.021f*rim*(gap.x-.136f)/.4f+.009f*wave);
}

fragment Surface material(Varying a[[stage_in]],constant View& v[[buffer(1)]],
        constant MediumBank& media[[buffer(10)]],ORRA_RAY_ARGUMENTS,
        constant SurfaceMarks& marks [[buffer(6)]],const device SurfaceDraw& layers[[buffer(9)]],const device float4* film[[buffer(16)]],
        const device ushort *fixtureIDs[[buffer(8)]],texture2d<ushort> gasMap[[texture(36)]],
        depth2d<float> stroke[[texture(40)]],texture2d<half> districtCover[[texture(39)]],const device float4* water [[buffer(7)]],
        const device uint *grid[[buffer(2)]],const device float4 *fixtures[[buffer(3)]],const device LidFrame& lids[[buffer(4)]],
        depth2d<float> moonDepth[[texture(29)]],texture3d<float> crown[[texture(30)]],depth2d<float> windowMap[[texture(31)]],
        constant LocalShadows& maps[[buffer(5)]],depth2d<float> other[[texture(32)]],
        depth2d<float> nearMoon[[texture(33)]],depth2d<float> nearWindow[[texture(34)]],texture3d<half> indirect[[texture(35)]],
        const device uint* transfer[[buffer(14)]],texture3d<float> heavens[[texture(42)]],
        texture2d<float> tissue[[texture(37)]],texture2d<float> weave[[texture(38)]],
        texture2d<float> dermalGrain[[texture(47)]],
        constant FilmTracks& tracks[[buffer(17)]],
        texture2d_array<float> stockColour[[texture(45)]],texture2d_array<float> stockRelief[[texture(46)]],
        depth2d<float> depth[[texture(0)]],array<texture2d<float>,28> tex[[texture(1)]]){
    const bool town=surfaceDomain==StreetDomain;
    const bool player=surfaceDomain==CharacterDomain||surfaceDomain==ComplexionDomain;
    const bool details=surfaceDomain==CharacterDomain;
    const bool cast=surfaceDomain==CastDomain;
    int mat=int(a.mat+.5f);
    // 1 muscle, 2 tendon or fascia, 3 vessel, 4 marrow, 5 bone.
    // 6 reuses a tissue pigment for a protected eye or eyelash.
    int exposedTissue=cast&&a.tissue!=6.h?int(a.tissue):0;
    float3 openView=0.f,spaceView=0.f;
    float3 n=unit(a.n.xyz),p=a.world,eye=v.now.eyes.xyz,V=unit(eye-p);
    const bool basin=town&&mat==48;
    // Look up the rest chart before adding wave displacement. Static
    // envelope faces and the displaced skin share the same provenance.
    const bool upper=basin&&a.piece.y>0.f&&a.n.z>.5f;
    const float3 liquidRest=upper?float3(p.xy,a.bindCm.z):p;
    const unsigned physicalMedium=basin?liquidIndex(media,a.reply):0u;
    constant DistrictMedia& medium=media.records[physicalMedium];
    float rough=a.n.w,metal=0.f,scatter=0.f;
    float3 optics=0.f,chartFields=0.f,sideFields=0.f,socket=0.f;
    float4 epidermalAxis=0.f;
    SkinFilm residue={};
    mantle::Film worn={};
    bool filmCoat=false;
    float3 albedo=a.c.rgb;
    float waterFoam=0.f;
    float2 uv=a.uv;
    bool face=surfaceDomain==ComplexionDomain||(details&&(mat==11||mat==13));
    bool iris=details&&mat==12,fibre=details&&mat==14,rim=details&&mat==15;
    bool living=cast&&(mat==39||mat==40);
    int skinFamily=mat==39&&a.filmSite.x<0.h?int(round(float(a.filmSite.x))):0;
    bool witness=skinFamily==-1;
    bool oral=details&&mat==5&&a.piece.y==4.f&&uv.x>.001f;
    bool fitted=details&&a.piece.x<0.f;
    bool fingerSkin=fitted&&mat==5,nail=fitted&&mat==9,kid=fitted&&mat==6;
    bool textile=details&&mat>=2&&mat<=4;
    float4 warp=0.f;
    float fabricAccess=1.f,threadAccess=1.f;
    float2 moist=0.f;
    float lace=textile&&mat==4?saturate(a.c.w):0.f;
    bool portrait=face||iris||fibre||rim||oral;
    int feature=town||surfaceDomain==ComplexionDomain?0:(surfaceRig>=0?surfaceRig:int(a.piece.x)),part=int(a.piece.y);
    bool leaded=cast&&feature==3&&(mat==52||mat==53);
    bool enamel=leaded&&mat==53;
    bool carrionFly=cast&&feature==4&&mat>=50&&mat<=54;
    bool jewellery=details&&(mat==7||mat==8)&&feature>=1&&feature<=3;
    float3 settingF0=0.f,foil=0.f;
    bool recent=cast&&(carrionFly||feature==21||feature==22||feature==23||feature==30);
    bool rook=cast&&feature==31;
    bool plume=rook&&(mat==55||mat==56);
    bool glazedCourt=cast&&feature==22&&(mat==43||mat==44);
    bool raw=exposedTissue>0||carrionFly||(recent&&living)||(rook&&(mat==58||mat==60));
    bool hand=cast&&feature==21&&part<=2;
    float lidMark=a.uv.y;
    bool lens=cast&&mat==40&&((feature==21&&part==3&&lidMark>=319.999f&&lidMark<=321.001f)||
        (feature==23&&abs(lidMark-106.f)<.026f));
    FinishLight finish{.034f,0.f,.25f,1.f};
    float3 key=0.f,opposed=0.f;
    float2 weights=maps.weights.xy;
    float3 cornea=n;
    IrisLight irisLight={};
    float corneaMask=0.f,filmWidth=.055f;
    float3 marginView=0.f,tearView=0.f,globeView=0.f;
    const bool deferStreetWindow=town&&!debugMaterials;
    float2 paneField=deferStreetWindow?float2(0.f):windowLight(p,unit(a.n.xyz),portrait,v,windowMap,maps,nearWindow);
    float3 pane=deferStreetWindow?float3(0.f):v.windowTint.rgb*(paneField.x*paneField.y);
    float3 paneDelta=v.windowSource.xyz-p;
    float3 windowL=unit(paneDelta);
    float3x3 rotation=float3x3(1.f),local=float3x3(1.f);
    float3 start=0.f;
    if(portrait){
        key=unit(v.light[0].xyz-p);
        opposed=unit(v.light[1].xyz-p);
        M4 head=v.now.model*v.now.bones[2];
        rotation=float3x3(head[0].xyz,head[1].xyz,head[2].xyz);
        local=transpose(rotation);
        start=local*(p-head[3].xyz);
    }
    if(face){
        float3 pigment=tex[0].sample(chart,uv).rgb;
        float3 detail=tex[1].sample(chart,uv).rgb;
        float3 mask=tex[2].sample(chart,uv).rgb;
        socket=mask;
        float4 tone=tex[3].sample(chart,uv);
        float3 warm=tex[3].sample(chart,uv,bias(2.f)).rgb;
        float3 response=tex[4].sample(chart,uv).rgb;
        float2 relief=tex[5].sample(chart,uv).rg;
        float4 micro=tissue.sample(chart,uv);
        float4 film=tex[6].sample(chart,uv);
        float freckles=NellFacialFreckle(NellFreckleCoverage(detail.r,tex[7].sample(chart,uv).r,.765f),detail.r,.765f);
        // The paired frequencies remain in their original material space
        // during a turn. The hardware footprint still wins at distance.
        float rest=player&&mat==11?frontSkin(saturate(a.c.a),a.bindCm,mask.g):0.f;
        float surface=rest*smoothstep(.125f,.358f,pigment.r);
        float3 basePigment=pigment;
        float3 midTone=tex[0].sample(chart,uv,bias(1.74f)).rgb;
        float3 wide=tex[0].sample(chart,uv,bias(4.84f)).rgb;
        float broad=tex[1].sample(chart,uv,bias(1.53f)).r;
        float group=tex[1].sample(chart,uv,bias(3.86f)).r;
        float stain=stainCoverage(freckles,.765f*broad,.765f*group);
        float3 clean=basalSkin(pigment,midTone,wide,detail.g,mask.r);
        pigment=mix(pigment,clean,surface);
        // Orbit.r is the lower vascular bed. Protect the true rim on
        // both sides, preserve its cast shadow and leave the eyelid out.
        // The recorded pigmentation has a blue excess in this zone.
        // Correct it independently of the keratin and shading response.
        float bed=player&&mat==11?saturate(a.c.a)*mask.r:0.f;
        bed*=1.f-smoothstep(154.26f,154.62f,a.bindCm.z);
        bed*=1.f-smoothstep(.005f,.075f,mask.g);
        float3 finePigment=basePigment-midTone;
        float3 cushion=wide*float3(1.088f,1.161f,.952f)+.84f*finePigment;
        pigment=mix(pigment,max(float3(.001f),cushion),.84f*bed);

        pigment=mix(pigment,float3(.552,.181,.138),.3f*detail.g);
        pigment=mix(pigment,float3(.323,.063,.067),.74f*detail.b);
        float3 oldInk=1.f-float3(.52,.69,.74)*freckles;
        float3 chestnut=exp2(-stain*float3(.616f,1.137f,1.51f));
        float exposedPigment=max(surface,bed);
        pigment*=mix(oldInk,chestnut,exposedPigment);
        freckles=mix(freckles,.91f*stain,exposedPigment);
        float3 gain=2.f*mix(tone.rgb,warm,saturate(.32f+.46f*mask.r+.29f*mask.b));
        gain*=1.f+float3(.14,.085,.067)*mask.r-.11f*mask.g;
        bool lip=mat==13;
        float influence=saturate(a.c.a);
        float3 local=mix(float3(.47f,.32f,.30f),response,influence);
        float3 bump=0.f;
        float weight=influence;
        float2 lateralClimate=float2(.17f,.027f);
        if(!lip){
            // Pigment remains on Rest. SideChart.py projects only Night's
            // own dry skin fields. Never stamp the front paint onto the ear.
            float3 mm=10.f*a.bindCm+float3(0,0,32);
            float2 st=float2((mm.x+96.f)/384.f,(1680.f-mm.z)/256.f);
            float2 bank=st+float2(mm.y>0.f?.5f:0.f,0.f);
            gradient2d footprint(dfdx(st),dfdy(st));
            float4 skin=tex[19].sample(chart,bank,footprint);
            float4 zone=tex[20].sample(chart,bank,footprint);
            float2 edge=min(st,float2(.5f,1.f)-st)*float2(384,256);
            float depthError=abs(abs(mm.y)-100.f*zone.a);
            float valid=smoothstep(1.f,6.f,min(edge.x,edge.y))*smoothstep(18.f,38.f,abs(mm.y))
                        *(1.f-smoothstep(1.f,3.f,depthError));
            float side=(1.f-influence)*valid;
            sideFields=float3(influence,side,valid);
            // The anatomical lookup stores the outer sheet only. The
            // continuation follows the actual skin, also at hidden depths.
            // Separate anatomical coverage from the Rest pigment blend.
            float continuation = 1.f-influence;
            CutaneousDetail pore = skinGrain(dermalGrain,mm,float3(a.restNormal),p,n);
            float warmWeight=(.68f*skin.r+.29f)*.91f;
            float flow=zone.r*(1.24f*skin.g+.31f)*.65f;
            float3 sideGain=(1.f+float3(.175f,.058f,-.058f)*warmWeight)
                          *(1.f+float3(.205f,-.171f,-.22f)*flow);
            float3 innerGain=1.f+float3(.175f,.058f,-.058f)*(.63f*.91f);
            gain=mix(gain,mix(innerGain,sideGain,valid),continuation);
            float spread=.112f*zone.b-.036f+.28f*skin.g-.14f;
            local.r+=spread*side;
            local.b+=side*(.30f*(.90f*(1.18f-.25f*zone.b)-1.f)+.027f*skin.a);
            tone.a=mix(tone.a,mix(.435f,.09f+.87f*saturate(3.63f*skin.g-1.40f),valid),continuation);
            film.r=mix(film.r,mix(.043f,skin.a,valid),continuation);
            socket*=influence;
            mask*=influence;
            // Vary spot strength with the cheek, nape, and pinna, retaining
            // the marks near the hairline without projecting orbital paint.
            float sun=smoothstep(1442.f,1530.f,mm.z)*smoothstep(-53.f,39.f,mm.x);
            float pinna=smoothstep(61.f,70.f,abs(mm.y))*(1.f-smoothstep(14.f,28.f,abs(mm.x)))*
                        smoothstep(1517.f,1531.f,mm.z)*(1.f-smoothstep(1593.f,1608.f,mm.z));
            // Stronger cores, feathered satellites. Keep the mip-averaged
            // density on distant surfaces rather than thresholding it.
            float coarse=saturate(1.f-.5f*(length(dfdx(mm))+length(dfdy(mm))));
            float3 restN=unit(float3(a.restNormal));
            float fold=cutaneousFold(a.bindCm,restN,1.f),convex=cutaneousFold(a.bindCm,-restN,1.f);
            // Pigment thins below the jaw, particularly on downward-facing
            // skin. The low band comes from the same filtered rest texture.
            float ridge=1.f-smoothstep(1490.f,1556.f,mm.z);
            float underside=ridge*smoothstep(.08f,.72f,-restN.z);
            float core=pore.melanin*(1.85f+.79f*coarse*smoothstep(.045f,.30f,pore.melanin));
            float clusters=mix(1.f,.80f+.51f*pore.region,ridge);
            float density=(.36f+.72f*sun)*clusters*(1.f-.54f*underside-.17f*ridge)*(1.f-.48f*pinna);
            float speck=min(.80f,core*rsqrt(1.f+1.05f*core*core)*density);
            float thin=continuation*pinna*(.41f+.59f*convex)*(1.f-.39f*fold);
            gain*=1.f+thin*float3(.247f,-.061f,-.082f);
            local.g+=.113f*thin;
            local.r-=.082f*thin;
            float jaw=1.f-smoothstep(1482.f,1541.f,mm.z);
            // Dust affinity belongs to the tissue. Actual sediment, retention
            // and removal in rain are still evaluated by laySkinFilm.
            lateralClimate=float2(.24f+.15f*convex+.13f*fold,.083f+.22f*fold+.117f*jaw+.047f*pinna);

            freckles=mix(freckles,speck,continuation);
            albedo*=max(.72f,1.f+float3(2.53f,2.81f,3.03f)*pore.grain)*
                    (1.f-float3(.585f,.791f,.873f)*speck);
            local.r+=continuation*clamp(.92f*pore.grain,-.10f,.1f);
            local.b+=continuation*(.28f*pore.grain);
            weight=1.f;
            bump=sideGradient(p,n,skin.b)*(.86f*zone.g*side) - pore.normalOffset*(1.12f*continuation);
        }
        albedo=mix(albedo,pigment,influence)*gain*(1.f+float3(.14,-.05,-.06)*v.now.frame.w);
        // Keep sebum in dry light. The side bank contains oil but no
        // atmospheric maps, so never project the front soot onto an ear.
        float oil=.54f*.60f*film.r;
        chartFields=float3(weight,lip?film.a:oil,tone.a);
        float level=.97f*local.b;
        // Surface area is measured after all facial correctives in
        // settlePortrait. Unresolved fan motion keeps the resting finish.
        float area=float(a.stress.x);
        float crease=area>0.f?1.f-smoothstep(.63f,.99f,area):0.f;
        float extension=smoothstep(1.01f,1.35f,area);
        float2 tissueResponse=NellTissueResponse(local.r,micro.a,influence,crease,extension,float(lip),film.a);
        float2 slope=NellTissueNormal(relief.x,relief.y,micro.r,micro.g,influence,tissueResponse.y,float(lip));
        // A dry pore and its lip do not present a flat surface to light.
        // Retain the original broad lobe. Steepen the small independent
        // normal only where it is resolved and keep flux off its floor.
        float2 painted=(slope-.5f)*float2(2.f,-2.f);
        float2 base=(2.f*relief-1.f)*(.92f*influence*(lip?.77f:.95f));
        float2 small=painted-base;
        float reliefSign=poreRelief(uv,painted);
        float well=smoothstep(.022f,.152f,reliefSign);
        float shoulder=smoothstep(.026f,.164f,-reliefSign);
        float2 raised=2.37f*small+(.24f+.14f*shoulder)*painted;
        raised*=min(1.f,.074f/max(1.e-6f,length(raised)));
        slope+=surface*raised*float2(.5f,-.5f);
        albedo*=1.f+surface*(.047f*shoulder-.093f*well);
        if(debugMaterials){
            // tissue shows both independent optical fields and Rest coverage.
            // pores isolates applied top-down U,V slopes and width change.
            // Each channel maps [-.1,+.1] to [0,1] around neutral grey.
            openView=float3(micro.ba,influence);
            float2 baseSlope=(2.f*relief-1.f)*(.92f*influence*(lip?.77f:.95f));
            float2 delta=(slope-.5f)*float2(2.f,-2.f)-baseSlope;
            spaceView=saturate(.5f+5.f*float3(delta,tissueResponse.x-local.r));
        }
        local.r=tissueResponse.x;
        albedo*=NellTissueColour(micro.b,influence,crease,float(lip));
        // Shared positive-V Blender normal to Metal’s top-down Rest chart.
        float3 tissueN=unit(localNormal(p,n,uv,float3((slope-.5f)*float2(2.f,-2.f),1.f),1.f)-bump);
        n=tissueRelief(p,a.bindCm,n,tissueN);
        if(lip){
            scatter=local.g*(1.f-.77f*film.a);
            // Keep the native wet margin even under cover. Rain and spray
            // feed the same retained surface water as the neighbouring skin.
            // A turned-up lip catches more than an overhanging surface.
            float shelf=smoothstep(-.54f,.52f,float(a.restNormal.z));
            float outside=smoothstep(.02f,.7f,float(a.restNormal.x));
            float exposed=outside*(.36f+.64f*shelf);
            float rain=saturate(float(a.exposure.x))*exposed;
            optics=NellVermilionFilm(1.01f*local.r,level,influence,scatter,film.a,rain);
            if(rain>0.f)worn=mantle::vermilion(unit(a.n.xyz),n,rain*influence,film.a,
                                                  well-shoulder,micro.a);
        }else{
            float2 climate=mix(lateralClimate,film.gb,influence);
            residue=laySkinFilm(p,a.bindCm,float3(a.restNormal),float4(a.exposure),ComplexionFilm,
                                0,climate,oil,crease,1.f,albedo,n);
            scatter=NellSkinDiffusion(local.g,residue.load.y,freckles,0.f,.10f*mask.r);
            float width=.96f*local.r*(1.f+.17f*mask.g)+residue.roughShift;
            optics=NellComplexionFilm(width,level*(1.f-.47f*mask.g),weight,scatter,
                                      mask.b,residue.oil,residue.load.x,residue.load.y,tone.a,1.44f);
            // Preserve the integrated return while spreading the peak over
            // the unresolved wet texture. Pinned caps keep a tight highlight.
            float filmOnly=residue.load.x*(1.f-residue.load.z);
            optics.x=min(1.f,optics.x*(1.f+.152f*filmOnly));
        }
        rough=mix(optics.x,.238f,.83f*residue.load.z);
        // Coordinate folds in the posed surface. A compressed corner
        // gathers pigment, an extending lid stretches the top film.
        float3 loc=a.bindCm;
        float y=abs(loc.y),z=loc.z;
        float stress=loc.y>0.f?v.now.stress.z:v.now.stress.y;
        float fan=(1.f-smoothstep(.07f,.94f,abs(z-154.86f+.06f*y)))*smoothstep(3.52f,4.43f,y)
                   *(1.f-smoothstep(4.82f,6.23f,y));
        float orbit=smoothstep(1.25f,2.12f,y)*(1.f-smoothstep(3.76f,4.53f,y))*
                    (1.f-smoothstep(.51f,1.39f,abs(z-155.3f)))*smoothstep(6.22f,7.27f,loc.x);
        float brow=(1.f-smoothstep(.43f,1.82f,y))*(1.f-smoothstep(.55f,1.66f,abs(z-156.68f)));
        float angle=atan2(z-154.58f,max(.016f,y-3.68f));
        float knit=.39f*stress*fan*cos(angle*19.f+loc.x)+
                   .53f*v.now.stress.x*brow*cos(18.f*y+1.76f*(z-156.f)*(z-156.f));
        float os=lip?v.now.stress.w:0.f;
        float corner=(1.f-smoothstep(.1f,.65f,abs(y-2.29f-.24f*(z-149.48f))))*
                       (1.f-smoothstep(.26f,1.4f,abs(z-149.49f)));
        float strain=crease*max(max(stress*fan,v.now.stress.x*brow),v.now.stress.w*corner);
        float foldDepth=(.29f+.61f*crease)*knit-.48f*strain;
        float3 strainNormal=sideGradient(p,n,foldDepth);
        n=unit(n-strainNormal);
        albedo*=1.f-float3(.104,.159,.17)*strain;
        // The upper socket darkens where the exposed lid folds under
        // the brow. Work in the moving head frame. The bare margin,
        // relaxed blink, eyeball and lower socket keep their own light.
        if(mat==11&&mask.g>0.f){
            int side=int(loc.y<0.f);
            float top=lidAt(lids.line[2*side+1],abs(start.y)).z;
            // Same upper tarsal descent as the lid rig. The original
            // asynchronous blink still has independent aperture control.
            float slide=14.1f*max(0.f,-lids.axis[side].z);
            float hood=.55f*mask.g;
            albedo*=NellLidFold(hood,10.f*(start.z-top),slide,lids.film[side].z);
        }
        float blink=orbit*saturate((area-1.04f)*2.46f);
        albedo*=1.f+blink*float3(.078,.061,.05);
        rough=clamp(rough+.043f*blink+.039f*strain-.024f*os,.076f,.92f);
        // The existing diffuse and reflected paths see the same produced
        // water. Only uncovered skin contributes the dry keratin finish.
        // Film.r is oil predisposition, tone.a is the fraction of broken
        // patches. The independent micro matte map picks each ridge.
        // Reallocate the existing reflection, with no extra view light.
        float bare=surface*(1.f-residue.load.x)*(1.f-residue.load.y);
        float sebum=smoothstep(.061f,.46f,film.r);
        float flakes=saturate(.45f*tone.a+.55f*saturate(1.f-2.25f*(micro.a-.334f)));
        float lipid=saturate(.083f+.47f*sebum+.22f*mask.b+.39f*flakes-.33f*well+.135f*shoulder);
        // The source gloss field stays strong across the philtrum
        // and glabella. A dry return broadens in downward-facing folds
        // and across the frontalis. Use the fitted anatomy in cm.
        float height=a.bindCm.z;
        float frontalis=smoothstep(155.74f,157.82f,height);
        float groove=(1.f-smoothstep(151.34f,152.43f,height))*
                     (1.f-smoothstep(1.2f,2.21f,abs(a.bindCm.y)));
        float underside=saturate(-float(a.restNormal.z));
        float retain=(1.f-.52f*frontalis)*(1.f-.91f*groove)*(1.f-.43f*underside);
        float polished=rough*mix(1.f,mix(.946f,.482f,lipid),retain);
        // The transverse direction follows the deformed Rest surface.
        // Degenerate charts and the covered margins keep isotropic GGX.
        float3 across=dfdx(p)*dfdy(uv.y)-dfdy(p)*dfdx(uv.y);
        float area2=dot(across,across);
        float align=bare*(.12f+.24f*frontalis+.22f*crease);
        float support=smoothstep(1.e-17f,1.e-13f,area2);
        epidermalAxis=float4(unit(across),min(.48f,align)*support);
        // Add unresolved normal variance before converting GGX alpha
        // squared back to width. Leave the wet film and the mouth intact.
        float2 ux=dfdx(painted),uy=dfdy(painted);
        float aa=.094f*min(.036f,max(dot(ux,ux),dot(uy,uy)));
        float alpha=polished*polished;
        float restored=sqrt(sqrt(alpha*alpha+aa));
        float floorWidth=.319f+.112f*frontalis+.17f*groove;
        rough=mix(rough,clamp(restored,floorWidth,.86f),bare);

    } else if(fingerSkin){
        // The Rest chart deliberately samples the bare lateral strips of
        // Complexion. The pad seam crossfades to continuous HC01 pigment.
        float influence=saturate(a.c.w);
        float3 tone=tex[0].sample(chart,uv).rgb;
        float3 response=tex[4].sample(chart,uv).rgb;
        float3 detail=tex[1].sample(chart,uv).rgb;
        float3 ridge=tex[5].sample(chart,uv).rgb*2.f-1.f;
        float freckle=NellFreckleCoverage(detail.r,tex[7].sample(chart,uv).r,.17f);
        float pressure=clamp(float(a.stress.x),-1.f,1.f);
        float heat=saturate(float(a.stress.y)*(.48f+.36f*pressure)+.19f*v.now.frame.w);
        float oil=float(a.oil);
        float4 arc=float4(a.creases);
        float2 width=float2(.20f,.13f)*(1.f-.095f*pressure);
        float2 x=arc.xz/width;
        float2 w=max(float2(.004f),.5f*fwidth(x));
        // Analytically integrate the two dominant valleys over the pixel.
        // NF01 moves all six branches in the geometric pass above.
        float2 trough=(atan(x+w)-atan(x-w))/(2.f*w);
        float relief=dot(trough,arc.yw)*(1.f+.48f*pressure);
        float contrast=1.f-smoothstep(.07f,.24f,max(length(dfdx(p)),length(dfdy(p))));
        float valley=contrast*relief;
        albedo=mix(albedo,tone,influence)*(1.f+float3(.073f,-.06f,-.091f)*heat);
        albedo*=1.f-float3(.3f,.46f,.54f)*freckle*influence-float3(.091f,.14f,.144f)*saturate(valley);
        float3 source=mix(float3(.49f,.31f,.29f),response,influence);
        n=unit(localNormal(p,n,uv,ridge,.3285f*influence)-sideGradient(p,n,-.675f*valley));
        residue=laySkinFilm(p,a.bindCm,float3(a.restNormal),float4(a.exposure),DigitFilm,
                            0,float2(a.filmSite),oil,saturate(valley),1.f,albedo,n);
        scatter=NellSkinDiffusion(.69f*source.g,residue.load.y,freckle,0.f,0.f);
        // The digit chart has no facial tone layer. Give the external
        // film a weight only where the retained water is actually present.
        optics=NellComplexionFilm(source.r+residue.roughShift,.76f*source.b,influence,scatter,
                                  0.f,residue.oil,residue.load.x,residue.load.y,residue.load.x,1.f);
        rough=mix(clamp(optics.x+.028f*valley-.017f*pressure,.305f,.78f),.254f,.8f*residue.load.z);
        chartFields=float3(influence,oil,saturate(valley));
    } else if(nail){
        // HC01 owns the irregular side folds, lunula and free edge.
        // Keep this reflection distinct from wet skin and painted metal.
        float2 st=(uv-float2(.02f,.84f))/float2(.05f,.06f);
        float cuticle=1.f-smoothstep(.75f,.98f,st.y);
        float signal=sin(86.2f*st.x+2.1f*st.y)*cuticle;
        float stria=signal*(1.f-smoothstep(.018f,.066f,fwidth(st.x)));
        n=unit(n-sideGradient(p,n,.018f*stria));
        rough=.41f+.022f*stria;
        finish.fresnel=.0272f;
        moist=float2(.28f,.23f);
        scatter=.088f;
        // Keep the HC01 lunula, striae and the keratin lobe. Only the
        // retained water from this plate's NW01 site can add a cap.
        if(a.exposure.x>0.h){
            float4 coat=float4(a.exposure);
            residue=laySkinFilm(p,a.bindCm,float3(a.restNormal),coat,NailFilm,
                                0,float2(a.filmSite),float(a.oil),cuticle,1.f,albedo,n);
            float wet=residue.load.x,drop=residue.load.z;
            moist=mix(moist,float2(.73f+.16f*drop,.173f-.038f*drop),wet);
            rough=mix(rough,.272f-.058f*drop,wet);
        }
    } else if(kid){
        // GR01 is continuous through the tubes. The physical hide grain
        // repeats in undeformed centimetres across stitching and UV cuts.
        float3 rest=a.bindCm;
        float3 plate=restMaterial(tex[12],rest,float3(a.restNormal),10.56f,float3(.63f,.77f,.29f));
        float3 surface=tex[12].sample(chart,uv).rgb;
        float3 pores=tex[13].sample(chart,uv).rgb*2.f-1.f;
        float pinch=clamp(float(a.stress.x),-1.f,1.f);
        float seam=smoothstep(.063f,.13f,albedo.r);
        float grain=dot(plate,float3(.3f,.53f,.17f));
        float wear=dot(surface,float3(.3f,.53f,.17f));
        float light=saturate((grain-.27f)*1.3f);
        albedo*=clamp(.78f+.61f*grain+.31f*wear,.72f,1.36f);
        albedo*=1.f+.097f*light-.061f*pinch;
        n=unit(localNormal(p,n,uv,pores,.296f)-sideGradient(p,n,.44f*grain));
        rough=clamp(.57f-.155f*light-.071f*seam+.054f*pinch,.34f,.76f);
        finish.fresnel=.028f;
        chartFields=float3(grain,wear,seam);

    } else if(oral){
        float3 response=tex[25].sample(chart,uv).rgb;
        float3 detail=tex[26].sample(chart,uv).rgb;
        float exposed=uv.y<.5f?smoothstep(.003f,.15f,albedo.r):1.f;
        albedo*=2.f*detail.b;
        n=localNormal(p,n,uv,detail-.5f,1.f);
        rough=response.r;
        moist=float2(response.g*exposed,response.b);
        chartFields=response;
        tearView=float3(moist.x,0.f,5.f*moist.y);
    } else if(iris){
        int side=int(a.bindCm.y<0.f);
        const device V4* basis=lids.rotation[side];
        float3x3 turn=float3x3(basis[0].xyz,basis[1].xyz,basis[2].xyz);
        n=unit(rotation*(turn*(local*n)));
        float4 low=lidAt(lids.line[2*side],abs(start.y));
        float4 high=lidAt(lids.line[2*side+1],abs(start.y));
        float2 gap=10.f*float2(start.z-low.z,high.z-start.z);
        float2 depthMm=max(0.f,10.f*(float2(low.x,high.x)-start.x));
        float2 aperture=gap*rsqrt(gap*gap+depthMm*depthMm+4.f);
        float occlusion=NellEyeShade(saturate(1.f-.5f*(aperture.x+aperture.y)),.92f);
        float2 seat=NellEyeSeat(gap.x,gap.y);
        // The authored section is a six-sided tube. Its top, not its
        // centre, is the lower edge of the film touching the globe.
        float sill=gap.x-10.f*low.w;
        float wet=NellEyeMeniscus(sill,gap.y,.5f*fwidth(sill));
        float2 response=lids.film[side].xy;
        float3 axisNormal=lids.axis[side].xyz;
        float3 horizontal=unit(cross(float3(0,0,1),axisNormal));
        float3 vertical=cross(axisNormal,horizontal);
        float2 base=uv*1254.f,centre=NellEyeCentre(base.x),q=base-centre;
        // NP01 mirrors the face's Y axis. Both atlas islands increase
        // toward -horizontal and down. Keep the sightline independent of
        // the normal at this pixel, which varies across the curved cap.
        float3 view=local*V;
        float3 irisView=float3(-dot(view,horizontal),-dot(view,vertical),dot(view,axisNormal));
        float3 a1=dfdx(p),a2=dfdy(p);
        float2 ray=NellEyeRay(q.x,q.y,irisView.x,irisView.y,irisView.z,v.focus.y).xy;
        float3 pigment=tex[8].sample(chart,(centre+ray-float2(115,245))/float2(1024,256)).rgb;
        // The rear surface projects onto the same chart. Use the authored
        // front weight and the posed tangent plane for far-side pooling.
        float inner=saturate(a.c.w)*step(7.f,a.bindCm.x);
        float2 du=dfdx(ray),dv=dfdy(ray);
        float area=du.x*dv.y-du.y*dv.x;
        float3 radial=(a1*(ray.x*dv.y-ray.y*dv.x)+a2*(ray.y*du.x-ray.x*du.y))*sign(area);
        float3 incident=unit((key*weights.x+opposed*weights.y)*windowLampGain(paneField.x)+windowL*pane.b);
        float nl=dot(n,incident);
        float opposite=-dot(incident-n*nl,radial)/max(.00001f,length(radial));
        float3 lit=NellEyePigment(length(ray),sqrt(abs(area)),1.f,opposite,nl);
        albedo=mix(NellEyeSclera(base.x),saturate(1.12f*pigment*lit),inner)*NellEyeDiffuse(inner,occlusion,seat.x,seat.y);
        // Analytic 8 mm cap from NellEyeLayers, 8.4 chart units/mm.
        // The iris is recessed, only the clear curved film catches light.
        float2 slope=-q/(8.4f*8.f);
        float3 capAxis=axisNormal*sqrt(saturate(1.f-dot(slope,slope)))+horizontal*slope.x+vertical*slope.y;
        float3 cap=unit(rotation*capAxis);
        float3 axis=unit(rotation*axisNormal);
        float r=length(ray);
        float stroma=inner*smoothstep(7.f,13.f,r)*(1.f-smoothstep(39.f,51.f,r));
        irisLight=IrisLight{axis,cap,inner,stroma};
        cornea=unit(mix(n,cap,inner)+rotation[2]*filmSlope(gap,response));
        // NellOptics dry cornea. The shared film reports F0 / .04.
        constexpr float ratio=.376f/2.376f;
        float film=NellEyeFilm(inner,ratio*ratio/.04f,.71f,.38f,seat.x,occlusion,wet);
        filmWidth=NellEyeWidth(inner,.127f*(1.f-.085f*response.x),.055f*(1.f-.065f*response.x),wet);
        corneaMask=film*smoothstep(.05f,.65f,dot(n,V));
        marginView=float3(saturate(gap*.1f),occlusion);
        tearView=float3(wet,film,filmWidth*5.f);
        globeView=float3(inner,response.x,seat.x);
        rough=.175f;
    } else if(fibre&&a.c.w<-.5f){
        int side=int(a.bindCm.y<0.f);
        float4 upper=lidAt(lids.line[2*side+1],abs(start.y));
        // A capillary edge under the roots and a narrower wet return
        // on the globe side. The margin section is the authored tube.
        float3 delta=(start-upper.xyz)/max(.002f,upper.w);
        float water=1.f-smoothstep(-.67f,.16f,delta.z+.42f*delta.x);
        albedo=mix(mix(albedo,float3(.205f,.073f,.062f),.61f),
                   float3(.276f,.104f,.097f),water);
        rough=mix(.44f,.19f,water);
        tearView=float3(water,0.f,0.f);
    } else if(rim){
        int side=int(a.bindCm.y<0.f);
        float4 low=lidAt(lids.line[2*side],abs(start.y));
        float4 high=lidAt(lids.line[2*side+1],abs(start.y));
        float fromTop=10.f*(low.z+low.w-start.z);
        float space=10.f*(high.z-high.w-start.z);
        float wet=NellEyeMeniscus(fromTop,space,.5f*fwidth(fromTop));
        rough=mix(.36f,.115f,wet);
        tearView=float3(wet,0.f,0.f);
    } else if(carrionFly){
        float4 skin=ashFinish(p,a.bindCm,uv,V,mat,float2(a.stress),float4(a.exposure),
                              albedo,n,rough,metal,scatter);
        finish=FinishLight{skin.x,skin.y,skin.z,skin.w};
    } else if(cast&&(mat!=34||feature==12)){
        // Use centimetres on the undeformed workpiece. Neither fitting a
        // longer lens nor moving a joint may move a stitch across the cloth.
        float3 q=a.bindCm;
        float2 st=float2(q.y+.417f*q.x,-q.z+.23f*q.x);
        float footprint=max(length(dfdx(q)),length(dfdy(q)));
        float3 bindN=unit(float3(a.restNormal));
        // The fracture tag picks geometry. Keep both sides of an intact
        // crown in the same rest-space glaze, even at the duplicate rim.
        float finishPart=feature==12&&part>=5?4.f:float(part);
        float3 bias=float3(.173f,.681f,.293f)*(float(feature)*.419f+finishPart*.168f);
        float2 patina=st*float2(.012f,.015f)+q.x*.009f;
        float3 stain=tex[12].sample(tile,patina).rgb;
        float3 pebble=tex[13].sample(tile,st*.035f).rgb*2.f-1.f;
        float fleck=clamp((stain.r-stain.b)*2.f+pebble.x*.47f,-.4f,.56f);
        float graze=pow(1.f-saturate(dot(n,V)),3.f);
        if(feature==12){
            float3 scale=restMaterial(tex[23],q,bindN,35.794f,bias.zxy);
            float3 crack=restMaterial(tex[24],q,bindN,24.658f,bias);
            float3 deposit=restMaterial(tex[21],q,bindN,13.429f,bias.yzx);
            float4 f=kilnFinish(int(uv.x+.5f),q,p,scale,crack,deposit,uv.y,footprint,
                                float2(a.stress),float4(a.exposure),part,albedo,rough,n,metal);
            finish=FinishLight{f.x,f.y,f.z,f.w};
            filmCoat=finish.coat>0.f;
        }else if(leaded){
            float3 scales=restMaterial(tex[23],q,bindN,31.78f,bias.yzx);
            float3 scars=restMaterial(tex[24],q,bindN,26.31f,bias.zxy);
            float3 salt=restMaterial(tex[21],q,bindN,17.93f,bias);
            float4 coat;
            float relief=vowFinish(mat,int(uv.x+.5f),uv.y,q,scales,scars,salt,footprint,
                                   albedo,rough,metal,coat);
            n=unit(n-sideGradient(p,n,relief));
            finish=FinishLight{coat.x,coat.y,coat.z,coat.w};
        }else if(feature==2&&mat>=63&&mat<=66){
            float3 scales=restMaterial(tex[23],q,bindN,42.713f,bias.yzx);
            float3 scar=restMaterial(tex[24],q,bindN,36.519f,bias.zxy);
            float3 salt=restMaterial(tex[21],q,bindN,21.47f,bias);
            float grit=fabricThread((mat==66?q.yz:st)*float2(4.179f,2.94f));
            float relief=pillarFinish(mat,int(uv.x+.5f),q,scales,scar,salt,footprint,
                                      float2(a.stress),grit,float4(a.exposure),albedo,rough,metal);
            n=unit(n-sideGradient(p,n,relief));
        }else if(rook){
            float4 f=rookFinish(mat,p,q,uv,V,footprint,float2(a.stress),float4(a.exposure),albedo,rough,n,scatter,metal,warp);
            finish=FinishLight{f.x,f.y,f.z,f.w};
        }else if(feature==22&&mat==43){
            float2 surface=float2(q.y+.31f*q.x,q.z-.24f*q.x);
            float2 dry=workshopField(surface*.076f);
            float2 salt=workshopField(surface*.418f+dry*.49f);
            float nearGlaze=1.f-smoothstep(.228f,.74f,footprint);
            float2 grit=workshopField(surface*1.83f+salt*.77f)*nearGlaze;
            float stressAtEdge=saturate(a.uv.x);
            float worn=smoothstep(.11f,.5f,salt.x+.54f*dry.g+.39f*grit.y);
            float grain=shellLine(.199f*surface+.214f*salt+.147f*dry);
            float aa=clamp(footprint*.134f,.005f,.19f);
            float crazing=(1.f-smoothstep(.004f-aa,.012f+aa,grain))*nearGlaze
                *smoothstep(.032f,.34f,dry.x+.218f*salt.y+.17f*stressAtEdge);
            float scar=smoothstep(.596f,.72f,rough);
            float access=1.f-.57f*scar;
            float polish=(1.f-.44f*worn-.8f*stressAtEdge)*access;
            albedo*=max(.33f,1.f+.139f*dry.x+.108f*salt.y-.19f*worn-.47f*crazing);
            albedo*=float3(1.f,1.f-.052f*worn,1.f-.114f*worn);
            rough=clamp(rough+.094f*worn+.046f*salt.g+.027f*grit.x+.089f*crazing,.236f,.89f);
            n=unit(n-sideGradient(p,n,.071f*grit.x+.061f*salt.x-.097f*crazing));
            scatter=.022f*access;
            finish=FinishLight{.035f,.46f*saturate(polish),.156f+.059f*worn,access};
        }else if(feature==22&&mat==44){
            // A hard vitreous blank, with a permanently fired dark limbus.
            float irisCoverage=saturate(a.uv.x);
            float scuff=smoothstep(.31f,.76f,stain.b+.36f*fleck);
            albedo*=1.f-.21f*scuff*(1.f-irisCoverage);
            rough=clamp(rough+.059f*scuff,.134f,.31f);
            scatter=.013f;
            finish=FinishLight{.039f,.843f-.17f*scuff,.103f+.038f*scuff,1.f};
        }else if(feature==22&&mat==37){
            // The cloth chart is in centimetres. Restore the nap on broad folds
            // and leave the thin strips of tarnished bullion relatively smooth.
            float2 cloth=a.uv;
            float2 twill=cloth*float2(4.76f,6.13f);
            float2 band=1.f-smoothstep(.19f,.51f,fwidth(twill));
            float2 ridge=band*cos(2.f*M_PI_F*twill);
            float2 nap=workshopField(st*.447f+fleck);
            float3 roll=tex[11].sample(tile,cloth/33.f).rgb*2.f-1.f;
            float field=dot(ridge,float2(.036f,.051f));
            float fret=smoothstep(.09f,.56f,nap.y+.23f*fleck);
            float weave=1.f+.113f*nap.x+field+.18f*fleck+.077f*fret;
            albedo*=weave;
            albedo+=graze*float3(.011f,.011f,.013f);
            rough=clamp(rough+.078f*fret-.026f*field,.408f,.933f);
            n=unit(localNormal(p,n,cloth,roll,.149f)-sideGradient(p,n,.068f*field));
        }else if(feature==22&&mat==33){
            float burnish=1.f-smoothstep(.327f,.58f,rough);
            float plane=1.f-smoothstep(.07f,.29f,abs(lidMark-102.f));
            float2 axis=float2(dot(q,float3(.425406f,-.03302f,.90440f)),q.y+.29f*q.x);
            float nearSteel=1.f-smoothstep(.137f,.56f,footprint);
            float2 streak=workshopField(axis*float2(.238f,2.89f)+pebble.xy*.13f)*nearSteel;
            float score=smoothstep(.076f,.33f,streak.y)*plane;
            float oxide=smoothstep(.09f,.487f,fleck+.24f*streak.g)*(1.f-.57f*burnish);
            albedo=mix(albedo*(1.f+.19f*streak.x+.102f*score),float3(.081f,.043f,.026f),oxide*.612f);
            rough=clamp(rough+.097f*oxide-.056f*score,.207f,.78f);
            metal=.716f-.229f*oxide+.163f*burnish;
            n=unit(n-sideGradient(p,n,.101f*streak.x-.189f*score+.19f*oxide));
        }else if(feature==30){
            finish=ferrySurface(p,q,a.uv,float2(a.stress),footprint,mat,part,float4(a.exposure),
                                float2(a.filmSite),albedo,rough,metal,n,scatter);
        }else if(feature==21&&part==3&&lidMark>=359.99f){
            // The jagged cross section of the cranial vault and the
            // gleaming brain have different grain and wetting behaviour.
            float3 bed=restMaterial(tex[23],q,bindN,41.37f,bias.zxy);
            float3 circulation=restMaterial(tex[22],q,bindN,19.71f,bias.yzx);
            if(lidMark>369.9f){
                exposedTissue=PiaLayer;
                float cleft=saturate(uv.x);
                float veil=smoothstep(.257f,.65f,bed.g)*(1.f-.84f*cleft);
                float pool=smoothstep(.39f,.656f,circulation.r+bed.b*.052f);
                albedo*=mix(float3(.938f,.979f,.916f),float3(.673f,.391f,.299f),pool);
                albedo+=veil*float3(.078f,.067f,.058f);
                rough=clamp(rough+.09f*(bed.r-.5f)-pool*.053f,.137f,.39f);
                scatter=.461f;
                n=unit(n-sideGradient(p,n,.226f*bed.b+.139f*circulation.b));
                finish=FinishLight{.033f,.86f-.51f*cleft,.109f+.106f*bed.g,1.f-.52f*cleft};
            }else if(mat==35||abs(362.56f-lidMark)<.703f){
                exposedTissue=abs(lidMark-363.f)<.38f?MarrowLayer:CorticalLayer;
            }else{
                exposedTissue=lidMark==364.f?VesselLayer:MuscleLayer;
                float wet=smoothstep(.289f,.642f,circulation.g+bed.b*.11f);
                albedo*=.66f+.46f*circulation.r;
                rough=clamp(rough-.113f*wet,.18f,.61f);
                scatter=.237f;
                n=unit(n-sideGradient(p,n,.324f*bed.r+.25f*circulation.b));
                finish=FinishLight{.035f,.741f*wet,.166f,.89f};
            }
        }else if(lens){
            float under=feature==21?saturate(lidMark-320.f):
                        feature==23?.84f:.71f;
            float rim=1.f-under;
            finish=FinishLight{.018f,.94f-.27f*rim,.108f+.065f*rim+.058f*smoothstep(.08f,.64f,footprint),1.f};
            scatter=.079f*rim;
            rough=.30f+.099f*rim;
        }else if(raw){
            float3 stratum=restMaterial(tex[21],q,bindN,hand?46.91f:19.73f,bias);
            float3 bruising=restMaterial(tex[22],q,bindN,hand?114.7f:76.13f,bias.yzx);
            // Only thin tissue and the raised cuticle use this field.
            // Keep the full quad for restMaterial's mip derivatives.
            bool cuticle=hand&&mat==39&&a.oil>1.5h;
            float3 fascicles=0.f;
            if(quad_any(mat==40||cuticle))
                fascicles=restMaterial(tex[23],q,bindN,49.32f,bias.zxy);
            float3 sculpture=n, pigment=albedo;
            float volar=0.f;
            finish=damagedSurface(p,q,st,footprint,mat,hand,stratum,bruising,fascicles,albedo,rough,n,scatter);
            if(hand&&mat==39){
                if(cuticle) {
                    float scale=smoothstep(.31f,.65f,stratum.r+.16f*fascicles.r);
                    float torn=tex[21].sample(tile,st*.106f).r;
                    albedo=mix(albedo,pigment*(.72f+.39f*scale+.27f*torn),.59f);
                    n=unit(mix(n,sculpture,.42f)-sideGradient(p,n,1.16f*scale+.84f*torn));
                    rough=.71f+.09f*scale;
                    finish.coat=.045f;
                    scatter=.08f;
                }else if(a.creases.w>=0.h)volar=glabrousFinish(p,a.uv,float4(a.creases),pigment,sculpture,stratum,bruising,
                             saturate(float(a.stress.y)),footprint,float(a.oil),a.n.w,
                             albedo,n,rough,scatter,finish.coat,finish.width);
            }
            float2 stress=saturate(float2(a.stress));
            float compression=smoothstep(.19f,.68f,1.f-stratum.b)*stress.y*(1.f-volar);
            float flare=stress.x*smoothstep(.41f,.69f,bruising.r);
            albedo*=float3(1.f+.116f*flare,1.f-.15f*flare,1.f-.118f*flare);
            albedo*=1.f-.16f*compression;
            n=unit(n-sideGradient(p,n,(hand?-2.3f:-1.12f)*compression));
            rough=max(.18f,rough-.066f*flare);
            if(feature==21&&part==3&&lidMark>=329.999f&&lidMark<=331.001f){
                float w=saturate(lidMark-330.f);
                finish.coat=mix(finish.coat,.92f,w);
                finish.width=mix(finish.width,.148f,w);
                rough=mix(rough,.273f,w);
            }
        }else if(witness){
            // Vesper has his own flush and orbital tints. Preserve those,
            // then add the shared oil, grime and water response below.
            scatter=.39f;
        }else if(living||mat==38){
            creatureSurface(p,q,st,footprint,mat,albedo,rough,n,scatter);
            if(recent&&mat==38){
                float2 grain=workshopField(st*1.43f+.46f*workshopField(st*.244f));
                float near=1.f-smoothstep(.122f,.58f,footprint);
                float worn=smoothstep(.19f,.46f,grain.x+.3f*pebble.y+.44f*fleck)*near;
                albedo*=float3(.969f,.922f,.897f)*(1.f+.296f*grain.y*near-worn*.44f);
                rough=clamp(rough+.145f*worn+.149f*grain.x*near,.31f,.84f);
                n=unit(n-sideGradient(p,n,(.56f*grain.x-.89f*worn)*near));
            }
        }else if(mat==37){
            float2 yarn=(feature==23?st:a.uv)*float2(4.1f,6.9f);
            float2 gate=1.f-smoothstep(.24f,.56f,fwidth(yarn));
            float2 ridge=cos(2.f*M_PI_F*yarn)*gate;
            float relief=dot(ridge,float2(.7f,.3f));
            albedo*=1.f+.33f*fleck+.104f*relief;
            rough=clamp(rough+.055f*fleck-.063f*relief,.41f,.86f);
            n=unit(localNormal(p,n,st,pebble,.19f)-sideGradient(p,n,.019f*relief));
        }else if(mat==36&&feature==23){
            // Faded mourning silk. The long broken twill changes width
            // across the bias cut. Suppress both warp and weft at distance.
            float2 weave=float2(st.x*4.2f, st.y*6.5f+.26f*st.x);
            float2 gate=1.f-smoothstep(.16f,.49f,fwidth(weave));
            float2 rib=sin(2.f*M_PI_F*weave)*gate;
            float narrow=dot(rib,float2(.78f,.22f));
            float nap=(.31f+.69f*saturate(.5f+.43f*pebble.x))*graze;
            float trim=pow(.5f+.5f*cos(1.61f*st.x+.13f*st.y+.15f*fleck),6.f);
            albedo*=1.f+.13f*fleck+.068f*narrow+.082f*trim;
            albedo+=float3(.027f,.031f,.044f)*nap;
            rough=clamp(rough-.096f*nap+.08f*fleck-.065f*narrow,.38f,.81f);
            n=unit(localNormal(p,n,st,pebble,.098f)-sideGradient(p,n,.016f*narrow+.005f*trim));
        }else if(mat==36){
            // A sprig within two intersecting ogees, with a contrasting
            // weft. Broad repeats survive after individual threads minify.
            float2 repeat=st/float2(14.f,21.f);
            float2 cell=fract(repeat+.5f)-.5f;
            float2 xy=abs(cell);
            float2 wave=cos(2.f*M_PI_F*repeat);
            float arch=abs(wave.x+.91f*wave.y);
            float spine=length(float2(10.f*cell.x,3.6f*cell.y));
            float leaf=length(float2(10.f*(xy.x-.141f-.37f*cell.y),5.6f*cell.y));
            float aa=clamp(footprint*.27f,.015f,.72f);
            float braid=1.f-smoothstep(.14f-aa,.14f+aa,arch);
            float flower=1.f-smoothstep(.68f-aa,.68f+aa,min(leaf,spine));
            float raised=saturate(.88f*braid+.79f*flower)*(1.f-smoothstep(1.f,4.5f,footprint));
            float3 silk=tex[10].sample(tile,st/19.f).rgb;
            float3 rib=tex[11].sample(tile,st/19.f).rgb*2.f-1.f;
            albedo*=.96f+1.5f*silk+.27f*fleck;
            albedo+=raised*(.54f*albedo+float3(.036f,.016f,.018f));
            albedo+=float3(.11f,.072f,.112f)*graze;
            rough=clamp(rough-.145f*raised+.06f*fleck,.31f,.81f);
            n=unit(localNormal(p,n,st,rib,.49f)-sideGradient(p,n,raised*6.7f));
        }else if(mat==33){
            // Worn gilt with oxidized recesses and a broad burnished edge.
            float copper=saturate(3.4f*(albedo.r-albedo.b));
            float oxide=copper*smoothstep(.28f,.57f,fleck);
            albedo=mix(albedo*(1.04f-.56f*fleck),float3(.041f,.119f,.106f),.79f*oxide);
            rough=clamp(rough+.19f*fleck+.17f*oxide+.055f*smoothstep(.32f,1.6f,footprint),.25f,.67f);
            metal=.75f-.41f*oxide;
            n=localNormal(p,n,st,pebble,.21f);
        }else{
            // Porous bone, enamel, and dark leather differ in both grain
            // and polish. Deep water colonies also use the organic finish.
            float hide=float(mat==35);
            float chalk=saturate((albedo.r-.21f)*3.f)*(1.f-hide);
            float2 grain=st*.024f;
            float3 pores=tex[15].sample(tile,grain).rgb*2.f-1.f;
            float pit=smoothstep(.1f,.56f,.58f*pores.y+.86f*fleck);
            albedo*=1.07f-(.48f*fleck+.28f*pit)*float3(.79f,1.f,1.17f);
            albedo=mix(albedo,albedo*float3(.57f,.32f,.21f),chalk*pit*.63f);
            rough=clamp(rough+.21f*pit+.077f*fleck,.19f,.82f);
            n=localNormal(p,n,st,mix(pebble*.55f+pores*.45f,pebble,hide),.23f+.2f*hide);
        }
        if(recent&&feature!=30&&(mat==38||mat==35||mat==33)&&!(feature==21&&part==3&&mat==35)){
            if(hand&&mat==35){
                // The intact plate is cloudy keratin. Suppress the
                // underlying leather grain and keep the nail-bed colour.
                albedo=mix(albedo,float3(a.c.rgb),.74f);
                metal=0.f;
                float3 horn=restMaterial(tex[23],q,bindN,46.13f,bias);
                albedo*=.831f+.162f*horn.r+.228f*horn.b;
                rough=clamp(.195f+.274f*horn.g+.104f*horn.b,.231f,.602f);
                n=unit(mix(unit(a.n.xyz),n,.283f)-sideGradient(p,n,1.28f*horn.r-.49f*horn.g+.26f*horn.b));
            }else{
                float3 wear=restMaterial(tex[24],q,bindN,mat==38?29.51f:43.09f,bias);
                brokenCoat(p,wear,mat,unit(a.n.xyz),albedo,rough,n,metal);
            }
        }
        // Surface finish follows the sculpt and pressure solve, before
        // the shared light evaluation. Apply it once to old actors too.
        if(exposedTissue>0||a.section.x>0.h){
            OpenSurface cut=exposedSurface(exposedTissue,float3(a.section));
            float3 source=exposedTissue==PiaLayer?albedo:a.c.rgb;
            openView=float3(cut.coverage*(1.f-cut.mineral),cut.mineral,cut.marrow);
            // The two hands are stored with different suspensions.
            // Undo each rest orientation to align fibres along the wrist.
            float3 axisPoint=hand&&a.creases.w<-.98h?float3(a.creases.xyz):q;
            spaceView=finishTissue(p,axisPoint,unit(a.n.xyz),source,a.n.w,exposedTissue,cut,footprint,
                                   float(a.exposure.x),albedo,n,rough,scatter,finish);
            filmCoat=true;
        }
        bool plate=hand&&mat==35;
        if(exposedTissue==0&&a.tissue!=6.h&&(mat==39||plate||(rook&&(mat==58||mat==59)))){
            FilmRegion region=witness?WitnessFilm:plate?HornFilm:hand?HandFilm:
                              rook?(mat==58?CereFilm:ScaleFilm):OuterFilm;
            float intact=feature==21||rook?smoothstep(.89f,.995f,float(a.filmSite.y)):1.f;
            float gather=hand?max(float(a.filmSite.x),.48f*saturate(float(a.stress.y))):0.f;
            float affinity=witness?.18f:plate?.38f:hand?.59f:rook?.46f:.51f;
            float rain=plate?.68f:hand?.53f:rook?.39f:.48f;
            float lipid=plate?.043f:.096f+.34f*finish.coat;
            residue=laySkinFilm(p,q,bindN,float4(a.exposure),region,skinFamily<0?skinFamily:feature,
                                float2(rain,affinity),lipid,gather,intact,albedo,n);
            if(intact>0.f){
                finishActorFilm(residue,lipid,intact,rough,scatter,finish.coat,finish.width);
                filmCoat=finish.coat>0.f;
            }
        }
    } else if(textile){
        bool silk=mat==3,jac=mat==2;
        float3 cloth=tex[10].sample(tile,uv).rgb;
        float3 nap=tex[27].sample(tile,uv).rgb;
        float3 normal=tex[11].sample(tile,uv).rgb*2.f-1.f;
        float2 rate=jac?float2(196,71):silk?float2(360,42):float2(263,209);
        float yarn=fabricThread(float2(uv.x,1.f-uv.y)*rate);
        float soaked=saturate(float(a.filmSite.x)*(.83f+.27f*nap.g)+
                             .17f*float(a.exposure.z)*smoothstep(.36f,.78f,nap.r));
        float relief=nap.g*.13f*(jac?.43f:.24f)+yarn*(jac?.032f:silk?.016f:.015f)*.185f;
        // Relief follows the deformed weave. Taut threads flatten
        // and reveal less of the wool pile at a grazing angle.
        float compression=clamp(1.f-float(a.stress.x),-.25f,.25f);
        const float4 sewing=float4(a.creases);
        const float tape=float(a.stress.y);
        const auto seam=orra::graph::SeamLight::evaluate({
            sewing.x,sewing.y,sewing.z,sewing.w,tape,compression,soaked});
        const float pileHeight=(1.f+compression*(jac?1.24f:silk?.87f:1.1f))*(1.f-.23f*soaked);
        const auto threads=sampleWeave(weave,uv,jac,silk,lace,pileHeight);
        // The line of constant rail follows the actual dressed strip.
        // On the backing retain the original chart tangent. Take both
        // derivatives before any cap selection, including on a split.
        const bool onCord=a.section.y>0.h;
        const float2 chartSite=float2(onCord?float(a.section.y):uv.y,float(a.section.z));
        const float2 du=dfdx(chartSite),dv=dfdy(chartSite);
        const bool cap=onCord&&du.y==0.f&&dv.y==0.f;
        const float3 along=dfdx(p)*dv.x-dfdy(p)*du.x;
        n=unit(localNormal(p,n,uv,normal,.19f)-clothGradient(p,n,uv,relief*pileHeight,seam.offsetCm,threads));
        float3 axis=cross(n,along);
        float axisLength2=dot(axis,axis);
        // Studio uses a non-colour ARM plate and the luminance of the
        // linear diffuse photo. Carry its weave into all three dry lobes.
        const auto brocade=orra::graph::Brocade::evaluate({
            nap.g,dot(cloth,float3(.2126f,.7152f,.0722f)),.5f+yarn,jac?1.f:0.f});
        float w=brocade.ground;
        float direction=jac?mix(.44f,.17f,w):silk?mix(.68f,.42f,w):mix(.14f,.065f,w);
        direction+=threads.exposed*direction*(1.f-direction);
        // The wide axis of this ellipse is perpendicular to the ply.
        // Loose fibres lower its order. A cut end has no longitudinal return.
        direction+=(1.f-direction)*(.22f*sewing.z+.33f*tape)*(1.f-.66f*sewing.w);
        // Small projected UV areas are valid on piping and thread rods.
        // Normalising these with the world-space epsilon collapses the
        // half-vector's tangent components on close seam views.
        if(!cap&&axisLength2>1.e-19f)warp=float4(axis*rsqrt(axisLength2),direction);
        else warp=float4(unit(cross(n,abs(n.z)<.9f?float3(0,0,1):float3(1,0,0))),0.f);
        rough=jac?mix(.409f,.625f,w):silk?mix(.325f,.47f,w):mix(.569f,.735f,w);
        float pile=jac?mix(.19f,.135f,w):silk?mix(.145f,.092f,w):mix(.114f,.083f,w);
        float3 tint=jac?float3(.51,.56,.74):silk?float3(.83,.43,.47):float3(.91,.76,.56);
        float edge=pow(1.f-saturate(abs(dot(n,V))),mix(5.f,1.6f,jac?.5f:silk?.32f:.62f));
        float base=jac?.29f:silk?.10f:.42f;
        float3 dye=albedo*brocade.pigmentGain*(1.f-.22f*compression);
        dye+=dye*(1.f-saturate(dye))*seam.lift*float3(1.f,.94f,.91f);
        rough+=seam.width;
        // Thread cavities occlude diffuse fill. Keep this independent
        // of the dye, the source lamp colour and existing water routing.
        threadAccess=seam.access;
        fabricAccess=(.68f+.32f*nap.r)*threadAccess;
        albedo=dye*(1.f-.5f*base*base)+sqrt(max(dye,0.f))*tint*pile*edge;
        albedo*=1.f-soaked*(silk?.21f:jac?.33f:.38f);
        rough=mix(rough,max(.192f,rough*(silk?.74f:.62f)),soaked);
        // Pool the lost slope variance equally over the tangential axes.
        const float alpha=rough*rough;
        rough=sqrt(sqrt(min(1.f,alpha*alpha+.5f*threads.variance)));
        if(debugMaterials){
            // Side on textiles shows resolved slopes and the chart ID.
            // Socket shows exposed warp, raw second moment and footprint.
            sideFields=float3(threads.normalized*.125f+128.f/255.f,threads.profile);
            socket=float3(threads.exposed*.5f+128.f/255.f,threads.second,threads.resolved);
        }
        residue.load=float3(soaked,float(a.exposure.y)*lace,float(a.exposure.z)*nap.r);
        chartFields=float3(direction,.5f+yarn,lace);
    } else if(mat==6){
        float3 cloth=tex[12].sample(tile,uv).rgb;
        albedo*=(.66f+cloth)*(1.f-.31f*float(a.filmSite.x));
        rough*=1.f-.27f*float(a.filmSite.x);
        n=localNormal(p,n,uv,tex[13].sample(tile,uv).rgb*2.f-1.f,.32f);
    } else if(jewellery){
        auto polished=settingFinish(mat==8,feature==2,albedo,dfdx(n),dfdy(n));
        rough=polished.width;
        metal=polished.conductor;
        albedo=polished.pigment;
        settingF0=polished.f0;
        foil=polished.back;
    } else if(town&&mat==40&&a.piece.y==13.f){
        float2 duck=uv*1.9f;
        float3 weave=tex[10].sample(tile,duck).rgb;
        float4 nap=tex[27].sample(tile,duck);
        float3 fibres=tex[11].sample(tile,duck).rgb*2.f-1.f;
        albedo*=clamp(.68f+1.39f*dot(weave,float3(.299f,.587f,.114f)),.71f,1.26f)*(.69f+.31f*nap.r);
        rough=clamp(rough+.28f*(nap.g-.51f),.39f,.91f);
        n=quarry::surfaceNormal(n,p,duck,fibres.xy*.56f);
    } else if(town&&(mat==40||mat==43)&&a.piece.y<0.f){
        street::garden(uv*100.f,a.piece.y== -2.f,n,albedo,rough);
    } else if(town&&(mat==42||mat==43||mat==46||mat==47||(mat==40&&a.piece.y==12.f))){
        quarry::finish(p,uv,mat,a.piece.y,a.piece.x,float2(a.filmSite),n,albedo,rough,stockColour,stockRelief,tex[16],tex[17],tex[18],V);
    } else if(mat==7||mat==8||mat==44){
        metal=mat==8?.35f:.82f;
    } else if(mat>=41&&mat<=47&&mat!=45&&!(town&&mat==41&&a.piece.y== -3.f)){
        int idx=mat==42?16:mat==47?18:14;
        float2 st=uv*(mat==42?.4f:.34f);
        float3 texel=tex[idx].sample(tile,st).rgb;
        albedo*=.46f+1.6f*texel;
        if(idx<18)n=localNormal(p,n,st,tex[idx+1].sample(tile,st).rgb*2.f-1.f,.56f);
    } else if(mat==49){
        // Local centimetres along the choir floor. Stagger the end grain.
        // Filter seams before shading so joints remain stable at low angles.
        float plank=floor((uv.y+10.f)/20.f);
        float2 cell=uv/float2(164,20)+float2(fract(.381966f*plank),.5f);
        float2 pitch=max(float2(.001f),fwidth(uv));
        float2 gap=(.5f-abs(fract(cell)-.5f))*float2(164,20);
        float2 seam=1.f-smoothstep(.31f-pitch*.5f,.31f+pitch*.5f,gap);
        float joint=max(seam.x,seam.y);
        float2 st=uv*float2(.0039f,.0062f)+floor(cell)*float2(.4142f,.1725f);
        float3 timber=tex[18].sample(tile,st,gradient2d(dfdx(uv)*float2(.0039f,.0062f),
            dfdy(uv)*float2(.0039f,.0062f))).rgb;
        float age=fract(dot(floor(cell),float2(.173f,.618f)));
        float3 wood=mix(float3(.093f,.043f,.022f),float3(.17f,.091f,.049f),age)*(.48f+1.8f*timber);
        float border=abs(uv.y)-137.f;
        float line=abs(abs(border)-8.f);
        float diamond=abs(fract(uv.x/26.f)-.5f)*13.f+abs(border);
        float width=max(.03f,max(pitch.x,pitch.y));
        float ornament=min(line,abs(diamond-5.f));
        float inlay=(1.f-smoothstep(.67f-.5f*width,.67f+.5f*width,ornament))*
            (1.f-smoothstep(1.3f,5.f,width));
        float lane=1.f-smoothstep(8.f,9.f,abs(border));
        float3 pigment=mix(wood,wood*float3(.26f,.36f,.47f),lane);
        albedo=mix(pigment,float3(.42f,.225f,.071f),inlay)*(1.f-.72f*joint);
        float2 bevel=(1.f-smoothstep(.25f,1.15f,gap))*sign(fract(cell)-.5f);
        n=unit(n+float3(.21f*bevel*(1.f-smoothstep(.5f,2.f,pitch)),0));
        rough=.39f+.12f*age+.19f*joint-.14f*inlay;
        metal=.68f*inlay;
    } else if(mat==48){
        waterFoam=fluidFinish(water,liquidRest,n,albedo,rough,upper?a.bindCm.y-a.piece.y:0.f);
    }
    if(town&&mat==44){
        float2 cm=uv*100.f;
        float footprint=max(length(dfdx(cm)),length(dfdy(cm)));
        street::finishCast(cm,a.piece.y,footprint,albedo,rough,metal,n);
        quarry::oxide(p,uv,a.piece.y,n,albedo,rough,metal,stockColour,stockRelief);
    }
    street::Bed bed;
    const bool laidStone=town&&mat==41&&a.piece.y== -3.f;
    const float2 planX=dfdx(a.planeCm.xy),planY=dfdy(a.planeCm.xy);
    const float bedPitch=town?max(length(planX),length(planY)):0.f;
    if(laidStone){
        bed=street::pavingParallax(uv*100.f,bedPitch,V);
        street::finish(bed,n,albedo,rough,planX,planY,tex[14],tex[15]);
        quarry::fines(uv,bed,n,albedo,rough,stockColour,stockRelief);
    }
    float3 layerEmission=0.f;
    if(town&&mat!=48&&layers.page.count!=0u&&(layers.page.spare[0]!=0u||layers.atlas.town!=0u))
        layerEmission=applySurface(layers,0u,p,unit(a.n.xyz),n,albedo,rough,metal);
    float2 deposit=0.f;
    if(town&&mat!=48&&(laidStone||v.climate.z>0.f||v.climate.w>0.f)){
        const float3 normal=unit(a.n.xyz);
        street_film::Sample water={};
        if(laidStone&&normal.z>.9f)water=street_film::sample(film,p);
        deposit=surfaceWeather(v,maps.weather,districtCover,p,normal,mat,n,albedo,rough,metal,
                               bed,water,medium.scatterIor.w,bedPitch);
    }
    // Keep eye, inner mouth and wet margin on their dedicated optics.
    // Jewellery is sealed. The pile uses its own local absorption and
    // retention. Skin wetness and washout come from the fitted rest map.
    const bool flesh=(face&&mat==11)||fingerSkin;
    const bool dressed=textile||kid||(details&&mat==6);
    const bool sealed=jewellery||nail;
    const bool outer=flesh||dressed||sealed;
    if(outer&&a.exposure.x>0.h){
        const float uptake=dressed?saturate(float(a.filmSite.x)):residue.load.x;
        const float room=flesh?residue.sites.x:(dressed?uptake:.92f);
        const float smoothness=sealed?1.f:flesh?.86f:(mat==3?.77f:mat==6?.63f:.26f);
        worn=mantle::resolve(a.bindCm,p,unit(a.n.xyz),n,float4(a.exposure),room,uptake,
                             sealed?1.f:0.f,smoothness,dressed?1.33f:1.f,tracks,face&&flesh);
        // The steep side obscures the substrate. At the centre light
        // still passes through to the weave, pigment or metal beneath.
        albedo*=1.f-.052f*worn.rim-.035f*worn.area;
    }
    const bool wettedStock=town&&(orra::shore::marked(a.mat,a.reply)||
        (a.mat==44.f&&a.recipients!=0u&&orra::shore::owner(a.reply)==a.recipients));
    const unsigned shoreRecord=wettedStock?liquidIndex(media,float(a.recipients)):0u;
    float contactReturn=0.f;
    if(wettedStock){
        const float width=max(abs(dfdx(p.z)),abs(dfdy(p.z)));
        const float fillIndex=media.records[shoreRecord].scatterIor.w;
        const float extra=shoreFilm(water,p,orra::shore::level(a.reply),unit(a.n.xyz),width,fillIndex,
                                   mat==47,deposit,n,albedo,rough);
        contactReturn=shoreReturn(extra,medium.scatterIor.w,fillIndex);
    }
    MarkPaint contact={};
    if(!town&&(a.recipients & marks.bounds.y)!=0){
        float pitch=max(length(dfdx(a.bindCm)),length(dfdy(a.bindCm)));
        float3 chart=a.actor==2.f&&feature==2?pillarChart(a.bindCm,part):a.bindCm;
        contact=contactPaint(chart,unit(float3(a.restNormal)),pitch,a.recipients,marks,
                             player?-1:feature,mat,textile||mat==37,
                             float(a.exposure.x),albedo,rough,metal,finish);
        n=unit(n-sideGradient(p,n,contact.reliefCm/.013965f));
        if(contact.film>0.f)filmCoat=true;
    }
    float3 f0=(face||fingerSkin)?float3(.08f*optics.y):mix(float3(iris?.023f:finish.fresnel),albedo,metal);
    if(town){
        float liquid=mat==48?1.f:deposit.x;
        float ice=deposit.y;
        // Water displaces the air/material boundary. A porous coating
        // suppresses the base highlight as the liquid film builds up.
        float liquidIor=medium.scatterIor.w;
        float glassIor=medium.glassIor.w;
        float fresnel=(liquidIor-1.f)/(liquidIor+1.f);
        if(mat==45)f0=float3(transport::dielectric(1.f,1.f/glassIor).reflection);
        f0=mix(f0,float3(fresnel*fresnel),liquid*(1.f-metal));
        f0+=contactReturn*(1.f-metal);
        f0=mix(f0,float3(.018f),ice);
    }
    if(textile)f0=float3(.08f*(mat==2?.41f:mat==3?.36f:.29f));
    if(jewellery)f0=settingF0;
    if(worn.area>0.f)f0*=1.f-worn.area*(sealed?.07f:face&&mat==13?.94f:.55f);

    int diagnostic=debugMaterials?int(v.strandLod.y):0;
    if(diagnostic==5&&a.actor>=2.f){rough=.62f;f0=float3(.027f);scatter=0.f;}
    float3 diffuse=diagnostic==5?float3(.36f):albedo*(1.f-metal);
    // Redistribute only the transmitted component. The dry colour,
    // illuminated area, specular lobe and scattering radius are fixed.
    if(worn.focus!=0.f&&diagnostic!=5)diffuse*=1.f+worn.focus;
    if(town&&(mat==48||mat==45)&&diagnostic!=5){
        // Recover the area-weighted diffuse surface from the physical
        // mixture. Uncovered water has no diffuse surface.
        diffuse=waterFoam>0.f?max(float3(0),albedo-(1.f-waterFoam)*a.c.rgb):float3(0);
    }
    float sky=1.f-smoothstep(100.f,410.f,-p.z);
    const auto broadLight=daylight::sample(indirect,heavens,transfer,p,n,town?daylight::receiverOffset(uint(mat),unit(a.n.xyz)):float3(0.f));
    float3 ambient=air::ambient(n.z,v)*daylight::skyReturn(broadLight,v);
    float3 moon=v.moonDirection.xyz;
    float3 transmission=1.f;
    float opposedAccess=1.f;
    if(portrait){
        if(start.z>CrownBaseCm-7.f){
            transmission.x=crownLight(crown,start,local*key);
            if(weights.y>0.f)opposedAccess=crownLight(crown,start,local*opposed);
            transmission.y=crownLight(crown,start,local*moon);
            transmission.z=crownLight(crown,start,local*n);
            if(pane.b>0.f)pane*=crownLight(crown,start,local*windowL);
        }
    }
    float diffuseAccess=(.15f+.85f*transmission.z)*fabricAccess;
    float3 sum=diffuse*ambient*(.18f+.75f*sky)*diffuseAccess;
    if(iris)sum+=irisEnvironment(irisLight,ambient,diffuse,sky*diffuseAccess);
    float open=moonLight(p,n,v,maps,moonDepth,nearMoon)*transmission.y;
    sum*=.68f+.32f*open;
    sum+=diffuse*broadLight.gas*diffuseAccess;
    float fill=saturate(dot(n,moon));
    if(iris)fill=irisCosine(irisLight,moon,fill);
    float3 skyLight=sky*open*v.direct.rgb*fill;
    // Approximate indirect return from the cheek and the lower socket.
    // Vary with actual window and sky access. Keep the wet rim, pigment
    // and direct light out of this adjustment. No exposure floor in shade.
    float3 bounce=0.f;
    if(player&&mat==11){
        float hollow=socket.r*(1.f-.55f*fill);
        float3 source=.31f*pane+.23f*sky*open*v.direct.rgb;
        bounce=diffuse*source*hollow*diffuseAccess;
        sum+=bounce;
    }
    // Broad indirect return from equal-strength lamps at the portrait limit.
    if(portrait)sum+=diffuse*float3(.99,.835,.748)*(.17f*.35f*diffuseAccess*maps.hair.w);
    float3 dermis=sum+skyLight*diffuse;
    if(face){
        // Keep the dry microfilm and actual lamp, sky, shadow and weather
        // separate from the colour that will be diffused across the face.
        float3 transmitted=sky*open*v.direct.rgb*diffuse*(tissueCosine(dot(n,moon),scatter)-fill);
        dermis+=transmitted;
        sum+=transmitted;
        float3 ray=reflect(-V,n);
        float horizon=pow(1.f-saturate(dot(n,V)),5.f);
        float3 facing=mix(f0,float3(1.f),horizon*(1.f-rough));
        float3 field=air::environment(ray,v)*daylight::skyReturn(broadLight,v);
        float share=saturate(optics.z);
        float3 light=mix(ambient,field,.55f+.45f*share);
        sum+=light*sky*diffuseAccess*facing*(1.f-.62f*rough)*(.32f+.68f*open);
    }
    // Light units bake the Lambert factor into diffuse radiance. Apply
    // the matching pi factor to the normalized GGX skin response.
    float3 skySpec=(face||fingerSkin)?M_PI_F*skinReflection(n,moon,V,rough,f0,scatter,epidermalAxis):distribution(n,moon,V,rough+.05f,f0);
    if(textile||plume)skySpec=threadReturn(n,moon,V,rough,f0,warp);
    if(jewellery){
        skySpec=settingReturn(mat==8,n,moon,V,rough+.022f,f0,foil);
        float3 ray=reflect(-V,n);
        float3 ceiling=mix(float3(.044f,.028f,.021f),float3(.176f,.251f,.374f),smoothstep(-.2f,.84f,ray.z));
        float3 fresnel=mix(f0,float3(1.f),pow(1.f-saturate(dot(n,V)),5.f));
        sum+=sky*open*.32f*fresnel*ceiling;
    }
    if(oral||nail)skySpec+=moist.x*distribution(n,moon,V,moist.y,float3(.021f));
    if(raw||glazedCourt||enamel||filmCoat)skySpec+=wetReturn(finish,n,moon,V)*1.86f;
    if(raw){
        // A broad patch of cloud on the illuminated side of the moon.
        // Broken grazing reflections preserve quiet areas of dry tissue.
        float3 ray=reflect(-V,n);
        float width=mix(.14f,.74f,rough);
        float cloud=pow(saturate(dot(ray,moon)),2.f/(width*width));
        float grazing=pow(1.f-saturate(dot(n,V)),4.f);
        float froth=(.014f+.27f*finish.coat+.104f*grazing)*finish.cavity;
        sum+=sky*open*froth*cloud*float3(.371f,.47f,.658f);
    }
    sum+=skyLight*(diffuse+.55f*skySpec);
    if(worn.area>0.f) {
        const float3 ray=reflect(-V,worn.n);
        const float nv=saturate(dot(worn.n,V));
        const float3 fresnel=emitter::schlick(nv,float3(.02037f));
        const float3 outerField=air::environment(ray,v)*daylight::skyReturn(broadLight,v);
        const float access=sky*diffuseAccess*(.30f+.70f*open)*smoothstep(0.f,.16f,nv);
        sum+=access*worn.area*fresnel*mix(outerField,ambient,worn.rough*worn.rough);
        sum+=sky*open*v.direct.rgb*mantle::source(worn,moon,V,.00032f);
    }

    storm::Irradiance beam={};
    if(orraHasDischarge&&v.bolt.w>0.f){
        beam=storm::sampleLight(p,n,v,maps,stroke,districtCover,broadLight.access);
        const float3 axis=v.bolt.xyz;
        float access=1.f;
        if(portrait&&start.z>CrownBaseCm-7.f)access=crownLight(crown,start,local*axis);
        float cosine=saturate(dot(n,axis));
        if(iris)cosine=irisCosine(irisLight,axis,cosine);
        float3 response=distribution(n,axis,V,rough+.05f,f0);
        if(textile||plume)response=threadReturn(n,axis,V,rough,f0,warp);
        if(face||fingerSkin)response=M_PI_F*skinReflection(n,axis,V,rough,f0,scatter,epidermalAxis);
        if(raw||glazedCourt||enamel||filmCoat)response+=wetReturn(finish,n,axis,V)*1.86f;
        float3 direct=beam.key*(cosine*access);
        float3 scattered=diffuse*(direct+beam.skylight*diffuseAccess);
        sum+=scattered+.55f*direct*response;
        if(worn.area>0.f)sum+=access*beam.key*mantle::source(worn,axis,V,.00045f);
        dermis+=scattered;
    }
    if(leaded&&diagnostic!=5)
        sum+=vowLight(n,V,moon,albedo,f0,rough,sky,open,enamel,int(uv.x+.5f)==12);
    if(cast&&feature==12&&diagnostic!=5){
        float3 ray=reflect(-V,n);
        float3 ceiling=mix(float3(.042f,.025f,.019f),float3(.183f,.261f,.39f),smoothstep(-.14f,.634f,ray.z));
        float3 fresnel=mix(f0,float3(1),pow(1.f-saturate(dot(n,V)),5.f));
        sum+=sky*open*ceiling*fresnel*(.21f+.47f*metal)*(1.f-.48f*rough);
        sum*=finish.cavity;
    }
    if(cast&&feature==2&&mat>=63&&mat<=64&&diagnostic!=5){
        float3 ray=reflect(-V,n);
        float horizon=smoothstep(-.47f,.68f,ray.z);
        float width=.21f+.48f*rough;
        float clouds=pow(saturate(dot(ray,moon)),2.f/(width*width));
        float3 source=float3(.29f,.41f,.62f)*sky*(.12f*horizon+.25f*clouds);
        sum+=source*(.25f+.75f*open)*metal*mix(f0,float3(1),
             pow(1.f-saturate(dot(n,V)),5.f));
    }
    // Derivatives must be taken before the shadow or occlusion branch.
    float paneGlint=0.f;
    if(iris){
        float3 ray=reflect(-V,cornea);
        float2 at=(ray.xz*(paneDelta.y/max(.01f,ray.y))-paneDelta.xz)/v.windowTint.w;
        float2 aa=max(1.1f*filmWidth,fwidth(at));
        // Arch, central mullion and two transverse bars of the lancet.
        float top=1.36f+1.5f*sqrt(saturate(1.f-at.x*at.x));
        float2 shape=saturate((float2(1.f-abs(at.x),min(at.y+2.36f,top-at.y)))/aa+.5f);
        float centre=saturate((abs(at.x)-.033f)/aa.x+.5f);
        float bars=saturate((min(abs(at.y+1.02f),abs(at.y-.51f))-.022f)/aa.y+.5f);
        paneGlint=1.55f*corneaMask*step(.01f,ray.y)*shape.x*shape.y*centre*bars;
        // The tear film also sees the changing sky between the sources.
        // Integrate that grazing patch, including the moving fringe and
        // occlusion by the actual upper margin, on the clear film alone.
        float3 wide=skyFilm(ray,moon,filmWidth);
        float3 surroundings=air::environment(ray,v)*daylight::skyReturn(broadLight,v);
        float grazing=pow(1.f-saturate(dot(V,cornea)),5.f);
        float fresnel=.04f+(1.f-.04f)*grazing;
        float aperture=corneaMask*sky*diffuseAccess*mix(.16f,1.f,globeView.r);
        // This convex film sees the same angular sky as the city. Resolve
        // the directional source over the moving cap, never on the iris.
        float image=lampImage(ray,moon,filmWidth);
        float3 surround=surroundings*fresnel+wide*(.36f+.64f*grazing);
        sum+=aperture*(surround*(.22f+.78f*open)+
             image*open*v.direct.rgb*saturate(dot(cornea,moon)));
    }
    if(deferStreetWindow&&v.windowSource.w>0.f&&dot(n,windowL)>0.f){
        paneField=windowLight(p,unit(a.n.xyz),false,v,windowMap,maps,nearWindow);
        pane=v.windowTint.rgb*(paneField.x*paneField.y);
    }
    if(pane.b>0.f){
        float cosine=saturate(dot(n,windowL));
        float3 spec=0.f;
        if(face||fingerSkin){
            // Integrate the narrow reflection at four locations on the
            // actual pane. Give the same total weight to near and far.
            float r=v.windowTint.w;
            for(int i=0;i<4;++i){
                float3 offset=float3((i&1)?.55f:-.55f,0.f,(i&2)?1.15f:-1.15f);
                float3 toPane=unit(paneDelta+r*offset);
                spec+=.25f*M_PI_F*skinReflection(n,toPane,V,rough,f0,scatter,epidermalAxis)*saturate(dot(n,toPane));
            }
            float3 projected=face?tissueCosine(dot(n,windowL),scatter):float3(cosine);
            sum+=pane*diffuse*(projected-cosine);
            dermis+=pane*diffuse*projected;
        }else if(iris){
            cosine=irisCosine(irisLight,windowL,cosine);
            spec=paneGlint*float3(1.32f,1.61f,1.97f);
        }else spec=distribution(n,windowL,V,rough+.06f,f0)*cosine;
        if(textile||plume)spec=threadReturn(n,windowL,V,rough,f0,warp)*cosine;
        if(jewellery){
            // Integrate the moving reflection of this pane over its
            // angular extent. Its measured access and tint apply once.
            spec=0.f;
            for(int i=0;i<4;++i){
                float3 offset=float3((i&1)?.55f:-.55f,0.f,(i&2)?1.15f:-1.15f);
                float3 ray=unit(paneDelta+v.windowTint.w*offset);
                spec+=.25f*settingReturn(mat==8,n,ray,V,rough,f0,foil)*saturate(dot(n,ray));
            }
        }
        if(oral||nail)spec+=moist.x*distribution(n,windowL,V,moist.y,float3(.021f))*cosine;
        if(raw||glazedCourt||enamel||filmCoat)spec+=wetReturn(finish,n,windowL,V)*cosine;
        if(living)dermis+=pane*diffuse*cosine;
        sum+=pane*(diffuse*cosine+spec);
        if(worn.area>0.f){
            float span=emitter::sineSquared(dot(paneDelta,paneDelta),v.windowTint.w*v.windowTint.w);
            sum+=pane*mantle::source(worn,windowL,V,span);
        }
    }
    float2 shadows=0.f;
    if(portrait||diagnostic==25)shadows=gasShadows(p+n*.085f,v,maps,depth,other,gasMap);
    uint2 cells=portrait?uint2(0,6):fine::range(grid,p);
    float bulb=.62f;
    const bool backed=town&&mat==45&&a.piece.x<-.5f;
    const float2 paneFootprint=town?fwidth(float2(a.filmSite)):float2(0.f);
    float3 gasReview=0.f,throughReview=0.f,paneThrough=1.f;
    float reflectConfidence=0.f,transConfidence=0.f,imageShare=0.f;
    float2 virtualMotion=0.f;
    const auto streetLobe=emitter::ggx(rough);
    const float viewCosine=dot(n,V);
    for(uint i=cells.x;i<cells.y;++i){
        uint slot=portrait?maps.lampIDs[i]:uint(fixtureIDs[i]);
        float4 lamp=portrait?v.light[i]:fixtures[slot];
        float3 L=lamp.xyz-p;
        float d2=dot(L,L);L=unit(L);
        const float reach2=float(LightReachCm*LightReachCm);
        if(lamp.w<=0.f||(!portrait&&(d2>=reach2||abs(lamp.z-p.z)>=bake::GasHeightEndCm)))continue;
        const float nl=dot(n,L);
        const float4 optic=portrait?maps.optics[i]:fixture::read(fixtures,maps.fixtureCount,slot);
        const float4 beam=portrait?maps.beam[i]:fixture::direction(fixtures,maps.fixtureCount,slot);
        const float aperture=emitter::sineSquared(d2,optic.w*optic.w);
        // Emission survives a zero projected solid angle. Reject only when
        // the whole source falls below a non-transmitting surface.
        if(!portrait&&mat==45&&d2<2600.f)bulb=max(bulb,.39f+.81f*pow(abs(nl),4.f));
        if(town&&emitter::hidden(nl,aperture))continue;
        float power=bake::gasPower(d2,lamp.w);
        float2 assigned=portrait?float2(i==0,i==1):
            float2(slot==maps.lampIDs[0],slot==maps.lampIDs[1]);
        float2 share=weights*assigned;
        if(!portrait&&diagnostic!=25){
            if(share.x>0.f)shadows.x=shade(p+n*.085f,v.sun,depth,gasMap,slot,lamp.xyz);
            if(share.y>0.f)shadows.y=shade(p+n*.085f,maps.other,other,gasMap,slot,lamp.xyz);
        }
        float direct=dot(share,shadows);
        float residual=1.f-share.x-share.y;
        float outside=1.f;
        if(residual>0.f){
            outside=gas::access(gasMap,slot,p-lamp.xyz);
        }
        float visible=.17f*diffuseAccess*residual*outside+
            dot(share*shadows,float2(transmission.x,opposedAccess));
        float3 tint=fixture::response(optic.xyz,float3(.99,.835,.748));
        if(!portrait){
            power=gasRadiance(d2,abs(lamp.z-p.z),lamp.w);
            visible=.48f*residual*outside+direct;
            tint=optic.xyz;
        }
        if(portrait){
            // Keep gas-light calibration elsewhere in the city. A fixed
            // pool of cooler light displaces some amber fill at Bell.
            float balance=windowLampGain(paneField.x);
            visible*=balance;
        }
        power*=fixture::outgoing(beam,-L);
        if(debugMaterials&&diagnostic==33){
            // Red is statically blocked power, green admitted by static
            // coverage and blue admitted through the live projector.
            float s=power*(town?emitter::project(n,L,V,viewCosine,nl,aperture).diffuse:saturate(nl));
            gasReview+=s*float3(residual*(1.f-outside),residual*outside,direct);
        }
        // A back-facing living surface may still transmit through tissue.
        // Static masonry has no such lobe. Preserve the bulb source above.
        if(town){
            if(visible<=0.f)continue;
            const auto image=emitter::project(n,L,V,viewCosine,nl,aperture);
            const float3 response=diffuse*image.diffuse+.79f*emitter::direct(image,streetLobe,f0);
            sum+=tint*(power*visible)*response;
            continue;
        }
        float3 light=tint*power*visible;
        if(iris)light*=float3(1.f,1.16,1.23);
        float lambert=saturate(nl);
        float3 wrap=mix(float3(lambert),saturate((nl+float3(.58,.28,.16))/float3(1.58,1.28,1.16)),scatter);
        if(face)wrap=tissueCosine(nl,scatter);
        if(enamel&&diagnostic!=5)wrap+=.41f*saturate(-nl)*finish.cavity;
        if(carrionFly&&mat==52)wrap+=.38f*saturate(-nl);
        float3 spec=(face||fingerSkin)?M_PI_F*skinReflection(n,L,V,rough,f0,scatter,epidermalAxis):distribution(n,L,V,rough+.064f,f0);
        if(textile||plume){
            spec=threadReturn(n,L,V,rough,f0,warp);
            wrap+=.115f*lace*saturate(-nl);
        }
        if(oral||nail)spec+=moist.x*distribution(n,L,V,moist.y,float3(.021f));
        if(jewellery)spec=settingReturn(mat==8,n,L,V,rough+clamp(5.f*rsqrt(max(1.f,d2)),.008f,.094f),f0,foil);
        if(raw||glazedCourt||enamel||filmCoat){
            spec+=wetReturn(finish,n,L,V)*1.21f;
            if(lens){
                // The brightest reflected source occupies a small part of
                // the globe, clipped by the actual eyelids and lamp shadow.
                float2 delta=float2(dot(reflect(-V,n)-L,unit(cross(L,float3(0,0,1)))),(reflect(-V,n)-L).z);
                float2 span=clamp(.6f*fwidth(delta),.022f,.171f);
                float2 litArea=saturate((float2(.057f,.092f)-abs(delta))/span+.5f);
                spec+=3.4f*litArea.x*litArea.y*step(.8f,dot(reflect(-V,n),L));
            }
        }
        if(face||living)dermis+=light*diffuse*wrap;
        if(living&&nl<0.f&&direct<.97f&&scatter>0.f){
            float3 through=0.f;
            if(share.x>0.f)through+=share.x*tissueLight(p,sqrt(d2),v.sun,depth);
            if(share.y>0.f)through+=share.y*tissueLight(p,sqrt(d2),maps.other,other);
            float3 transmitted=tint*power*through*sqrt(max(diffuse,0.f))*(-nl)*.52f;
            sum+=transmitted;
            dermis+=transmitted;
        }
        if(iris){
            float3 ray=reflect(-V,cornea);
            float3 horizontal=unit(float3(-L.y,L.x,0));
            float3 vertical=cross(L,horizontal);
            float2 win=float2(dot(ray,horizontal),dot(ray,vertical))*float2(3.9,2.9)+.5f;
            float alignment=dot(ray,L);
            // The reflected panes occupy just a few pixels. Match their mip
            // footprint to the projected cornea and integrate the rim.
            float2 span=clamp(fwidth(win),.5f*filmWidth,.55f);
            float2 area=saturate((.5f-abs(win-.5f))/span+.5f);
            float window=smoothstep(.89f,.91f,alignment)*area.x*area.y;
            float3 pattern=tex[9].sample(chart,win,gradient2d(float2(span.x,0),float2(0,span.y))).rgb;
            float lobe=lampImage(ray,L,filmWidth*.68f);
            wrap=float3(irisCosine(irisLight,L,lambert));
            lambert=saturate(dot(cornea,L));
            // Preserve sharp response over the corneal cap. The sclera
            // only reflects a broader source. Keep a pane off the white.
            float irisWeight=globeView.r;
            spec=spec*.08f+corneaMask*(window*pattern*1.38f*irisWeight+float3(2.32f,2.61f,2.94f)*lobe);
        }
        sum+=light*(diffuse*wrap+(iris?1.2f:.79f)*spec*lambert);
        if(worn.area>0.f)sum+=light*mantle::source(worn,L,V,aperture);
    }
    if(!portrait){
        // Grazing light from the sky separates the hem and the upper
        // silhouette even when the diffuse colour is very dark.
        float edge=pow(1.f-saturate(dot(n,V)),3.f);
        float access=(raw||feature==12)?finish.cavity*open:threadAccess;
        // Split the broad, reflected sky from the directional key.
        // Even a dark dielectric returns sky at grazing incidence. Rough
        // surfaces retain a broad lobe instead of acquiring a sharp rim.
        if(!recent&&!jewellery){
            float3 reflected=reflect(-V,n);
            float nv=saturate(abs(dot(n,V)));
            float r=saturate(rough);
            float3 F=textile?wovenSkyReturn(n,V,nv,r,f0,warp):
                             mix(f0,max(f0,float3(1.f-r)),pow(1.f-nv,5.f));
            float3 field=air::environment(reflected,v);
            if(orraHasDischarge&&v.bolt.w>0.f&&r<.48f)
                field+=storm::channel(p,reflected,r*r,v,maps)*(1.f-smoothstep(.34f,.48f,r));
            float3 low=mix(float3(.118,.155,.218),float3(.76,.923,1.26),v.climate.x);
            float3 returning=sky*(.58f+.42f*open)*access*mix(field,low,r*r);
            if(town&&diagnostic!=5){
                const bool waterSurface=mat==48, glass=mat==45;
                // Ignore the original top, including a shallow one. Always
                // preserve the static bed, walls and immersed structures.
                const float restZ=upper?a.bindCm.z:INFINITY;
                const bool clear=waterSurface||glass;
                // Fade the finite query volume in world space, independently
                // of view angle or whether a hit would be on screen.
                float range=1.f-smoothstep(2200.f,RayReceiverCm,length(eye-p));
                float wet=deposit.x*(1.f-smoothstep(.23f,.42f,r));
                float strength=range*(clear?1.f:mat==44?1.f-smoothstep(.28f,.52f,r):wet);
                float3 N=dot(n,V)>=0.f?n:-n;
                float3 plane=unit(a.n.xyz);
                if(dot(plane,V)<0.f)plane=-plane;
                // A shading normal may reflect below the actual surface.
                float planeCos=dot(reflected,plane);
                if(planeCos<.001f)reflected=unit(reflected+(.001f-planeCos)*plane);
                const float nearCm=.018f, limit=3150.f;
                float3 trans=0.f;
                if(clear){
                    float eta=1.f/(waterSurface?medium.scatterIor.w:medium.glassIor.w);
                    auto face=transport::dielectric(nv,eta);
                    float3 T=unit(-eta*V+(eta*nv-face.cosT)*N);
                    float3 transmitted=1.f-face.reflection;
                    F=float3(face.reflection);
                    float chord=0.f;
                    if(glass){
                        chord=medium.bedThickness.w/max(.02f,face.cosT);
                        float3 oneWay=exp(-medium.glassIor.rgb*chord);
                        transmitted=secondary::paneWeights(oneWay,face.reflection,F);
                        // A parallel slab leaves the rear interface along -V.
                        paneThrough=transmitted;
                        if(backed){
                            const float3 overcast=sky*ambient*(.68f+.32f*open);
                            const float2 aperture=float2(a.filmSite);
                            const float3 outward=unit(a.n.xyz);
                            float interiorDepthCm=0.f;
                            trans=transmitted*casement::interiorDepth(uint(-a.piece.x),a.piece.y,aperture,
                                    paneFootprint,a.c.rgb,a.c.w,V,outward,overcast,interiorDepthCm);
                            if(interiorDepthCm>.5f){
                                const float3 interiorPt=engine::render::parallax::virtualInteriorPoint(p,V,outward,interiorDepthCm);
                                const float4 prevRoom=v.prev.clip*float4(interiorPt+v.originDelta.xyz,1.f);
                                const float transLuma=dot(trans,float3(.2126f,.7152f,.0722f));
                                const float surfLuma=dot(sum+F*returning,float3(.2126f,.7152f,.0722f));
                                if(prevRoom.w>cameraNearCm(v.prev.clip)&&transLuma>1e-5f){
                                    virtualMotion=velocity(prevRoom,a.clip,v);
                                    imageShare=smoothstep(.15f,.75f,transLuma/max(1e-5f,transLuma+surfLuma));
                                }
                            }
                        }else if(a.c.w<=0.f){
                            float3 background=air::environment(-V,v)*(.18f+.82f*sky);
                            if(orraHasDischarge&&v.bolt.w>0.f)background+=sky*storm::channel(p,-V,r*r,v,maps);
                            if(orraRaysEnabled&&range>0.f){
                                float3 exit=p+T*chord;
                                auto h=orraTrace(ORRA_RAY_SCENE,exit,-V,nearCm,limit);
                                if(h.valid){
                                    float3 lit=secondary::radiance(h,-V,r*r,medium,v,maps,moonDepth,nearMoon,windowMap,
                                        nearWindow,indirect,transfer,heavens,grid,fixtureIDs,fixtures,gasMap,stroke,districtCover);
                                    transConfidence=range*(1.f-smoothstep(.68f*limit,limit,h.distanceCm));
                                    background=mix(background,air::path(lit,exit,h.position,v,false),transConfidence);
                                }
                            }
                            trans=transmitted*background;
                        }
                    }else{
                        // Depth is authored per water surface including the 1 mm
                        // film over the drains, outside the active fluid cells.
                        const float depthCm=max(0.f,upper?a.bindCm.y:a.piece.y);
                        const auto leg=orra_ray::bedInterval(depthCm,-T.z,limit);
                        float3 bed=medium.bedThickness.rgb,submerged=0.f;
                        float travel=depthCm;
                        if(orraRaysEnabled&&range>0.f&&leg.y>leg.x){
                            auto h=orraTrace(ORRA_RAY_SCENE,p,T,leg.x,leg.y,restZ);
                            if(h.valid&&h.material!=48u){
                                transConfidence=range;
                                travel=mix(depthCm,min(depthCm,-T.z*h.distanceCm),range);
                                bed=mix(bed,h.base,range);
                                submerged=range*secondary::emission(h,r*r*h.distanceCm);
                            }
                        }
                        float3 scatterLight=(.18f+.75f*sky)*ambient+broadLight.gas;
                        F*=1.f-waterFoam;
                        trans=(1.f-waterFoam)*transmitted*secondary::river(bed,travel,T,a.c.rgb,scatterLight,sky*open,submerged,medium,v,
                            beam);
                    }
                }
                // The scene query looks through the off-screen half-space
                // too. A miss retains the convolved atmosphere. The direct
                // sun, gas and window lobes above remain separate.
                if(orraRaysEnabled&&strength>0.f){
                    auto h=orraTrace(ORRA_RAY_SCENE,p+plane*nearCm,reflected,nearCm,limit,restZ);
                    if(h.valid){
                        float3 lit=secondary::radiance(h,reflected,r*r,medium,v,maps,moonDepth,nearMoon,windowMap,
                            nearWindow,indirect,transfer,heavens,grid,fixtureIDs,fixtures,gasMap,stroke,districtCover);
                        auto result=secondary::reflectField(h,p,N,returning,air::path(lit,p,h.position,v,false),strength,r,limit);
                        returning=result.light;
                        reflectConfidence=result.weight;
                        // Use the virtual reflected image for a dominant,
                        // narrow lobe. Wider or mixed footprints retain the
                        // physical surface velocity. Reject invalid history.
                        float4 prevImage=v.prev.clip*float4(result.virtualPoint+v.originDelta.xyz,1.f);
                        float highlight=dot(F*returning,float3(.2126f,.7152f,.0722f));
                        float rest=dot(sum+trans,float3(.2126f,.7152f,.0722f));
                        if(prevImage.w>cameraNearCm(v.prev.clip)&&highlight>rest&&r<.28f){
                            float w=smoothstep(.5f,.91f,highlight/max(.00001f,highlight+rest));
                            virtualMotion=velocity(prevImage,a.clip,v);
                            imageShare=w*result.weight*(1.f-smoothstep(.13f,.28f,r));
                        }
                    }
                }
                if(debugMaterials&&diagnostic==37)throughReview=trans;
                if(debugMaterials&&diagnostic==36)
                    throughReview=float3(reflectConfidence,transConfidence,strength*(1.f-reflectConfidence));
                sum+=trans;
            }
            if(debugMaterials&&diagnostic==38)throughReview=F*returning;
            sum+=F*returning;
        }
        // The fibre sheen and the integrated thread return already carry
        // the rim. Avoid a second, unoccluded blue highlight on cloth.
        if(!textile&&(!town||(mat!=48&&mat!=45)))sum+=sky*edge*fill*access*float3(.032,.062,.103);
        if(recent){
            // Broad secondary return from the cold upper sky. Its arc
            // breaks as the surface turns and sinks below the horizon.
            float3 ray=reflect(-V,n);
            float horizon=smoothstep(.14f,.81f,ray.z);
            float strength=raw?finish.coat*(.108f+.41f*edge):metal*.43f+.12f*edge;
            if(lens){
                float3 reflection=unit(float3(-.342f,.52f,.78f));
                float skyPanel=smoothstep(.91f,.992f,dot(ray,reflection));
                sum+=sky*open*skyPanel*float3(.057f,.077f,.102f);
            }
            sum+=sky*open*strength*horizon*float3(.11f,.16f,.205f);
        }
    }
    if(mat==45&&!backed&&a.c.w>0.f){
        // Lead strips occlude the panes at a different spatial scale
        // from the broad interior glow and subtle waviness of the glass.
        // Use exact analytic periodic box integrals so distant mullions never shimmer.
        float2 pane=uv*float2(2.2f,2.6f);
        float2 aa=max(.001f,fwidth(pane));
        float leadX=casement::stripes(pane.x+.5f+bake::LeadHalfWidth,aa.x,2.f*bake::LeadHalfWidth);
        float leadY=casement::stripes(pane.y+.5f+bake::LeadHalfWidth,aa.y,2.f*bake::LeadHalfWidth);
        float mullion=leadX+leadY-leadX*leadY;
        float convection=bake::ConvectionMean+.19f*sin(uv.x*2.8f+uv.y*.5f)+.09f*cos(uv.y*4.2f);
        float grit=bake::GritMean+.06f*sin(uv.x*36.f+cos(uv.y*50.f));
        float glow=a.c.w<bake::BulbThreshold?convection*grit*(1.f-bake::LeadOpacity*mullion):bulb*grit;
        const uint linked=(town&&a.piece.y<0.f)?uint(.5f-a.piece.y):0u;
        glow*=fixture::serviceGain(fixtures,maps.fixtureCount,maps.serviceOffset,linked);
        sum+=a.c.rgb*a.c.w*glow*paneThrough;
    }else if(!player&&!hand&&!backed&&diagnostic!=5){
        sum+=(feature==12?albedo:a.c.rgb)*a.c.w;
    }
    if(cast&&feature==23&&diagnostic!=5){
        float hem=saturate(a.uv.x);
        float graze=pow(1.f-saturate(abs(dot(n,V))),3.f);
        float cold=saturate(.12f+.58f*hem+.38f*graze);
        float tone=dot(sum,float3(.22f,.68f,.10f));
        sum=mix(sum,float3(.68f,.956f,1.11f)*tone,.28f+.51f*hem);
        sum+=float3(.014f,.034f,.046f)*cold*(.41f+graze);
    }
    if(cast&&a.ashCm<12.f&&diagnostic!=5){
        float burn=1.f-smoothstep(0.f,11.f,a.ashCm);
        float ember=1.f-smoothstep(0.f,2.7f,a.ashCm);
        sum=mix(sum,float3(.012f,.003f,.005f),burn)
          +float3(.64f,.109f,.029f)*ember*(.54f+.29f*sin(1.63f*a.bindCm.y+1.07f*a.bindCm.z));
    }
    if(cast&&a.reply>0.f&&diagnostic!=5){
        // Light runs through the turned lips of the bell. Preserve the
        // shadows between flutes even at the peak of the response.
        float z=a.bindCm.z;
        float lip=min(abs(z-92.7f),min(abs(z-101.f),abs(z-114.f)));
        float width=clamp(fwidth(z)*.55f,.05f,1.7f);
        float band=1.f-smoothstep(.83f-width,.83f+width,lip);
        float edge=pow(1.f-saturate(dot(n,V)),2.f);
        sum+=a.reply*(.13f+1.33f*band+.79f*edge)*albedo*float3(1.35f,1.1f,.86f);
    }
    sum+=layerEmission;
    if(fibre&&a.c.w>=0.f)sum*=.58f;
    if(maps.kiln.bounds.w>0.f&&diagnostic==0){
        float cloud=kilnSteam(eye,p,V,maps.kiln);
        sum=mix(sum,float3(.163f,.197f,.233f)+.088f*skyLight,cloud);
    }
    Surface o;
    // Associated weights keep non-skin MSAA samples out of diffusion,
    // including partial coverage along the lashes and at the lips.
    o.skinLight=(face||living||fingerSkin||nail)?half4(half3(mist(dermis,p,v)*scatter),half(scatter)):half4(0);
    // Eye/socket visibility is already integrated over its own horizon.
    // A small negative tag excludes it from a second, screen-wide AO pass.
    o.color=half4(half3(clamp(mist(sum,p,v),0.f,24.f)),half(iris||rim||(fibre&&a.c.w<-.5f)?-.01f:scatter));
    // Diffusion already carries the exact same associated weight in skinLight.a.
    // Use the spare copy for the two primitive populations at an MSAA edge.
    // Leave ocular exclusions, unrelated actors and raw inspection planes alone.
    const int coverageMode=int(v.strandLod.y);
    if(player&&(coverageMode==0||(coverageMode>=4&&coverageMode<=9))&&
       o.color.a>=0.h&&o.color.a==o.skinLight.a)
        o.color.a=(face||fingerSkin||nail)?-16.h:-144.h;

    if(diagnostic==1){
        o.color=half4(half3(fract(float3(.312,.437,.173)*float(mat))),0);
    }else if(diagnostic==2)o.color=half4(half3(.5f+.5f*n),0);
    if(diagnostic==10)o.color=half4(half3(optics),0);
    if(diagnostic==11)o.color=half4(half3(chartFields),0);
    // On the garment, diffuse inspects the seat, crown and cord.
    // Specular shows wear, tape and signed compression around half grey.
    if(diagnostic==12)o.color=face?half4(half3(dermis),0):
                                textile?half4(a.creases.xyz,0):half4(0);
    if(diagnostic==13)o.color=face?half4(half3(max(sum-dermis,0.f)),0):
                                textile?half4(a.creases.w,a.stress.y,saturate(.5h+2.h*(1.h-a.stress.x)),0):half4(0);
    if(diagnostic==14)o.color=portrait?half4(half3(transmission),0):half4(0);
    if(diagnostic==15)o.color=half4(half3(pane),0);
    if(diagnostic==16)o.color=half4(half3(paneField.y),0);
    if(diagnostic==17)o.color=half4(half3(sideFields),0);
    if(diagnostic==18)o.color=half4(half3(albedo),0);
    // Compare the submitted fan, raster triangle and material separately.
    // Orient the geometric normal towards the lens for two-sided panels.
    if(diagnostic==40)o.color=half4(half3(.5f+.5f*unit(a.n.xyz)),0);
    if(diagnostic==41){
        const float3 faceN=unit(cross(dfdx(p),dfdy(p)));
        o.color=half4(half3(.5f+(dot(faceN,V)<0.f?-.5f:.5f)*faceN),0);
    }
    if(diagnostic==39)o.color=half4(half3(rough,dot(f0,float3(1.f/3.f)),metal),0);
    if(diagnostic==19)o.color=half4(half3(socket),0);
    if(diagnostic==20)o.color=half4(half3(marginView),0);
    if(diagnostic==21)o.color=half4(half3(tearView),0);
    if(diagnostic==22)o.color=half4(half3(globeView),0);
    if(diagnostic==24)o.color=half4(half3(bounce),0);
    if(diagnostic==25)o.color=half4(half3(dot(weights,shadows),open,paneField.y),0);
    if(diagnostic==26||diagnostic==27){
        // Use only the actual posed normal. Bypass every skin texture,
        // tone curve, contact stain and the exhibition light rig.
        float3 w=unit(a.n.xyz);
        float3 up=float3(0,0,1);
        float3 f=V;
        float3 right=unit(cross(f,up));
        float3 high=unit(.64f*f-.71f*right+.89f*up);
        float3 edge=unit(-.69f*f+.53f*up+.88f*right);
        float clay=.072f+.54f*saturate(dot(w,high))+.194f*saturate(dot(w,edge))+
                     .089f*saturate(dot(w,f));
        float tone=diagnostic==26?clay:.009f;
        o.color=half4(half3(a.actor>=2.f&&recent?tone:diagnostic==26?.034f:.84f),0);
    }
    if(diagnostic==28)o.color=half4(half3(residue.load),0);
    if(diagnostic==29)o.color=half4(half3(residue.sites),0);
    if(diagnostic==30)o.color=half4(half3(openView),0);
    if(diagnostic==31)o.color=half4(half3(spaceView),0);
    if(diagnostic==32)o.color=half4(half3(contact.body,contact.open,contact.film),0);
    if(diagnostic==33)o.color=half4(half3(gasReview/(1.f+gasReview)),0);
    if(diagnostic==34)o.color=half4(half3(float3(deposit,town?shelter::exposure(districtCover,p,unit(a.n.xyz)):0.f)),0);
    if(diagnostic==35)o.color=half4(half3(4.f*broadLight.gas),0);
    if(diagnostic==46)o.color=wettedStock?
        half4(shoreRecord&&shoreRecord<LiquidFillFirst?0.h:1.h,shoreRecord?1.h:0.h,half(media.records[shoreRecord].scatterIor.w-1.f),0.h):
        half4(0.h);
    if(diagnostic==45)o.color=basin?
        half4(physicalMedium&&physicalMedium<LiquidFillFirst?0.h:1.h,physicalMedium?1.h:0.h,half(medium.scatterIor.w-1.f),0.h):
        half4(0.h);
    if(diagnostic==44)o.color=half4(broadLight.access,broadLight.skyMean,daylight::skyReturn(broadLight,v),0);
    if(diagnostic>=36&&diagnostic<=38)o.color=half4(half3(throughReview),0);
    if(diagnostic==23){
        // Velocity uses the pixel centre, even at a partially covered
        // triangle. Recover that depth from reciprocal W instead of the
        // material centroid. Keep the pivot offset for binary16 precision.
        float d=a.actor>=2.f?1.f/a.clip.w-(v.now.clip*float4(a.bindCm,1.f)).w:0.f;
        // Negative group codes are private to this diagnostic resolve.
        // Display conversion clamps them to the original zero blue.
        half label=a.actor==1.f?-1.h:a.actor>=2.f?-half(2.f+max(0.f,a.piece.y)):0.h;
        o.color=half4(a.actor==2.f?1.h:0.h,a.actor==3.f?1.h:0.h,label,half(d));
    }
    float2 surfaceMotion=velocity(a.prev,a.clip,v);
    // A newly exposed upper surface cannot inherit the dry stone's colour.
    // One velocity can only reproject one layer. A newly exposed or
    // covered cap has no shared history with the surface that it replaced.
    o.motion=(a.actor==3.f||(upper&&a.bindCm.x<=0.f)||worn.change>.28f)?half2(layer_history::unpairedSurface()):half2(mix(surfaceMotion,virtualMotion,imageShare));
    return o;
}

struct Fibre {
    float4 clip [[position]];
    float4 prev;
    float4 color;
    float3 tangent;
    float4 attributes;
};
// The same two poses drive all three specializations. The fitted groups
// are stable across frames and every branch keeps the original tangents.
constant uint ribbonMode [[function_constant(0)]];
inline Fibre ribbonEdge(uint id,const device FibreKnot *knots,
                    constant View& v,const device float4 *dyes,
                    constant TemplePose& looseNow,
                    constant TemplePose& loosePast,
                    constant CrownPair& crownNow,
                    constant CrownPair& crownPast,
                    const device uint* guides,
                    const device StrandFrame* currentGuide,
                    const device StrandFrame* priorGuide) {
    FibreKnot k=knots[id>>1];
    float4 dye=dyes[fibreDye(k.dyeAndRoot)];
    const uint bank=templeBank(k.dyeAndRoot);
    const float arc=templeArcCm(k.dyeAndRoot);
    const bool brow=fibreVariant(k.dyeAndRoot);
    const uint attachment=guides[id>>1];
    float signX=(id&1)?1.f:-1.f;
    M4 head=v.now.model*v.now.bones[2];
    M4 past=v.prev.model*v.prev.bones[2];
    FibreSite rest={k.p.xyz,float3(k.tangent[0],k.tangent[1],k.tangent[2])};
	FibreSite current = poseFibre( ribbonMode, bank, arc, brow, nellContactShape(), rest, attachment,
								   currentGuide, looseNow, crownNow, k.p.w );
	FibreSite prior = poseFibre( ribbonMode, bank, arc, brow, nellContactShape(), rest, attachment, priorGuide,
								 loosePast, crownPast, k.p.w );
	float4 p=head*float4(current.p,1);
    float4 before=past*float4(prior.p,1);
    float3 tangent=unit((head*float4(current.tangent,0)).xyz);
    float3 view=v.now.eyes.xyz-p.xyz;
    float3 width=unit(cross(view,tangent));
    float4 clip=v.now.clip*p;
    float pitch=max(.00001f,clip.w/v.now.eyes.w);
    uint group=uint(dye.w);
    float radius=k.p.w*v.radius[group];
    float halfPixel=group==1u?.94f:.68f;
    float r=max(halfPixel*pitch,radius);
    float3 edge=signX*r*width;
    Fibre o;
    o.clip=v.now.clip*(p+float4(edge,0));
    float3 oldT=unit((past*float4(prior.tangent,0)).xyz);
    float4 prevClip=v.prev.clip*before;
    float oldRadius=k.p.w*v.priorRadius[group];
    float oldR=max(halfPixel*prevClip.w/v.prev.eyes.w,oldRadius);
    float3 oldEdge=signX*oldR*unit(cross(v.prev.eyes.xyz-before.xyz,oldT));
    o.prev=v.prev.clip*(before+float4(oldEdge,0));
    // Explicitly dyed NL01 and free roots have no Cycles random input.
    // A true Q16 zero on a sampled shaft has a distinct, nonzero code.
    float code=fract(dye.w)*131072.f;
    float coordinate=code>0.f?(code-1.f)/65535.f:.5f;
    auto optic=orra::graph::FibreProfile::evaluate({
        .1f/pitch,coordinate,code>0.f&&group==1u?1.f:0.f});
    o.color=float4(dye.rgb,group==1u?1.f:0.f);
    o.tangent=tangent*optic.moment;
    o.attributes=float4(radius/r,signX,-optic.sigma,clip.w);
    return o;
}
vertex Fibre strandPacked(uint id[[vertex_id]],const device FibreKnot *knots[[buffer(0)]],
                    constant View& v[[buffer(1)]],const device float4 *dyes[[buffer(2)]],
                    constant TemplePose& looseNow[[buffer(3)]],
                    constant TemplePose& loosePast[[buffer(5)]],
                    constant CrownPair& crownNow[[buffer(6)]],
                    constant CrownPair& crownPast[[buffer(7)]],
                    const device uint* guides[[buffer(4)]],
                    const device StrandFrame* currentGuide[[buffer(8)]],
                    const device StrandFrame* priorGuide[[buffer(9)]]) {
    return ribbonEdge(id,knots,v,dyes,looseNow,loosePast,crownNow,crownPast,guides,currentGuide,priorGuide);
}
// Read the actual current and previous ribbon edges from the same specialization.
struct RibbonProbe {float4 clip,prev,tangent,color,attributes;};
kernel void sampleFibre(uint index[[thread_position_in_grid]],
                    const device uint* selection[[buffer(10)]],
                    device RibbonProbe* out[[buffer(11)]],const device FibreKnot *knots[[buffer(0)]],
                    constant View& v[[buffer(1)]],const device float4 *dyes[[buffer(2)]],
                    constant TemplePose& looseNow[[buffer(3)]],
                    constant TemplePose& loosePast[[buffer(5)]],
                    constant CrownPair& crownNow[[buffer(6)]],
                    constant CrownPair& crownPast[[buffer(7)]],
                    const device uint* guides[[buffer(4)]],
                    const device StrandFrame* currentGuide[[buffer(8)]],
                    const device StrandFrame* priorGuide[[buffer(9)]]) {
    Fibre f=ribbonEdge(selection[index],knots,v,dyes,looseNow,loosePast,crownNow,crownPast,guides,currentGuide,priorGuide);
    out[index]=RibbonProbe{f.clip,f.prev,float4(unit(f.tangent),length(f.tangent)),f.color,f.attributes};
}
// Four fitted cross-sections define each curved eyebrow. Use a continuous
// whisker tangent through the cuts. The root is always the measured root.
struct TinyCurve { float3 p,axis; float radius; };
struct ThreadPoint { float3 p; float r; };
inline ThreadPoint browSection(const device BrowThread& threadData,uint row,
                                const device SubmittedSite* skin,bool old) {
    float3 ring[4],p=0.f;
    for(uint k=0;k<4;k++){
        const device SubmittedSite& section=skin[threadData.cut[row][k]];
        ring[k]=old?section.prior.xyz:section.world.xyz;
        p+=.25f*ring[k];
    }
    float variance=0.f;
    for(uint k=0;k<4;k++) variance+=dot(ring[k]-p,ring[k]-p);
    return {p,.5f*sqrt(variance)*threadData.dye.w};
}
inline float3 hermiteCurve(float3 a,float3 b,float3 c,float3 d,float t) {
    const float3 m=.5f*(c-a),n=.5f*(d-b),e=c-b;
    return b+t*(m+t*(3.f*e-2.f*m-n+t*(m+n-2.f*e)));
}
inline float3 hermiteAxis(float3 a,float3 b,float3 c,float3 d,float t) {
    const float3 m=.5f*(c-a),n=.5f*(d-b),e=c-b;
    return m+t*(2.f*(3.f*e-2.f*m-n)+3.f*t*(m+n-2.f*e));
}
inline TinyCurve browCurve(const device BrowThread& hair, const device SubmittedSite* skin,
                         float4x4 head, uint station,bool old){
    ThreadPoint cuts[4];
    for(uint j=0;j<4;j++)cuts[j]=browSection(hair,j,skin,old);
    uint i=min(station/4,2u);
    float s=float(station)*.25f-float(i),u=float(station)/12.f;
    const float3 a=i?cuts[i-1].p:2.f*cuts[0].p-cuts[1].p;
    const float3 b=cuts[i].p,c=cuts[i+1].p;
    const float3 d=i<2?cuts[i+2].p:2.f*cuts[3].p-cuts[2].p;
    const float3 n=unit((head*float4(hair.root.xyz,0)).xyz);
    const float3 g=unit((head*float4(hair.root.w,0,1,0)).xyz);
    const float3 up=unit(g-n*dot(n,g));
    const float4 wave=hair.wave;
    const float3 turn=up*wave.y+n*wave.z;
    const float3 arch=4.f*wave.x*n;
    const float3 reach=hermiteCurve(a,b,c,d,s)-cuts[0].p;
    const float3 p=cuts[0].p+reach*wave.w+arch*u*(1.f-u)+turn*u*u;
    const float3 tangent=3.f*hermiteAxis(a,b,c,d,s)*wave.w+arch*(1.f-2.f*u)+turn*(2.f*u);
    float width=mix(cuts[i].r,cuts[i+1].r,s);
    return {p,unit(tangent),width};
}
// A complete octagonal swept section at every station. Maintain the
// same material angle on the previous frame. Subpixel tubes occupy a
// minimum sample footprint with optical depth proportional to diameter.
inline float4 browRing(TinyCurve cut,float4x4 head,float4x4 clip,float4 eyes,
                       float3 root,float2 turn,thread float2& optical) {
    const float3 n=(head*float4(root,0.f)).xyz;
    const float3 b=unit(cross(cut.axis,n));
    const float3 across=unit(cross(b,cut.axis));
    const float3 normal=turn.x*across+turn.y*b;
    const float3 gaze=eyes.xyz-cut.p;
    const float depth=(clip*float4(cut.p,1.f)).w;
    const float span=max(.73f*depth/eyes.w,cut.radius);
    optical=float2(cut.radius/max(span,.00001f),dot(normal,unit(cross(gaze,cut.axis))));
    return clip*float4(cut.p+span*normal,1.f);
}
inline Fibre browPoint(uint id,const device BrowThread& hair,constant View& v,
                       const device SubmittedSite* skin) {
    const uint section=id/8;
    const float phi=float(id%8)*.7853981633974483f;
    const float2 turn=float2(cos(phi),sin(phi));
    const float4x4 a=v.now.model*v.now.bones[2],b=v.prev.model*v.prev.bones[2];
    TinyCurve now=browCurve(hair,skin,a,section,false),last=browCurve(hair,skin,b,section,true);
    float2 opt,prior;
    Fibre o;
    o.clip=browRing(now,a,v.now.clip,v.now.eyes,hair.root.xyz,turn,opt);
    o.prev=browRing(last,b,v.prev.clip,v.prev.eyes,hair.root.xyz,turn,prior);
    const float access=.58f+.55f*smoothstep(0.f,.78f,float(section)/12.f);
    o.color=float4(hair.dye.xyz*access,0.f);
    o.attributes=float4(opt,2.f,o.clip.w);
    o.tangent=now.axis;
    return o;
}
vertex Fibre browFibre(uint id[[vertex_id]],uint instance[[instance_id]],
                       const device BrowThread* hair[[buffer(0)]],constant View& v[[buffer(1)]],
                       const device SubmittedSite* skin[[buffer(2)]]){
    return browPoint(id,hair[instance],v,skin);
}
inline TinyCurve downCurve(DownThread root,const device SubmittedSite* skin,float4x4 head,float t,bool old) {
    const device SubmittedSite& a=skin[root.a];
    const device SubmittedSite& b=skin[root.b];
    const device SubmittedSite& c=skin[root.c];
    const float3 A=old?a.prior.xyz:a.world.xyz,B=old?b.prior.xyz:b.world.xyz,C=old?c.prior.xyz:c.world.xyz;
    const float3 centre=A+root.seat.x*(B-A)+root.seat.y*(C-A);
    const float3 edge=unit(B-A), face=unit(cross(edge,C-A));
    const float3 n=unit(root.basis.x*edge+root.basis.y*cross(face,edge)+root.basis.z*face);
    const float3 comb=(head*float4(root.rake.xyz,0.f)).xyz;
    const float3 along=unit(comb-n*dot(comb,n));
    const float3 axis=cos(root.seat.w)*n+sin(root.seat.w)*along;
    const float3 bend=.21f*along-.125f*n;
    // Seat just below the triangle. Expose a tapered arc over the skin.
    return {centre-.47f*root.radius*n+root.seat.z*t*(axis+t*bend),
        unit(axis+2.f*t*bend),root.radius*(1.f-.91f*t*t)};
}
inline float4 downEdge(TinyCurve cut, float4x4 clip, float4 eyes,float side,
                        thread float& width) {
    const float depth=(clip*float4(cut.p,1.f)).w;
    const float span=max(.68f*depth/eyes.w,cut.radius);
    width=cut.radius/span;
    return clip*float4(cut.p+side*span*unit(cross(eyes.xyz-cut.p,cut.axis)),1.f);
}
inline Fibre downPoint(uint id,DownThread data,constant View& v,const device SubmittedSite* skin) {
    const float t=float(id>>1)*.5f;
    const float side=id&1u?1.f:-1.f;
    const auto now=downCurve(data,skin,v.now.model*v.now.bones[2],t,false);
    const auto prior=downCurve(data,skin,v.prev.model*v.prev.bones[2],t,true);
    float density,old;
    Fibre o;
    o.clip=downEdge(now,v.now.clip,v.now.eyes,side,density);
    o.prev=downEdge(prior,v.prev.clip,v.prev.eyes,side,old);
    o.tangent=now.axis;
    o.color=float4(float3(.37f,.225f,.126f)*data.rake.w,0.f);
    o.attributes=float4(density*.91f,side,3.f,o.clip.w);
    return o;
}
vertex Fibre downFibre(uint id[[vertex_id]],uint instance[[instance_id]],
                         const device DownThread* roots[[buffer(0)]],constant View& v[[buffer(1)]],
                         const device SubmittedSite* skin[[buffer(2)]]){
    return downPoint(id,roots[instance],v,skin);
}
// Integrate the actual posed quadrilateral sections as translucent
// filaments. All five cross-sections are remeasured at both poses.
// This keeps the original eyelash curl, asymmetric taper, lid tracking
// and motion vectors even when the tip spans a fraction of a pixel.
struct LashSection { float3 p,prior; };
inline LashSection lashSection(const device Lash& lash,uint i,const device SubmittedSite* sites){
    LashSection s={};
    for(uint j=0;j<4;++j){
        const device SubmittedSite& q=sites[lash.row[i][j]];
        s.p+=.25f*q.world.xyz;
        s.prior+=.25f*q.prior.xyz;
    }
    return s;
}
// The follower fans about its own follicle. Let a small, persistent
// group meet partway out, then separate near the very fine tips.
// Lift is normal to the posed shaft. It follows the sweep on closure.
inline float3 combLash(LashSeed seed,float3 shaft,float3 root,float3 neighbour,
                       float3 leader,float3 seat,float3 lateral,float t){
    float3 d=shaft-root;
    float3 lift=unit(cross(d,lateral));
    float follow=seed.style.y*(1.f-.68f*t*t);
    float3 p=mix(root+seed.style.x*d,neighbour,follow)+seat;
    // Gather across the row. Preserve individual lengths, so the
    // shortest member cannot drag the point on longer neighbours in.
    float gather=seed.gathering*smoothstep(.08f,.59f,t)*(1.f-.42f*smoothstep(.66f,1.f,t));
    float3 toward=leader-p;
    float sideways=gather*clamp(dot(lateral,toward),-.138f,.138f);
    float arc=.68f*gather*clamp(dot(lift,toward),-.11f,.11f);
    return p+lateral*(sideways+(seed.style.w+seed.spread)*t*t)
            +lift*(arc+(seed.style.z+seed.lift)*t*(.35f+.65f*t));
}
inline LashSection growLash(LashSeed seed, uint row, const device Lash* shafts,
                             const device SubmittedSite* sites, constant View& v){
    LashSection shaft=lashSection(shafts[seed.guide],row,sites);
    float t=.25f*float(row);
    LashSection other=seed.adjacent==seed.guide?shaft:lashSection(shafts[seed.adjacent],row,sites);
    LashSection lead=seed.leader==seed.guide?shaft:lashSection(shafts[seed.leader],row,sites);
    LashSection base=row?lashSection(shafts[seed.guide],0,sites):shaft;
    M4 head=v.now.model*v.now.bones[2],previous=v.prev.model*v.prev.bones[2];
    shaft.p=combLash(seed,shaft.p,base.p,other.p,lead.p,(head*float4(seed.root.xyz,0.f)).xyz,head[1].xyz,t);
    shaft.prior=combLash(seed,shaft.prior,base.prior,other.prior,lead.prior,
                          (previous*float4(seed.root.xyz,0.f)).xyz,previous[1].xyz,t);
    return shaft;
}
// Use the five live cross-sections as control points of one quartic
// curve, preserving both endpoints and their tangents. This removes
// a visible angular step near the centre of some primary guides.
inline TinyCurve bentLash(thread const LashSection* span,float2 r,float t,bool before){
    float3 controls[5];
    for(uint k=0;k<5;++k)controls[k]=before?span[k].prior:span[k].p;
    for(uint degree=4;degree>1;--degree)
        for(uint j=0;j<degree;j++)
            controls[j]=mix(controls[j],controls[j+1],t);
    float3 tangent=unit(controls[1]-controls[0]);
    return {mix(controls[0],controls[1],t),tangent,before?r.y:r.x};
}
inline float2 lashRadii(const device Lash& hair,uint station,const device SubmittedSite* sites){
    const auto centre=lashSection(hair,station,sites);
    float2 v=0.f;
    for(uint k=0;k<4;k++){
        const device SubmittedSite& q=sites[hair.row[station][k]];
        float3 a=q.world.xyz-centre.p,b=q.prior.xyz-centre.prior;
        v+=float2(dot(a,a),dot(b,b));
    }
    return .5f*sqrt(v);
}
inline float lashScale(float width,float t){
    return width*(.93f-.49f*smoothstep(.32f,1.f,t));
}
inline Fibre lashPoint(uint id,const device Lash* shafts,constant View& v,
                        const device SubmittedSite* sites,LashSeed seed){
    const device Lash& guide=shafts[seed.guide];
    uint row=id>>1,i=min(row/3,3u);
    float u=float(row-3*i)/3.f,t=float(row)/12.f;
    LashSection span[5];
    for(uint j=0;j<5;++j)span[j]=growLash(seed,j,shafts,sites,v);
    float2 r=mix(lashRadii(guide,i,sites),lashRadii(guide,i+1,sites),u);
    r*=lashScale(seed.width,t);
    const TinyCurve now=bentLash(span,r,t,false);
    const TinyCurve last=bentLash(span,r,t,true);
    const float side=(id&1)?1.f:-1.f;
    float width,prior;
    Fibre o;
    o.clip=downEdge(now,v.now.clip,v.now.eyes,side,width);
    o.prev=downEdge(last,v.prev.clip,v.prev.eyes,side,prior);
    o.color=float4(guide.pigment.rgb*seed.uptake*(.89f+.22f*t),0.f);
    o.tangent=now.axis;
    o.attributes=float4(width,side,1.f,o.clip.w);
    return o;
}
vertex Fibre lashFibre(uint id[[vertex_id]],uint instance[[instance_id]],
    const device Lash* shafts[[buffer(0)]],constant View& v[[buffer(1)]],
    const device SubmittedSite* sites[[buffer(2)]],const device LashSeed* seeds[[buffer(3)]]){
    return lashPoint(id,shafts,v,sites,seeds[instance]);
}
namespace keratin {
constant float fixedScale=262144.f;
inline void writeSpan(device atomic_uint* bins,Field chart,float3 p,float3 q,float areaCm2){
    const float3 mid=(p+q)*.5f;
    const float3 site=(mid-chart.low)*chart.inverse-.5f;
    const int3 base=int3(floor(site));
    const float3 t=site-float3(base);
    const float scaled=areaCm2*fixedScale*chart.inverse*chart.inverse*chart.inverse;
    for(uint k=0;k<8u;k++){
        int3 offset=int3(k&1u,(k>>1u)&1u,k>>2u);
        int3 index=base+offset;
        if(any(index<0)||any(index>=int3(64,64,chart.depth)))continue;
        float3 mixWeight=mix(1.f-t,t,float3(offset));
        uint value=uint(round(scaled*mixWeight.x*mixWeight.y*mixWeight.z));
        uint address=uint(index.x+64*(index.y+64*(index.z+chart.first-64)));
        if(value)atomic_fetch_add_explicit(&bins[address],value,memory_order_relaxed);
    }
}
inline void span(device atomic_uint* bins,float3x3 local,float3 origin,
                 TinyCurve a,TinyCurve b,bool down){
    float3 p=local*(a.p-origin),q=local*(b.p-origin);
    const float lengthCm=length(q-p);
    // Integral of diameter over the actual chord. Vellus uses the same
    // differential optical width as downPoint, before pixel filtering.
    float area=(a.radius+b.radius)*lengthCm;
    if(down)writeSpan(bins,soft(),p,q,area*.91f);
    else writeSpan(bins,small(),p.xzy,q.xzy,area);
}
}
// One thread per actual shaft, independent of shot, distance and
// projection. The solved pose is the exact one consumed by the draw.
kernel void shortArea(uint k[[thread_position_in_grid]],
    const device BrowThread* brows[[buffer(0)]],constant View& v[[buffer(1)]],
    const device SubmittedSite* skin[[buffer(2)]],const device Lash* shafts[[buffer(3)]],
    const device LashSeed* seeds[[buffer(4)]],const device DownThread* roots[[buffer(5)]],
    constant uint2& size[[buffer(6)]],device atomic_uint* bins[[buffer(7)]]){
    const M4 head=v.now.model*v.now.bones[2];
    const float3x3 local=transpose(float3x3(head[0].xyz,head[1].xyz,head[2].xyz));
    const float3 origin=head[3].xyz;
    if(k<size.x){
        TinyCurve prior=browCurve(brows[k],skin,head,0,false);
        for(uint row=1;row<=12;++row){
            TinyCurve next=browCurve(brows[k],skin,head,row,false);
            keratin::span(bins,local,origin,prior,next,false);
            prior=next;
        }
    }else if(k<size.x+size.y){
        const LashSeed seed=seeds[k-size.x];
        LashSection cuts[5];
        float2 radius[5];
        for(uint j=0;j<5;j++){
            cuts[j]=growLash(seed,j,shafts,skin,v);
            radius[j]=lashRadii(shafts[seed.guide],j,skin);
        }
        TinyCurve prior=bentLash(cuts,radius[0]*lashScale(seed.width,0.f),0.f,false);
        for(uint row=1;row<=12;++row){
            uint i=min(row/3,3u);
            float u=float(row-3*i)/3.f,t=float(row)/12.f;
            float2 r=mix(radius[i],radius[i+1],u)*lashScale(seed.width,t);
            TinyCurve next=bentLash(cuts,r,t,false);
            keratin::span(bins,local,origin,prior,next,false);
            prior=next;
        }
    }else{
        const DownThread root=roots[k-size.x-size.y];
        TinyCurve prior=downCurve(root,skin,head,0.f,false);
        for(uint row=1;row<=2;++row){
            TinyCurve next=downCurve(root,skin,head,.5f*float(row),false);
            keratin::span(bins,local,origin,prior,next,true);
            prior=next;
        }
    }
}
kernel void resolveShortArea(uint3 cell[[thread_position_in_grid]],
                     device atomic_uint* bins[[buffer(0)]],
                     texture3d<half,access::write> out[[texture(0)]]){
    uint n=cell.x+64u*(cell.y+64u*cell.z);
    float area=float(atomic_load_explicit(&bins[n],memory_order_relaxed))/keratin::fixedScale;
    out.write(half4(half(area),0.h,0.h,0.h),cell+uint3(0,0,64));
}
namespace crown_gpu {
constant float fixedScale = 65536.f;
inline void depositGrid(device atomic_int* bins, uint baseOffset, float3 p, float area) {
    if (p.x <= -1.f || p.y <= -1.f || p.z <= -1.f ||
        p.x >= float(CrownSide) || p.y >= float(CrownSide) || p.z >= float(CrownSide))
        return;
    const int3 cell = int3(floor(p));
    const float3 f = p - float3(cell);
    const float scaled = area * fixedScale;
    for (uint k = 0u; k < 8u; ++k) {
        const int3 off = int3(int(k & 1u), int((k >> 1u) & 1u), int(k >> 2u));
        const int3 idx = cell + off;
        if (any(idx < 0) || any(idx >= int3(CrownSide)))
            continue;
        const float3 w = mix(1.f - f, f, float3(off));
        const int val = int(round(scaled * w.x * w.y * w.z));
        if (val != 0) {
            const uint addr = baseOffset + uint(idx.x + CrownSide * (idx.y + CrownSide * idx.z));
            atomic_fetch_add_explicit(&bins[addr], val, memory_order_relaxed);
        }
    }
}
inline void deposit(device atomic_int* bins, uint hasLengths, float3 world, float area) {
    constexpr float pitch = float(CrownCm) / float(CrownSide);
    constexpr float3 low = float3(-.5f * float(CrownCm), -.5f * float(CrownCm), float(CrownBaseCm));
    depositGrid(bins, 0u, (world - low) / pitch - .5f, area);
    if (hasLengths != 0u) {
        constexpr float widePitch = float(LengthsCm) / float(CrownSide);
        constexpr float ratio = pitch / widePitch;
        constexpr float3 wideLow = float3(-.5f * float(LengthsCm), -.5f * float(LengthsCm), float(LengthsBaseCm));
        depositGrid(bins, uint(CrownSide * CrownSide * CrownSide),
                    (world - wideLow) / widePitch - .5f, area * (ratio * ratio * ratio));
    }
}
}
kernel void scatterCrownField(uint k[[thread_position_in_grid]],
                              const device CrownSampleGpu* samples[[buffer(0)]],
                              const device StrandFrame* guide[[buffer(1)]],
                              constant TemplePose& loose[[buffer(2)]],
                              constant CrownPair& support[[buffer(3)]],
                              constant CrownDispatchParams& params[[buffer(4)]],
                              device atomic_int* bins[[buffer(5)]]) {
    if (k >= params.sampleCount)
        return;
    const CrownSampleGpu s = samples[k];
    const float3 p = s.pArc.xyz;
    const float arc = s.pArc.w;
    const float area = s.areaRadTr.x;
    const float radiusCm = s.areaRadTr.y;
    const float transfer = s.areaRadTr.z;
    const uint bank = s.packed & 0xFFu;
    const bool brow = (s.packed & 0x100u) != 0u;
    const uint kind = (s.packed >> 9u) & 0x3u;
    const bool loaded = crownActive(support);
    if (kind == 0u) {
        const float3 moved = poseFibre(RibbonFree, bank, arc, brow, params.shape, FibreSite{ p, float3(0.f) },
                                       s.station, guide, loose, support, radiusCm, transfer).p;
        crown_gpu::deposit(bins, params.hasLengths, moved, area);
    } else if (kind == 1u) {
        const uint mode = (loaded && bank == 8u) ? RibbonSupport : RibbonRear;
        const float3 moved = poseFibre(mode, bank, arc, brow, params.shape, FibreSite{ p, float3(0.f) },
                                       s.station, guide, loose, support, radiusCm, transfer).p;
        crown_gpu::deposit(bins, params.hasLengths, moved, area);
    } else {
        if (!loaded || !crownLoaded(support, p, params.shape))
            return;
        const float3 moved = poseFibre(RibbonSupport, bank, arc, brow, params.shape, FibreSite{ p, float3(0.f) },
                                       s.station, guide, loose, support, radiusCm, transfer).p;
        crown_gpu::deposit(bins, params.hasLengths, p, -area);
        crown_gpu::deposit(bins, params.hasLengths, moved, area);
    }
}
kernel void resolveCrownField(uint3 cell[[thread_position_in_grid]],
                              device atomic_int* bins[[buffer(0)]],
                              const device float* baseCrown[[buffer(1)]],
                              const device float* baseLengths[[buffer(2)]],
                              constant CrownDispatchParams& params[[buffer(3)]],
                              texture3d<half,access::write> crownTex[[texture(0)]],
                              texture3d<half,access::write> lengthsTex[[texture(1)]]) {
    const uint n = cell.x + uint(CrownSide) * (cell.y + uint(CrownSide) * cell.z);
    const float c = baseCrown[n] + float(atomic_load_explicit(&bins[n], memory_order_relaxed)) * (1.f / crown_gpu::fixedScale);
    crownTex.write(half4(half(c), 0.h, 0.h, 0.h), cell);
    if (params.hasLengths != 0u) {
        const uint ln = uint(CrownSide * CrownSide * CrownSide) + n;
        const float l = baseLengths[n] + float(atomic_load_explicit(&bins[ln], memory_order_relaxed)) * (1.f / crown_gpu::fixedScale);
        lengthsTex.write(half4(half(l), 0.h, 0.h, 0.h), cell);
    }
}
// Accumulate optical depth independently of the front-biased colour weights.
// The third attachment stays on tile. No strand list or per-pixel heap.
struct Layer {
    half4 pigment [[color(0)]];
    half4 mask [[color(1)]];
    half4 direction [[color(2)]];
    half4 diagonal [[color(3)]];
    half4 pairs [[color(4)]];
};
// The colour, depth, tangent and motion moments share one geometric
// depth origin. Focus breathing does not move strands through one another.
// Keep the exponent bounded for the half-float accumulation targets.
inline float shaftMoment(float alpha,float separationCm){
    return alpha*exp2(clamp(-.75f*separationCm-3.f,-9.f,3.f));
}
// Inspect the endpoints and middle of the exact primitive that enters
// weighted transparency. The opposing samples must meet on the anatomical
// centreline with the same current and previous addresses as the draw.
struct HairMeasure { float4 centre,prior,axis,value; };
kernel void measureFineHair(uint i[[thread_position_in_grid]],
    const device BrowThread* brows[[buffer(0)]],constant View& v[[buffer(1)]],
    const device SubmittedSite* skin[[buffer(2)]],const device Lash* shafts[[buffer(3)]],
    const device LashSeed* seeds[[buffer(4)]],const device DownThread* roots[[buffer(5)]],
    constant uint2& size[[buffer(6)]],device HairMeasure* out[[buffer(7)]]) {
    const uint k=i/3,r=i%3;
    Fibre a,b;
    if(k<size.x){
        a=browPoint(48*r,brows[k],v,skin);
        b=browPoint(48*r+4,brows[k],v,skin);
    }else if(k<size.x+size.y){
        a=lashPoint(12*r,shafts,v,skin,seeds[k-size.x]);
        b=lashPoint(12*r+1,shafts,v,skin,seeds[k-size.x]);
    }else{
        const auto root=roots[k-size.x-size.y];
        a=downPoint(2*r,root,v,skin);
        b=downPoint(2*r+1,root,v,skin);
    }
    out[i]={.5f*(a.clip+b.clip),.5f*(a.prev+b.prev),
            float4(a.tangent,length(a.clip.xyz-b.clip.xyz)),
            float4(a.color.xyz,a.attributes.x)};
}
fragment Layer silk(Fibre a[[stage_in]],constant View& v[[buffer(1)]]) {
    float distance=a.attributes.w;
    // Complementary shoulders integrate a straight subpixel ribbon to
    // the same opacity whether it hits a pixel centre or crosses a seam.
    float h=mix(.68f,.94f,a.color.a);
    float edge=abs(a.attributes.y);
    float profile=1.f-smoothstep(.58f,1.f,edge);
    float fine=1.58f*h*(1.f-smoothstep((1.f-h)/h,1.f,edge));
    // The opaque keratin shafts are short and tapered. Preserve
    // extinction along the thick middle and the final narrow point.
    float resolved=a.attributes.x*mix(fine,profile,smoothstep(.3f,.7f,a.attributes.x));
    float alpha=min(.985f,resolved);
    float coverage=-log(max(1.f-alpha,.001f));
    float4 centre=float4(0.f,0.f,float(CrownBaseCm)+.5f*float(CrownCm),1.f);
    float origin=(v.now.clip*(v.now.model*(v.now.bones[2]*centre))).w;
    float w=shaftMoment(alpha,distance-origin);
    // The eyelash layer carries the opposite sign for its narrow
    // keratin lobe. Both populations still accumulate optical depth.
    // Negative widths encode short keratin. The denser pigmented brow
    // and the very fine down have visibly different scattering widths.
    float sigma=a.attributes.z>0.f?(a.attributes.z>2.5f?-.255f:
                          a.attributes.z>1.5f?-.154f:-.106f):-a.attributes.z;
    Layer l;
    l.pigment=half4(float4(a.color.rgb*w,w));
    l.direction=half4(float4(a.tangent,sigma)*w);
    // Sample directions on the same silhouette as the colour and coverage.
    // Include the intrinsic shaft concentration only once in each moment.
    float m=length(a.tangent);
    float3 t=a.tangent/max(1.e-6f,m);
    l.diagonal=half4(float4(t*t,1.f)*(m*w));
    l.pairs=half4(float4(t.xxy*t.yzz,0.f)*(m*w));
    l.mask=half4(half(coverage),half2(velocity(a.prev,a.clip,v)*w),half(w*(distance-v.focus.x)/32.f));
    return l;
}
// Average the first circular moment times the root-to-tip axis. A
// crossing reduces this resultant without inventing a third sharp glint.
struct FibreScatter {
    float3 T,V,dyeRoot,base;
    float m,tv,cv,sigma,coherence,lash,lashWidth,inverse,brow,down;
};
inline FibreScatter fibreScatter(float4 axis,float3 dye,float3 V) {
    FibreScatter f;
    f.m=saturate(length(axis.xyz));
    f.T=unit(axis.xyz);
    f.V=V;
    f.tv=dot(f.T,V);
    f.cv=sqrt(saturate(1.f-f.tv*f.tv));
    f.dyeRoot=sqrt(max(dye,0.f));
    f.base=mix(dye,f.dyeRoot*float3(.16,.13,.105),.44f);
    f.lash=1.f-smoothstep(-.106f,.105f,axis.w);
    f.down=smoothstep(.183f,.247f,-axis.w);
    f.brow=smoothstep(.113f,.153f,-axis.w)*(1.f-f.down);
    f.coherence=smoothstep(.06f,.52f,f.m);
    // The roughest authored scattered fibre has resultant > .842.
    // Below that, account for unresolved differences of orientation.
    f.sigma=clamp(sqrt(axis.w*axis.w+.19f*max(0.f,.84f-f.m)),.106f,.32f);
    f.inverse=1.f/f.sigma;
    f.lashWidth=clamp(abs(axis.w)+.1f*(1.f-f.m),.106f,.32f);
    return f;
}
inline float3 fibreLight(FibreScatter f,float3 L) {
    float lt=dot(f.T,L),cl=sqrt(saturate(1.f-lt*lt)),lv=dot(L,f.V);
    float3 keratin=0.f;
    if(f.lash>0.f) {
        // Keep the fine keratin lash model, including mixed pixels.
        float th=dot(f.T,unit(L+f.V));
        float primary=exp(-.5f*pow(abs(th+.079f)/f.lashWidth,2.f));
        float secondary=exp(-12.f*(th-.14f)*(th-.14f));
        float glint=(.032f+.06f*f.dyeRoot.r)*(1.f-.74f*f.lash);
        float3 through=pow(saturate(-lv),2.f)*f.dyeRoot*float3(.58,.205,.102);
        float3 silky=cl*(f.base*(.39f+.31f*secondary)+glint*primary+through);
        keratin=mix(f.base*.4f+through*.7f,silky,f.coherence);
        // Fine down transmits incident light through the shaft. This contribution
        // needs a real light crossing the local tangent plane. A face-on source
        // or an unlit cheek gets no silhouette wash.
        float alongCuticle=1.f-abs(dot(f.T,L)+f.tv)*.5f;
        float transmission=f.down*cl*alongCuticle*alongCuticle;
        float forward=pow(saturate(-lv),4.f);
        keratin+=f.dyeRoot*transmission*forward*float3(.64f,.54f,.405f);
        // A dielectric reflection on the thicker elliptical brow. The
        // profile broadens out of plane and loses coherence at crossings.
        float grazing=pow(1.f-f.cv,5.f);
        keratin+=f.brow*f.coherence*cl*(.019f+.044f*grazing)*primary;
        if(f.lash>=1.f)return keratin;
    }
    // Inclination and azimuth are independent on a cylindrical shaft.
    // Compute sin of the longitudinal half-angle, including opposed
    // azimuths where the usual normalized bisector becomes singular.
    float projected=f.cv*cl;
    float th=(lt+f.tv)*rsqrt(max(.00001f,2.f*(1.f+lt*f.tv+projected)));
    float cosPhi=clamp((lv-lt*f.tv)/max(.02f,projected),-1.f,1.f);
    float phase=f.m*cosPhi;
    // Two degrees of cuticle tilt, measured in the tip direction.
    // First harmonic of the radial distribution has unit mean.
    // The internal return has twice the longitudinal deviation.
    float inverse=f.inverse;
    float r=(th-.0348995f)*inverse,trt=(th+.0697565f)*(.5f*inverse);
    float primary=exp(-.5f*r*r);
    float internal=exp(-.5f*trt*trt);
    float f0=orra::graph::FibreProfile::evaluate({0.f,.5f,0.f}).f0;
    float glint=f0*(.158f*inverse)*(1.f+phase)*primary;
    float3 returned=f.base*(.39f+.31f*internal*(1.f+.35f*phase));
    float back=.5f*(1.f-phase);
    // Two transmissions cross the cortex once. Their longitudinal
    // peak is distinct from the broader internal reflection. Directional
    // concentration vanishes continuously as crossed locks lose coherence.
    float tt=(th+.0348995f)*(1.48f*inverse);
    float axial=exp(-.5f*tt*tt);
    float forward=back*back;
    float3 through=f.dyeRoot*forward*mix(.36f*internal,
        .18f*internal+.72f*axial*forward,f.coherence);
    float3 silky=cl*(returned+glint+through);
    return mix(mix(f.base*.4f+through*.7f,silky,f.coherence),keratin,f.lash);
}

// The scalar thresholds are shaft optics. The caller supplies the retained
// liquid, current uptake, exertion and actual crown access in the posed frame.
inline float coatFibre(thread FibreScatter& fibre,float4 fibreFilm,float3 seed,float roof){
    float coating=0.f;
    if(fibre.lash<1.f&&fibreFilm.x>0.f){
        float4 load=saturate(fibreFilm);
        float3 pCoat=seed*float3(1.21f,1.02f,.98f);
        float2 clump=workshopField(pCoat.xy+.37f*pCoat.zy+.21f*pCoat.xz);
        float collect=load.x*(.44f+.56f*roof)*(1.f-.18f*load.w)*(.64f+.36f*smoothstep(-.32f,.28f,clump.x));
        coating=collect*(1.f-fibre.lash);
        float layer=coating*(.72f+.28f*load.z);
        float retained=mix(1.f,.34f,coating);
        fibre.base*=retained;
        fibre.dyeRoot*=sqrt(retained);
        fibre.sigma=max(.064f,fibre.sigma*(1.f-.46f*layer));
        fibre.inverse=1.f/fibre.sigma;
    }
    return coating;
}
inline float3 fibreReflection(FibreScatter fibre){
    float3 normal=unit(fibre.V-fibre.T*fibre.tv);
    return reflect(-fibre.V,normal);
}
inline float3 fibreSky(FibreScatter fibre,float coating,float up,float3 field){
    float glancing=1.f-fibre.cv;
    float fresnel=.02037f+.97963f*pow(glancing,5.f);
    return field*(fresnel*coating*fibre.coherence*(.18f+.64f*up));
}
inline float3 fibreDirect(FibreScatter fibre,float coating,float3 L,float open){
    float3 scatter=fibreLight(fibre,L);
    if(coating>0.f){
        float tilt=dot(fibre.T,unit(L+fibre.V));
        float direction=dot(L,fibre.V);
        float width=.036f+.17f*fibre.sigma;
        float glossy=exp(-.5f*tilt*tilt/(width*width));
        scatter+=coating*fibre.coherence*glossy*(.46f+.54f*saturate(direction))*(.0076f/width);
    }
    if(fibre.lash<1.f){
        float3 broadReturn=fibre.base*fibre.dyeRoot;
        scatter=mix(broadReturn,scatter,mix(open,1.f,fibre.lash));
    }
    return scatter;
}

// Isolated material-space queries. The same function supplies the actor
// fragment's occupancy and the decision to reuse a submitted surface.
kernel void readFilmCaps(uint i[[thread_position_in_grid]],
                         constant FilmTracks* packets[[buffer(0)]],
                         constant float4* sites[[buffer(1)]],
                         device float4* result[[buffer(2)]]) {
    float4 q=sites[i];
    auto cap=mantle::stream(packets[i],q.xyz,q.w);
    result[i]=float4(cap.cover,cap.change,cap.slope.y,cap.focus);
}

// Diagnostic rays have explicit surroundings and never enter a render encoder.
struct CoatRay {float4 axis,view,light,dye,film,station,sky;};
struct CoatResponse {float4 direct,diffuse,returning,ray,withoutCone;};
kernel void readCoatedFibre(uint id[[thread_position_in_grid]],
    const device CoatRay* rays[[buffer(0)]],device CoatResponse* result[[buffer(1)]]){
    CoatRay q=rays[id];
    FibreScatter fibre=fibreScatter(q.axis,q.dye.xyz,q.view.xyz);
    float layer=coatFibre(fibre,q.film,q.station.xyz,q.station.w);
    float3 scatter=fibreDirect(fibre,layer,q.light.xyz,q.light.w);
    float3 sky=fibreSky(fibre,layer,q.station.w,q.sky.xyz);
    result[id].direct=float4(scatter,fibre.sigma);
    result[id].diffuse=float4(fibre.base,layer);
    result[id].returning=float4(sky,fibre.inverse);
    result[id].ray=float4(fibreReflection(fibre),fibre.lash);
    result[id].withoutCone=float4(fibreLight(fibre,q.light.xyz),0.f);
}
// Same angular function as the lighting pass. Ray data are independent
// of the review camera and are never consumed while rendering.
struct FibreRay {float4 axis,view,light,dye;};
kernel void readFibre(uint id[[thread_position_in_grid]],const device FibreRay* ray[[buffer(0)]],
                      device float4* value[[buffer(1)]]) {
    FibreRay r=ray[id];
    FibreScatter f=fibreScatter(r.axis,r.dye.xyz,r.view.xyz);
    value[id]=float4(fibreLight(f,r.light.xyz)*r.light.w,f.sigma);
}
// Both fields contain physical diameter times shaft length per cubic
// centimetre. They sample the same moving population. Cross-fade the
// two resolutions rather than adding their mass at the crown boundary.
inline float shaftDensity(texture3d<float> crown,texture3d<float> lengths,float3 q) {
    constexpr sampler grid(filter::linear,address::clamp_to_zero);
    float3 xyz=(q-float3(0.f,0.f,CrownBaseCm+.5f*CrownCm))/float(CrownCm);
    float edge=max(max(abs(xyz.x),abs(xyz.y)),abs(xyz.z));
    float blend=smoothstep(.375f,.5f,edge);
    float r=0.f;
    if(blend<1.f)r=crown.sample(grid,keratin::capUV(.5f+xyz),level(0.f)).r;
    if(blend>0.f){
        float3 outer=(q-float3(0.f,0.f,LengthsBaseCm+.5f*LengthsCm))/float(LengthsCm);
        r=mix(r,lengths.sample(grid,.5f+outer,level(0.f)).r,blend);
    }
    return max(0.f,r);
}
// A ribbon pixel carries the first depth moment. Integrate the viewing
// column from its mean toward the observer. Each intervening layer
// replaces only the fraction of the preceding light it actually covers.
inline float3 shaftFront(texture3d<float> crown,texture3d<float> lengths,
                         float3 p,float3 toward,float density) {
    float advance=0.f;
    for(int j=0;j<10;j++){
        float along=float(j)+.5f;
        float tau=.65f*shaftDensity(crown,lengths,p+toward*along);
        advance=mix(along,advance,exp(-tau));
    }
    return p+toward*(advance*(1.f-exp(-max(0.f,density))));
}
// A short near interval resolves small partings. Coarser samples
// cover the farther bank. The direct lobe loses energy to scattering,
// only a broad pigmented response returns from the blocked direction.
inline float shaftColumn(texture3d<float> crown,texture3d<float> lengths,
                         float3 p,float3 dir) {
    float depth=0.f;
    for(int j=0;j<6;j++)
        depth+=.5f*shaftDensity(crown,lengths,p+dir*(.25f+.5f*j));
    for(int j=0;j<5;j++)
        depth+=1.5f*shaftDensity(crown,lengths,p+dir*(3.75f+1.5f*j));
    return depth;
}
inline float shaftAccess(float depth,float inclination){
    float transverse=sqrt(saturate(1.f-inclination*inclination));
    return exp(-depth*(.5f*transverse+.25f));
}
// Fetch this pixel's accumulated fibres inside the same render pass.
// Approximate crossing locks with a wider lobe as the mean tangent shortens.
struct Illuminated {
    half4 light [[color(0)]];
    half4 nearPath [[color(3)]];
    half4 farLight [[color(4)]];
};
inline Illuminated finishFibre(half4 value){
    // Reuse the same tile, with a guaranteed clear path before any rain,
    // fog or other volume interval is integrated, including empty pixels.
    return Illuminated{value,half4(0),half4(0)};
}
fragment Illuminated illuminate(float4 pixel[[position]],Layer l,constant View& v[[buffer(1)]],
        constant M4& unproject[[buffer(2)]],depth2d<float> shadow[[texture(0)]],
        depth2d<float> windowMap[[texture(1)]],depth2d<float> moonMap[[texture(2)]],
        constant LocalShadows& maps[[buffer(3)]],depth2d<float> other[[texture(3)]],
        depth2d<float> nearMoon[[texture(4)]],depth2d<float> nearWindow[[texture(5)]],texture3d<half> indirect[[texture(6)]],
        const device uint* transfer[[buffer(14)]],texture3d<float> heavens[[texture(42)]],
        texture2d<ushort> gasMap[[texture(9)]],depth2d<float> stroke[[texture(10)]],
        texture2d<half> districtCover[[texture(11)]],
        texture3d<float> topField[[texture(43)]],texture3d<float> lengthField[[texture(44)]],
        constant float4& fibreFilm[[buffer(13)]]) {
    float w=l.pigment.w;
    if(w<1.e-6f)return finishFibre(half4(0));
    float3 dye=float3(l.pigment.xyz)/w;
    float4 axis=float4(l.direction)/w;
    int diagnostic=int(v.strandLod.y);
    if(diagnostic==42||diagnostic==43) {
        float3 shown=diagnostic==42?float3(.5f+1.5f*axis.w,length(axis.xyz),axis.w<0.f?1.f:0.f):
                                  .5f+.5f*unit(axis.xyz);
        return finishFibre(half4(half3(shown*w),half(w)));
    }
    const auto planes=engine::render::post::finitePerspectiveRange(v.now.clip);
    const float clipNear=engine::render::post::depthCentimetres(planes,1.f);
    const float clipFar=engine::render::post::depthCentimetres(planes,0.f);
    float distance=clamp(v.focus.x+float(l.mask.w)*32.f/w,clipNear,clipFar);
    float2 ndc=(pixel.xy/v.viewport.xy*2.f-1.f)*float2(1,-1);
    float4 world=unproject*float4(ndc,(planes.scale/distance-planes.nearCm)/planes.span,1);
    float3 p=world.xyz/world.w,V=unit(v.now.eyes.xyz-p);
    FibreScatter fibre=fibreScatter(axis,dye,V);
    float4x4 head=v.now.model*v.now.bones[2];
    float3x3 local=transpose(float3x3(head[0].xyz,head[1].xyz,head[2].xyz));
    float3 seed=local*(p-head[3].xyz);
    const bool shafts=fibre.lash<1.f;
    if(shafts)seed=shaftFront(topField,lengthField,seed,local*V,float(l.mask.x));
    // Direct exposure and optical shelter use the same upward ray.
    float up=shafts?shaftAccess(shaftColumn(topField,lengthField,seed,local[2]),fibre.T.z):1.f;
    float coating=coatFibre(fibre,fibreFilm,seed,up);
    keratin::Crossing lobes={axis.xyz,axis.xyz,0.f};
    FibreScatter leading=fibre,following=fibre;
    if(fibre.lash==0.f){
        lobes=keratin::crossing(axis.xyz,float4(l.diagonal)/w,float3(l.pairs.xyz)/w);
        if(lobes.blend>0.f){
            leading=fibreScatter(float4(lobes.first,axis.w),dye,V);
            following=fibreScatter(float4(lobes.second,axis.w),dye,V);
            coatFibre(leading,fibreFilm,seed,up);
            coatFibre(following,fibreFilm,seed,up);
        }
    }
    float3 base=fibre.base;

    float sky=1.f-smoothstep(30.f,370.f,-p.z);
    const auto broad=daylight::sample(indirect,heavens,transfer,p,float3(0));
    float3 light=base*(float3(.19,.17,.18)+sky*mix(float3(.19,.30,.5),float3(1.42,1.78,2.31),v.climate.x))*daylight::skyReturn(broad,v);
    light+=base*broad.gas;
    const float3 gasTint=float3(1.f,.58f,.32f);
    light+=gasTint*base*(.48f*.4f*maps.hair.z);
    float2 sun=gasShadows(p,v,maps,shadow,other,gasMap);
    float2 paneField=windowLight(p,float3(0.f),true,v,windowMap,maps,nearWindow);
    float3 pane=v.windowTint.rgb*(paneField.x*paneField.y);
    float lunar=moonLight(p,float3(0.f),v,maps,moonMap,nearMoon);
    auto pulse=storm::sampleLight(p,float3(0.f),v,maps,stroke,districtCover,broad.access);
    light+=base*pulse.skylight;
    if(shafts){
        light*=mix(.56f+.44f*up,1.f,fibre.lash);
        if(coating>0.f) {
            // Reflection cone about the fibre tangent. Sample the actual
            // sky at its upper limb, with grazing access and back scatter.
            float3 field=air::environment(fibreReflection(fibre),v)*daylight::skyReturn(broad,v);
            light+=fibreSky(fibre,coating,up,field);
        }
    }
    for(int i=0;i<(v.bolt.w>0.f?5:4);i++){
        float3 delta=i==4?v.bolt.xyz:(i==3?v.windowSource.xyz-p:(i==2?v.moonDirection.xyz:v.light[i].xyz-p));
        float3 L=unit(delta);
        float3 intensity=i==4?pulse.key:pane;
        if(i==2)intensity=v.direct.rgb*float3(1.2413793,1.2439024,1.3548387)*sky*lunar;
        if(i<2){
            float access=maps.weights[i]<1.f?gas::access(gasMap,maps.lampIDs[i],-delta):1.f;
            intensity=fixture::response(maps.optics[i].xyz,gasTint)*fixture::outgoing(maps.beam[i],-L)*
                maps.hair[i]*v.light[i].w*(240000.f/(32000.f+dot(delta,delta)))*
                mix(.48f*access,sun[i],maps.weights[i]);
        }
        if(any(intensity>0.f)){
            float column=shafts?shaftColumn(topField,lengthField,seed,local*L):0.f;
            float3 scatter=fibreDirect(leading,coating,L,shaftAccess(column,dot(L,leading.T)));
            if(lobes.blend>0.f){
                const float3 broad=fibreDirect(following,coating,L,shaftAccess(column,dot(L,following.T)));
                scatter=mix(scatter,broad,lobes.blend);
            }
            light+=intensity*scatter;
        }
    }
    return finishFibre(half4(half3(mist(light,p,v)*w),half(w)));
}
vertex float4 fullscreen(uint id[[vertex_id]]){
    return float4(id==1?3:-1,id==2?3:-1,0,1);
}
fragment Surface nightSky(float4 pixel[[position]],constant View& v[[buffer(1)]],
                          constant M4& inverse[[buffer(2)]],constant LocalShadows& maps[[buffer(5)]]){
    float2 ndc=(pixel.xy/v.viewport.xy*2.f-1.f)*float2(1,-1);
    float4 point=inverse*float4(ndc,0.f,1.f);
    float3 direction=unit(point.xyz-v.now.eyes.xyz*point.w);
    float4 prior=v.prev.clip*float4(direction,0.f);
    Surface s={};
    int mode=int(v.strandLod.y);
    if(mode==0||(mode>=4&&mode<=9))
        s.color=half4(half3(air::vault(direction,v)+storm::channel(v.now.eyes.xyz,direction,0.f,v,maps)),0.h);
    s.motion=half2(velocity(prior,pixel,v));
    return s;
}
float3 composed(float2 uv,texture2d<float> color,texture2d<float> hair,texture2d<float> mask){
    float3 base=color.sample(screen,uv).rgb;
    // Always take the absolute value before filtering. Adjacent hair
    // and vapour would cancel if the GPU interpolated the signed tags.
    float2 size=float2(mask.get_width(),mask.get_height());
    float2 pixel=uv*size-.5f;
    float4 packed=mask.gather(screen,(floor(pixel)+1.f)/size);
    float density=layer_history::filtered(packed,fract(pixel));
    if(density<=0.f)return base;
    float4 strand=hair.sample(screen,uv);
    return mix(base,strand.rgb/max(1e-7f,strand.a),1.f-exp(-density));
}
float depthCm(float z,constant View& v){
    return engine::render::post::depthCentimetres(engine::render::post::finitePerspectiveRange(v.now.clip),z);
}
float depthCm(float z,float4 planes){
    return engine::render::post::depthCentimetres(engine::render::post::finiteRange(planes.x,planes.y),z);
}

namespace silhouette {
// A resolve of 2, 4 or 8 samples expresses two counts in eighths. The
// high digit has radix nine, so all valid sums are exact in binary16.
// The low digit leaves headroom for any non-character contribution.
inline bool mainPlane(int mode){
    return mode==0||(mode>=4&&mode<=9);
}
struct Edge {
    float2 share;
    float3 difference;
    float filled;
};
inline float2 population(float tag){
    int n=clamp(int(round(-.5f*tag)),0,72);
    return float2(n%9,n/9)*.125f;
}
inline float residual(float raw,float2 share){
    return raw+dot(share,float2(16.f,144.f));
}
inline float restored(float diffuse,float extra){
    // Living tissue may own both terms; eye and tear exclusions carry
    // their signed residual alone. All intact dermis uses diffuse exactly.
    return extra>0.f?max(extra,diffuse):diffuse+extra;
}
inline float3 behind(uint2 pixel,float distance,float3 scene,float2 share,
                     float focus,float focal,float2 px,texture2d<float> color,
                     texture2d<float> hair,texture2d<float> mask,
                     depth2d<float> z,thread float& filled,float4 planes){
    // Max reverse-Z resolves the nearest covered sample. Where the
    // other material is uncovered, the rear fibre layer was rejected
    // before rasterization. Recover it only from a supported depth edge.
    const int2 p=int2(pixel),end=int2(color.get_width(),color.get_height());
    if(any(p<int2(2))||any(p>=end-2))return float3(0.f);
    const float radius=max(.015f,distance/max(focal,1.f));
    float3 result=0.f;
    float best=0.f;
    for(int i=0;i<4;i++){
        const int2 dir=i<2?int2(i*2-1,0):int2(0,i*2-5);
        const uint2 q=uint2(p+dir),u=uint2(p-dir),r=uint2(p+2*dir);
        const float4 l=mask.read(q);
        if(l.x<.80f||mask.read(r).x<.34f)continue;
        const float4 strand=hair.read(q);
        if(strand.a<=1e-6f||layer_history::missing(l.yz,strand.a))continue;
        const float behindCm=focus+32.f*l.w/strand.a;
        if(behindCm<=distance+radius)continue;
        const float4 carrier=color.read(u),other=color.read(q);
        const bool dermal=carrier.a==-16.f;
        if(!dermal&&carrier.a!=-144.f)continue;
        const float open=1.f-(dermal?share.x:share.y);
        if(open<=0.f||open>=1.f)continue;
        const float second=dermal?share.y:share.x;
        if(second==0.f?other.a!=0.f:(second!=open||other.a!=(dermal?-144.f:-16.f)))continue;
        const float front=depthCm(z.sample(pointDepth,(float2(u)+.5f)*px),planes);
        const float rear=depthCm(z.sample(pointDepth,(float2(q)+.5f)*px),planes);
        if(abs(front-distance)>3.f*radius||rear+radius<behindCm||rear<=distance+radius)continue;
        // Check the two physical ends against the existing resolved
        // radiance. Strong local occlusion or a third surface is not a hit.
        const float3 estimate=mix(carrier.rgb,other.rgb,open);
        const float3 e=abs(scene-estimate)/(.003f+max(scene,estimate));
        const float trust=1.f-smoothstep(.075f,.37f,max(e.r,max(e.g,e.b)));
        if(trust<=best)continue;
        best=trust;
        filled=open*trust*(1.f-exp(-l.x));
        result=filled*(strand.rgb/strand.a-other.rgb);
    }
    return result;
}
}
// Solve the existing wavelength-dependent diffuse transport in scene
// space before the camera integrates the transported radiance.
// The input is premultiplied by its local scatter, with no reflection
// in the transferred term. Preserve the covered sample's exact alpha
// for edge restoration and leave the original scene intact for history.
fragment half4 dermalReturn(float4 pixel[[position]],constant View& v[[buffer(1)]],
              texture2d<float> color[[texture(0)]],depth2d<float> z[[texture(1)]],
              texture2d<float> skinLight[[texture(2)]],constant TemporalGate& gate[[buffer(18)]]){
    const uint2 site=uint2(pixel.xy);
    const float2 px=1.f/v.viewport.xy;
    const float2 uv=pixel.xy*px;
    const float4 original=color.read(site);
    const float coverage=skinLight.read(site).a;
    float amount=color.sample(screen,uv).a;
    if(amount<0.f)amount=original.a;
    if(amount<-.5f){
        const float2 share=silhouette::population(amount);
        amount=silhouette::restored(skinLight.sample(screen,uv).a,silhouette::residual(amount,share));
    }
    // Resolve contact illumination at the receiver, before sample-grid
    // reconstruction. Keep the diffuse coverage channel independent.
    if(amount<=.01f){
        const float4 planes=gate.planes;
        const float distance=depthCm(z.read(site),planes);
        const float coc=min(planes.w,abs(engine::render::post::signedRadiusPx(distance,v.focus.x,v.viewport.w)));
        float contact=1.f;
        const float4 fade=gate.contactFade;
        if(distance<fade.y&&coc<fade.w&&amount>=0.f&&amount<.001f){
            const float influence=(1.f-smoothstep(fade.x,fade.y,distance))*
                                  (1.f-smoothstep(fade.z,fade.w,coc));
            const float4 response=gate.contactResponse;
            const engine::render::visuals::DepthContact settings{
                gate.contactRadius.xy,gate.contactRadius.zw,response.xy,response.z,response.w};
            contact=mix(1.f,engine::render::visuals::depthContactVisibility(
                z,uv,px,engine::render::post::finiteRange(planes.x,planes.y),distance,v.now.eyes.w,settings),influence);
        }
        return half4(half3(original.rgb*contact),half(coverage));
    }
    const float distance=depthCm(z.sample(pointDepth,uv),v);
    const float pitch=clamp(.12f*v.now.eyes.w/distance,1.f,6.f);
    float3 light=0.f,weights=0.f;
    // Two-ring 12-tap depth-aware Burley gather (4 inner at max(0.42*pitch, 0.75) + 8 outer at 1.0*pitch).
    // Stagger inner azimuths between outer spokes while preserving exact total ring weights.
    constexpr float2 kInnerRing[4]={
        float2(0.92387953f, 0.38268343f), float2(-0.38268343f, 0.92387953f),
        float2(-0.92387953f,-0.38268343f), float2(0.38268343f,-0.92387953f)
    };
    constexpr float2 kOuterRing[8]={
        float2(1.0f, 0.0f), float2(0.70710678f, 0.70710678f),
        float2(0.0f, 1.0f), float2(-0.70710678f, 0.70710678f),
        float2(-1.0f, 0.0f), float2(-0.70710678f,-0.70710678f),
        float2(0.0f,-1.0f), float2(0.70710678f,-0.70710678f)
    };
    const float innerPitch=max(.42f*pitch,.75f);
    for(int i=0;i<4;++i){
        float2 at=uv+px*kInnerRing[i]*innerPitch;
        float4 s=skinLight.sample(screen,at);
        float dz=abs(distance-depthCm(z.sample(pointDepth,at),v));
        float3 w=float3(.62f,.41f,.33f)*(1.f-smoothstep(.18f,.72f,dz));
        light+=s.rgb*w;
        weights+=w*s.a;
    }
    for(int i=0;i<8;++i){
        float2 at=uv+px*kOuterRing[i]*pitch;
        float4 s=skinLight.sample(screen,at);
        float dz=abs(distance-depthCm(z.sample(pointDepth,at),v));
        float3 w=float3(.57f,.255f,.135f)*(1.f-smoothstep(.18f,.72f,dz));
        light+=s.rgb*w;
        weights+=w*s.a;
    }
    const float3 centre=skinLight.sample(screen,uv).rgb;
    const float3 transfer=(light*amount-centre*weights)/(1.f+weights);
    return half4(half3(max(float3(0.f),original.rgb+transfer)),half(coverage));
}

// The native Frontier filter reads the same layer composition as the
// temporal bounds. Signed optical density, correspondence and travel
// are point data. Only radiance is reconstructed between sample sites.
struct IncidentLayer {
    texture2d<float> radiance, hair, mask;
    uint2 center;
    float3 corrected;
    float3 read(uint2 q) const {
        if(all(q==center))return corrected;
        const float3 background=radiance.read(q).rgb;
        const float density=abs(mask.read(q).x);
        if(density<=0.f)return background;
        const float4 layer=hair.read(q);
        return mix(background,layer.rgb/max(1e-7f,layer.a),1.f-exp(-density));
    }
};

fragment half4 temporal(float4 pixel[[position]],constant View& v[[buffer(1)]],
              texture2d<float> color[[texture(0)]],texture2d<float> hair[[texture(1)]],
              texture2d<float> mask[[texture(2)]],texture2d<float> flow[[texture(3)]],
              depth2d<float> z[[texture(4)]],texture2d<float> previous[[texture(5)]],
              texture2d<float> skinLight[[texture(6)]],constant TemporalGate& gate[[buffer(18)]]){
    const float4 planes=gate.planes;
    const uint2 site=uint2(pixel.xy);
    float2 px=1.f/v.viewport.xy;
    float2 uv=pixel.xy*px;
    float4 c=color.sample(screen,uv);
    // Point reads at the current sample preserve the per-pixel
    // correspondence tag. Neighbour colour taps remain filtered.
    float4 layer=mask.read(site);
    const bool volume=layer.x<0.f;
    float alpha=1.f-exp(-abs(layer.x));
    float4 strand=hair.read(site);
    float weight=max(1e-7f,strand.a);
    float3 pixelRGB=mix(c.rgb,strand.rgb/weight,alpha);
    float contrast=0.f;
    if(volume){
        const float3 d=abs(pixelRGB-c.rgb)/(.014f+max(pixelRGB,c.rgb));
        contrast=max(d.x,max(d.y,d.z));
    }
    const float reverseDepth=z.read(site);
    float distance=depthCm(reverseDepth,planes);
    int diagnostic=int(v.strandLod.y);
    silhouette::Edge matte={};
    if(silhouette::mainPlane(diagnostic)&&c.a<0.f)c.a=color.read(site).a;
    if(silhouette::mainPlane(diagnostic)&&c.a<-.5f){
        const float tag=c.a;
        const float diffuse=skinLight.sample(screen,uv).a;
        matte.share=silhouette::population(tag);
        const float extra=silhouette::residual(tag,matte.share);
        c.a=silhouette::restored(diffuse,extra);
        const float most=max(matte.share.x,matte.share.y);
        if(!volume&&alpha<.995f&&most>0.f&&most<1.f&&extra==0.f&&
           matte.share.x+matte.share.y<=1.f){
            matte.difference=silhouette::behind(site,distance,c.rgb,matte.share,
                                            v.focus.x,v.now.eyes.w,px,color,hair,mask,z,matte.filled,planes);
            pixelRGB=max(float3(0.f),pixelRGB+(1.f-alpha)*matte.difference);
        }
    }

    if(diagnostic==42||diagnostic==43)return half4(half3(strand.rgb/weight),1);
    if(diagnostic==1||diagnostic==2||diagnostic>=10)return half4(half3(c.rgb),1);
    if(diagnostic==3)return half4(half3(log2(max(1.f,distance))/16.f),1);
    if(diagnostic==4)return half4(half3(alpha),1);
    if(diagnostic==6)return half4(half3(pixelRGB),1);
    // History stays sharp and linear. Only the camera applies the optical transfer.
    float coc=min(planes.w,abs(engine::render::post::signedRadiusPx(distance,v.focus.x,v.viewport.w)));
    // This plane contains the radiance of each opaque sample. The foreground
    // and its transmittance are composed once, after the receiver is shaded.
    pixelRGB+=(skinLight.read(site).rgb-c.rgb)*(1.f-alpha);
    // The history is on the display grid. Subtract sample motion before
    // applying real scene motion. A fractional filament has two physical
    // depths, so a changing fraction cannot by itself be a disocclusion.
    // MSAA Max reverse-Z already resolves the nearest covered sample at `site`;
    // keep exact per-pixel `flow.read(site)` so background pixels adjacent to a
    // foreground silhouette retain true background motion parallax.
    float2 opaqueMotion=flow.read(site).xy;
    float2 fibreMotion=layer.yz/weight;
    bool missingOpaque=layer_history::missing(opaqueMotion);
    bool missingLayer=layer_history::missing(layer.yz,strand.a);
    if(missingOpaque)opaqueMotion=0.f;
    if(missingLayer)fibreMotion=0.f;
    bool reject=(missingOpaque&&alpha<.999f)||(missingLayer&&alpha>0.f);
    float2 vel=mix(opaqueMotion,fibreMotion,alpha);
    float speed=length(vel*v.viewport.xy);
    if(diagnostic==8)return half4(half3(saturate(speed),saturate(length(flow.sample(screen,uv).xy*v.viewport.xy)),alpha),1);
    float strandDepth=clamp(v.focus.x+layer.w*32.f/weight,planes.x,planes.y);
    float range=alpha>.035f?strandDepth:distance;
    // Suppress sub-quantization drift in the previous UV.
    float2 old=uv+vel*smoothstep(.003f,.025f,speed);
    float3 history;
    float depthError;
    bool departed;
    if(speed>.003f){
        const float2 at=old*v.viewport.xy;
        history=reconstructHistory(previous,at,px);
        // Depth sign marks motion. Gather instead of filtering opposite
        // tags through zero on one continuous surface. Across a mixed
        // edge, weight the individual errors so two distinct depths
        // cannot average to the current surface.
        const float2 grid=at-.5f, t=fract(grid);
        const float4 taps=previous.gather(screen,(floor(grid)+1.f)*px,int2(0),component::w);
        if(any(taps<0.f)&&any(taps>=0.f)){
            depthError=layer_history::filtered(planes.z*abs(taps)-range,t);
            const float4 fastMask=select(float4(0.f),float4(1.f),taps<0.f);
            departed=layer_history::filtered(fastMask,t)>.5f;
        }else{
            depthError=abs(planes.z*layer_history::filtered(taps,t)-range);
            departed=taps.w<0.f;
        }
    }else{
        const float4 prior=previous.sample(screen,old);
        history=prior.rgb;
        depthError=abs(planes.z*abs(prior.a)-range);
        departed=prior.a<0.f;
    }
    float agreement=1.f-smoothstep(.008f,.06f,depthError/max(range,1.f));
    const bool empty=reverseDepth<=0.f&&alpha<.01f;
    float slow=empty?0.f:1.f-smoothstep(.12f,1.4f,speed);
    // Only relax disocclusion near actual strands with slow motion.
    // A newly uncovered floor has zero motion of its own, even when
    // the sleeve that occupied it in the last frame moved rapidly.
    float4 nearby=mask.gather(screen,uv);
    float nearbyFibre=max(max(nearby.x,nearby.y),max(nearby.z,nearby.w));
    float fibreEdge=volume?0.f:saturate(64.f*max(layer.x,nearbyFibre));
    float quietFibre=fibreEdge*slow;
    float memory=0.f;
    if(!reject&&v.viewport.z>0.f&&all(old>=0.f)&&all(old<=1.f)){
        memory=mix(v.viewport.z*agreement,.926f,quietFibre);
    }
    // Velocity already excludes the two projection offsets. History stays
    // on the display grid. Reconstruct the new observation AND its clamp box
    // on the same display grid from the single 4x4 Catmull-Rom register tile
    // so 8-phase Halton jitter never wobbles lo/hi and zero extra taps occur.
    const bool hasJitter=(diagnostic!=9&&any(gate.sampleOffsetPx.xy!=0.f));
    float3 lo=pixelRGB,hi=pixelRGB;
    float4 regionalLuma=0.f;
    if(hasJitter){
        const IncidentLayer incident{skinLight,hair,mask,uint2(pixel.xy),pixelRGB};
        const float2 at=pixel.xy-.5f-gate.sampleOffsetPx.xy;
        const auto cr=engine::render::frontier::reconstruction::sampleCatmullRomRgbWithNeighborhood(
            incident,at,int2(v.viewport.xy));
        pixelRGB=cr.rgb;
        lo=cr.lo;
        hi=cr.hi;
        regionalLuma=cr.diagLuma;
    }else{
        constexpr float2 kTemporalRing[8]={
            float2(1.2f, 0.0f), float2(0.84852814f, 0.84852814f),
            float2(0.0f, 1.2f), float2(-0.84852814f, 0.84852814f),
            float2(-1.2f, 0.0f), float2(-0.84852814f,-0.84852814f),
            float2(0.0f,-1.2f), float2(0.84852814f,-0.84852814f)
        };
        for(int i=0;i<8;i++){
            float3 neighbor=composed(uv+px*kTemporalRing[i],skinLight,hair,mask);
            lo=min(lo,neighbor);hi=max(hi,neighbor);
            if(i&1)regionalLuma[i>>1]=dot(neighbor,float3(.2126,.7152,.0722));
        }
    }
    float3 bounds=(hi-lo)*(.24f*slow);
    float3 stable=clamp(history,max(float3(0),lo-bounds),hi+bounds);
    // The neighbourhood can be entirely black for one subpixel sample of
    // a backlit lock. Reject less history when both layers are stationary.
    float2 under=opaqueMotion*v.viewport.xy;
    float quiet=1.f-smoothstep(.012f,.12f,max(speed,length(under)));
    // Sky pixels have zero velocity even while the camera pans. Always
    // reject their uncovered history, including foreground lamp colours.
    stable=mix(stable,history,quiet*quietFibre*.998f);
    // The ambient and direct components can move across a stationary
    // silhouette. Measure the change over matching *areas* in current and
    // reprojected light. Fine strands raise the tolerance through contrast.
    // Correct low-frequency light only when the centre agrees with its
    // neighbourhood. A single bright eyelash sample cannot signal a flash.
    if(memory>0.f&&slow>0.f&&coc<1.35f){
        float response=lightingResponse(previous,old,px,regionalLuma,pixelRGB,history,lo,hi);
        stable=mix(stable,clamp(history,lo,hi),response);
        memory*=1.f-.94f*response;
    }
    // An isolated opaque tip can reproject onto a bilinear footprint
    // containing moving background. The old colour is unsafe there too.
    // Keep history for dense interiors and for layers moving together.
    nearby=abs(nearby);
    float thinnest=min(min(nearby.x,nearby.y),min(nearby.z,nearby.w));
    float edge=1.f-smoothstep(1.f,4.f,thinnest);
    float slip=length((fibreMotion-opaqueMotion)*v.viewport.xy);
    memory*=1.f-edge*smoothstep(.01f,.12f,alpha)*smoothstep(.18f,1.f,slip);
    const float reactive=volume?layer_history::reactive(slip,alpha,contrast):0.f;
    memory*=1.f-.95f*reactive;
    // A fingertip may reveal a nearly stationary lock or cheek. The new
    // surface cannot inherit the departing silhouette, even at equal depth.
    // Smooth braking and sustained motion retain the usual reprojection.
    constexpr float fast=1.25f; // display pixels per submitted picture
    if(!departed&&quietFibre>0.f&&memory>0.f){
        // A fractional edge can share a bilinear footprint with a slower
        // depth of the opposite sign. Reject the old silhouette at its rim.
        float4 depths=previous.gather(screen,old,int2(0),component::w);
        departed=any(depths<0.f);
    }
    if(departed)memory*=smoothstep(.38f,fast,speed);
    memory*=resampleConfidence(vel*v.viewport.xy,lo,hi);
    if(v.focus.w>0.f){
        // Use the difference between *submitted* samples. The local test
        // distinguishes unchanged shadow from an illuminated strand.
        float3 y=float3(.2126f,.7152f,.0722f);
        float a=dot(pixelRGB,y),b=dot(history,y);
        float relative=abs(a-b)/(.014f+max(a,b));
        memory*=1.f-smoothstep(.001f,.07f,v.focus.w)*smoothstep(.03f,.22f,relative);
    }
    // Inspect the current jittered frame after depth of field, contact
    // and skin diffusion, using exactly the beauty exposure and grade.
    if(empty||diagnostic==9)memory=0;
    float3 out=mix(pixelRGB,stable,memory);
    // Half scale leaves room for the entire 1000 m projection in fp16.
    float historyDepth=range/planes.z;
    // At a mixed silhouette the two velocities can cancel out. Include
    // opaque motion on partially exposed strands, even at subpixel speed.
    bool active=reactive>.5f||speed>fast||(fibreEdge>0.f&&alpha<.98f&&length(under)>.58f);
    return half4(half3(out),half(active?-historyDepth:historyDepth));
}
// Accept each lab's declared transfer once. Do not apply the print curve
// a second time or tone-map encoded inspection colours.
fragment half4 present(float4 pixel[[position]],constant float2& signal[[buffer(2)]],
                       texture2d<float> frame[[texture(0)]]){
    const float3 light=max(frame.read(uint2(pixel.xy)).rgb,0.f);
    if(signal.x>0.f)return half4(half3(light),1);
    const float3 c=signal.y>0.f ? orra::graph::DisplayResponse::evaluate({light*signal.y}).linearRgb : light;
    const float3 srgb=select(12.92f*c,1.055f*pow(c,float3(1.f/2.4f))-.055f,c>.0031308f);
    const float u=fract(52.9829189f*fract(dot(floor(pixel.xy),float2(.06711056f,.00583715f))));
    const float r=u*2.f-1.f;
    const float dither=sign(r)*(1.f-sqrt(max(0.f,1.f-abs(r))))*(1.f/255.f);
    return half4(half3(clamp(srgb+select(float3(0.f),float3(dither),srgb>0.f),0.f,1.f)),1);
}

// Test interface for the indexed scene data. Film, colour and shadows
// above all dispatch to the very same local deformation function.
struct ContactSample { float4 point, normal, prior; };
kernel void sampleActor(uint id [[thread_position_in_grid]],
                        device const Vertex* source[[buffer(0)]],
                        device ContactSample* result[[buffer(1)]],
                        constant Object& obj[[buffer(2)]],
                        constant FingerHistory& fingers[[buffer(3)]],constant GalleryHistory& locks[[buffer(4)]]){
    Vertex a=source[id];
    float3 n,m;
    float4 p=actorPoint(a,obj,false,n,fingers,locks);
    float4 old=actorPoint(a,obj,true,m,fingers,locks);
    float coverage=ashFront(a.p.xyz,obj);
    if(obj.joints.info.y==12.f)coverage=retainedCm(a,obj,fingers,coverage);
    result[id].point=float4(p.xyz,coverage);
    result[id].normal=float4(n,a.uv.w);
    result[id].prior=old;
}

// Conservative Reverse-Z Hi-Z min-depth pyramid (4x4 -> 16x16 tiles) + GPU Hair
// Ribbon Frustum & Occlusion Culling into per-span indirect draw buffers.
// Reverse-Z stores 1.0 at near plane and 0.0 at far plane, so min(depth) over a
// tile is the farthest opaque depth in that tile (100% mathematically conservative).
kernel void hizMinDepthL1(depth2d<float> depth[[texture(0)]],
                          texture2d<float,access::write> outL1[[texture(1)]],
                          uint2 gid[[thread_position_in_grid]]){
    const uint w=outL1.get_width(),h=outL1.get_height();
    if(gid.x>=w||gid.y>=h)return;
    const uint srcW=depth.get_width(),srcH=depth.get_height();
    const uint2 base=gid*4u;
    float minZ=1.f;
    for(uint dy=0u;dy<4u;++dy){
        const uint y=min(base.y+dy,srcH-1u);
        for(uint dx=0u;dx<4u;++dx){
            const uint x=min(base.x+dx,srcW-1u);
            minZ=min(minZ,depth.read(uint2(x,y)));
        }
    }
    outL1.write(float4(minZ,0.f,0.f,0.f),gid);
}

kernel void hizMinDepthL2(texture2d<float,access::read> inL1[[texture(0)]],
                          texture2d<float,access::write> outL2[[texture(1)]],
                          uint2 gid[[thread_position_in_grid]]){
    const uint w=outL2.get_width(),h=outL2.get_height();
    if(gid.x>=w||gid.y>=h)return;
    const uint srcW=inL1.get_width(),srcH=inL1.get_height();
    const uint2 base=gid*4u;
    float minZ=1.f;
    for(uint dy=0u;dy<4u;++dy){
        const uint y=min(base.y+dy,srcH-1u);
        for(uint dx=0u;dx<4u;++dx){
            const uint x=min(base.x+dx,srcW-1u);
            minZ=min(minZ,inL1.read(uint2(x,y)).r);
        }
    }
    outL2.write(float4(minZ,0.f,0.f,0.f),gid);
}

struct HairCullParams {
    uint firstIndex;
    uint quadCount;
    uint spanSlot;
    uint pad0;
    M4 headNow;
};

struct DrawIndexedIndirectArgs {
    atomic_uint indexCount;
    uint instanceCount;
    uint indexStart;
    int baseVertex;
    uint baseInstance;
};

kernel void cullHairRibbonsKernel(uint qid[[thread_position_in_grid]],
                                  uint lane[[thread_index_in_simdgroup]],
                                  const device FibreKnot* knots[[buffer(0)]],
                                  constant View& v[[buffer(1)]],
                                  const device float4* dyes[[buffer(2)]],
                                  constant TemplePose& looseNow[[buffer(3)]],
                                  const device uint* guides[[buffer(4)]],
                                  constant CrownPair& crownNow[[buffer(6)]],
                                  const device StrandFrame* currentGuide[[buffer(8)]],
                                  const device uint* inIndices[[buffer(9)]],
                                  device uint* outIndices[[buffer(10)]],
                                  device DrawIndexedIndirectArgs* indirectArgs[[buffer(11)]],
                                  constant HairCullParams& cp[[buffer(12)]],
                                  texture2d<float,access::read> hizL1[[texture(0)]],
                                  texture2d<float,access::read> hizL2[[texture(1)]]){
    bool keep=false;
    uint idx0=0u,idx1=0u;
    if(qid<cp.quadCount){
        const uint baseIdx=cp.firstIndex+qid*6u;
        idx0=inIndices[baseIdx];
        idx1=inIndices[baseIdx+1u];
        const uint kA=idx0>>1u;
        const uint kB=idx1>>1u;

        const FibreKnot ka=knots[kA];
        const FibreKnot kb=knots[kB];
        const FibreSite poseA=poseFibre(ribbonMode,templeBank(ka.dyeAndRoot),templeArcCm(ka.dyeAndRoot),
            fibreVariant(ka.dyeAndRoot),nellContactShape(),
            FibreSite{ka.p.xyz,float3(ka.tangent[0],ka.tangent[1],ka.tangent[2])},
            guides[kA],currentGuide,looseNow,crownNow,ka.p.w);
        const FibreSite poseB=poseFibre(ribbonMode,templeBank(kb.dyeAndRoot),templeArcCm(kb.dyeAndRoot),
            fibreVariant(kb.dyeAndRoot),nellContactShape(),
            FibreSite{kb.p.xyz,float3(kb.tangent[0],kb.tangent[1],kb.tangent[2])},
            guides[kB],currentGuide,looseNow,crownNow,kb.p.w);

        const float4 wpA=cp.headNow*float4(poseA.p,1.f);
        const float4 wpB=cp.headNow*float4(poseB.p,1.f);
        const float4 clipA=v.now.clip*wpA;
        const float4 clipB=v.now.clip*wpB;

        if(clipA.w<=0.5f||clipB.w<=0.5f){
            keep=true;
        }else{
            const float invWA=1.f/clipA.w;
            const float invWB=1.f/clipB.w;
            const float3 ndcA=clipA.xyz*invWA;
            const float3 ndcB=clipB.xyz*invWB;
            const uint gA=uint(dyes[fibreDye(ka.dyeAndRoot)].w);
            const uint gB=uint(dyes[fibreDye(kb.dyeAndRoot)].w);
            const float halfPxA=max(gA==1u?.94f:.68f,ka.p.w*v.radius[gA]*v.now.eyes.w*invWA);
            const float halfPxB=max(gB==1u?.94f:.68f,kb.p.w*v.radius[gB]*v.now.eyes.w*invWB);
            const float padPx=max(halfPxA,halfPxB)+2.5f;
            const float2 padNdc=(2.f*padPx)/v.viewport.xy;
            const float2 ndcMin=min(ndcA.xy,ndcB.xy)-padNdc;
            const float2 ndcMax=max(ndcA.xy,ndcB.xy)+padNdc;
            const float zMin=min(ndcA.z,ndcB.z);
            const float zMax=max(ndcA.z,ndcB.z);

            if(ndcMax.x>=-1.f&&ndcMin.x<=1.f&&ndcMax.y>=-1.f&&ndcMin.y<=1.f&&zMax>=0.f&&zMin<=1.f){
                const float2 vp=v.viewport.xy;
                const float2 pxA=float2((ndcA.x*.5f+.5f)*vp.x,(.5f-ndcA.y*.5f)*vp.y);
                const float2 pxB=float2((ndcB.x*.5f+.5f)*vp.x,(.5f-ndcB.y*.5f)*vp.y);
                const int2 bbMin=clamp(int2(floor(min(pxA,pxB)-padPx)),int2(0),int2(vp)-1);
                const int2 bbMax=clamp(int2(ceil(max(pxA,pxB)+padPx)),int2(0),int2(vp)-1);
                const int span=max(bbMax.x-bbMin.x,bbMax.y-bbMin.y);
                float occluderZ=0.f;
                if(span<=4){
                    const uint2 t0=uint2(bbMin)>>2u;
                    const uint2 t1=uint2(bbMax)>>2u;
                    const uint2 lim=uint2(hizL1.get_width()-1u,hizL1.get_height()-1u);
                    const uint2 c0=min(t0,lim),c1=min(t1,lim);
                    occluderZ=min(min(hizL1.read(uint2(c0.x,c0.y)).r,hizL1.read(uint2(c1.x,c0.y)).r),
                                  min(hizL1.read(uint2(c0.x,c1.y)).r,hizL1.read(uint2(c1.x,c1.y)).r));
                }else if(span<=16){
                    const uint2 t0=uint2(bbMin)>>4u;
                    const uint2 t1=uint2(bbMax)>>4u;
                    const uint2 lim=uint2(hizL2.get_width()-1u,hizL2.get_height()-1u);
                    const uint2 c0=min(t0,lim),c1=min(t1,lim);
                    occluderZ=min(min(hizL2.read(uint2(c0.x,c0.y)).r,hizL2.read(uint2(c1.x,c0.y)).r),
                                  min(hizL2.read(uint2(c0.x,c1.y)).r,hizL2.read(uint2(c1.x,c1.y)).r));
                }
                // Reverse-Z: larger Z is closer. Keep unless strictly behind conservative min-depth.
                keep=(zMax+2.e-4f>=occluderZ);
            }
        }
    }

    const uint vote=keep?1u:0u;
    const uint localOff=simd_prefix_exclusive_sum(vote);
    const uint groupCount=simd_sum(vote);
    uint baseQuad=0u;
    if(lane==0u&&groupCount>0u){
        baseQuad=atomic_fetch_add_explicit(&indirectArgs[cp.spanSlot].indexCount,groupCount*6u,memory_order_relaxed);
    }
    baseQuad=simd_broadcast_first(baseQuad);
    if(keep){
        const uint dst=cp.firstIndex+baseQuad+localOff*6u;
        outIndices[dst+0u]=idx0;
        outIndices[dst+1u]=idx1;
        outIndices[dst+2u]=idx0+1u;
        outIndices[dst+3u]=idx0+1u;
        outIndices[dst+4u]=idx1;
        outIndices[dst+5u]=idx1+1u;
    }
}
