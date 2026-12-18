// Permanent anatomical changes live in the simulation. The renderer
// carries a bounded collection of local marks, in the rest frame of the
// incident link. Pressure and liquid age are expressed in simulation time.
enum MarkKind {
    Contusion, PunctureMark, Incision, Rupture, Fracture, Indent, Abrasion, Dissolution
};

struct MarkPaint {
    float reliefCm;
    float body;
    float open;
    float film;
};
inline float markLine(float distance,float radius,float pixel) {
    return saturate(.5f+(radius-distance)/pixel)-saturate(.5f-(radius+distance)/pixel);
}
inline MarkPaint contactPaint(float3 p,float3 restN,float footprint,unsigned sites,
                             constant SurfaceMarks& block,int species,int material,bool cloth,float water,
                             thread float3& albedo,thread float& rough,thread float& metal,thread FinishLight& light) {
    MarkPaint state={};
    if(!(sites & block.bounds.y))return state;
    float pitch=max(.003f,footprint);
    for(uint i=0;i<block.bounds.x;++i) {
        constant SurfaceMark& m=block.rows[i];
        if(!(sites & markBit(int(m.site.w))))continue;
        float3 d=p-m.site.xyz;
        float radius=m.shape.x, span=m.shape.y, severity=m.shape.z, age=m.shape.w;
        float outer=max(radius,span);
        float3 axis=m.axis.xyz;
        float depth=dot(d,axis);
        float facing=dot(restN,axis);
        float reach=species<0?max(2.51f,radius*.94f):max(1.12f,.74f*radius);
        if(abs(depth)>reach||facing<=-.32f||dot(d,d)>4.84f*outer*outer+reach*reach)continue;
        float coverage=smoothstep(-.32f,.33f,facing)*(1.f-smoothstep(.3f*reach,reach,abs(depth)));
        float opacity=coverage*smoothstep(0.f,.064f,age+.009f)*smoothstep(.001f,.32f,severity);
        if(species==2) {
            float h=pillarDent(p,m.site.xyz,axis,radius,span,severity*coverage,age,m.axis.w,
                               pitch,material,albedo,rough,metal);
            state.reliefCm+=.013965f*h;
            state.body=max(state.body,saturate(2.f*abs(h)));
            continue;
        }
        if(species==22&&material==43) {
            float h=courtSpall(p,m.site.xyz,axis,radius,span,severity*coverage,age,m.axis.w,
                               pitch,albedo,rough,light.coat,light.width);
            state.reliefCm+=h;
            state.body=max(state.body,saturate(23.f*abs(h)));
            continue;
        }
        const float3 up=abs(axis.z)<.9f?float3(0,0,1):float3(0,1,0);
        float3 side=normalize(cross(up,axis)),along=cross(axis,side);
        float2 turn=float2(cos(m.axis.w),sin(m.axis.w));
        float2 ab=float2(dot(d,side),dot(d,along));
        float2 xy=float2(dot(ab,turn),dot(ab,float2(-turn.y,turn.x)));
        float2 r=xy/float2(span,radius);
        float pixel=pitch/outer;
        float2 breakup=workshopField(2.86f*r+.53f*m.site.xy);
        float2 small=workshopField(10.13f*r+.83f*breakup)*(1.f-smoothstep(.05f,.23f,pixel));
        float distance=length(r)+.21f*breakup.x+.093f*small.y;
        float bruise=opacity*(1.f-smoothstep(.19f,1.22f+pixel*.38f,distance));
        float core=opacity*(1.f-smoothstep(.03f,.71f+pixel*.37f,distance));
        float end=1.f-smoothstep(.54f,1.04f,abs(r.x));
        float drift=r.y-.12f*breakup.y-.047f*small.x;
        float line=abs(drift);
        uint kind=m.info.x;
        if(kind==Dissolution) {
            // The same slot also represents mist and scattered broods.
            // A water event lays a short-lived film in bind coordinates.
            if(m.info.z==10u) {
                float stain=bruise*(1.f-smoothstep(.17f,cloth?7.2f:2.1f,age));
                float wick=stain*(cloth?.23f:.061f);
                float bead=stain*smoothstep(.15f,.48f,small.x+.37f*breakup.y);
                float glint=saturate(.51f*stain+.44f*bead);
                albedo*=1.f-wick;
                rough=mix(rough,cloth?.37f:.122f,glint);
                light.coat=saturate(light.coat+(1.f-light.coat)*glint);
                light.width=mix(light.width,.117f,glint);
                state.film=max(state.film,glint);
                state.body=max(state.body,stain);
                state.reliefCm+=.0075f*bead;
            }
            continue;
        }
        float width=(kind==Rupture?.114f:.071f)*(.42f+.71f*severity)*end;
        float split=markLine(line,width,pitch/radius)*end;
        float lip=markLine(abs(line-width*1.21f),.047f*end,pitch/radius)*end;
        if(kind==PunctureMark) {
            float hole=length(float2(r.x,drift*1.6f))+.068f*small.x;
            split=markLine(abs(hole),.177f+.071f*severity,pixel);
            lip=markLine(abs(hole-.257f),.078f,pixel);
        }
        float release=.59f+.41f*smoothstep(.023f,.23f,age);
        if(kind==Fracture||kind==Indent){
            float crush=kind==Fracture?split:.39f*core;
            float flash=kind==Fracture?lip:.45f*lip;
            if(kind==Fracture){
                float2 q=float2(.57f*r.x+.82f*r.y,.82f*r.x-.57f*r.y);
                float spur=abs(q.y-.037f*small.y+.103f*breakup.x-.19f);
                crush=max(crush,markLine(spur,.028f,pixel)*(1.f-smoothstep(.3f,.89f,abs(q.x-.31f))));
            }
            float scrape=opacity*flash;
            float fissure=opacity*crush;
            albedo=mix(albedo,mix(float3(.383f,.274f,.178f),float3(.619f,.652f,.658f),
                                  metal),scrape*.67f);
            albedo*=1.f-.83f*fissure-.157f*core;
            state.reliefCm+=release*(.057f*scrape-.141f*fissure-.048f*core);
            state.body=max(state.body,max(scrape,core));
            rough=mix(rough,.54f+.21f*small.x,max(fissure,core));
            light.coat*=1.f-.82f*fissure;
            continue;
        }
        float raw=kind==Contusion?0.f:kind==Abrasion?.64f:1.f;
        float opening=opacity*raw*split*release;
        float rim=opacity*raw*lip;
        float clot=smoothstep(1.7f,38.f,age);
        float veins=smoothstep(.056f,.49f,breakup.y+.74f*small.x);
        float edge=saturate(bruise-.71f*core);
        float stain=severity*bruise*(.48f+.49f*veins)*(.41f+.59f*smoothstep(.05f,1.13f,age));
        float fluid=opening*(1.f-.89f*clot);
        if(cloth||m.info.y==1u||m.info.y==3u||m.info.y==9u){
            // Wicking and damaged threads are distinct from a skin cut.
            float rip=opening*(.81f+.33f*small.x);
            float dyed=stain*(.42f+.58f*raw);
            float3 tint=m.info.y==3u?float3(.29f,.263f,.224f):float3(.44f,.119f,.111f);
            albedo*=mix(float3(1.f),tint,saturate(dyed+.43f*core));
            albedo+=float3(.119f,.071f,.042f)*rim*(.6f+.75f*veins);
            albedo*=1.f-.84f*rip;
            state.reliefCm+=.063f*rim-.119f*rip;
            rough=mix(rough,.72f,max(rim,stain));
        }else{
            float3 purple=mix(float3(.61f,.29f,.43f),float3(.44f,.32f,.52f),veins);
            albedo*=mix(float3(1.f),purple,stain);
            albedo=mix(albedo,float3(.155f,.031f,.032f),.42f*edge*raw);
            albedo+=rim*float3(.127f,.048f,.026f);
            albedo=mix(albedo,mix(float3(.192f,.014f,.011f),float3(.049f,.009f,.008f),clot),opening);
            albedo*=1.f-.43f*opening*veins;
            state.reliefCm+=.057f*rim-.138f*opening+.032f*edge*severity;
            rough=mix(rough,.24f+.31f*clot,opening);
            light.coat=mix(light.coat,.85f,fluid);
            light.width=mix(light.width,.176f+.045f*water,fluid);
        }
        state.body=max(state.body,max(stain,core));
        state.open=max(state.open,opening);
        state.film=max(state.film,fluid);
    }
    return state;
}
