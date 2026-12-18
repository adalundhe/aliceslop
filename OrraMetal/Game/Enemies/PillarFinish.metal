// The fittings share the game's native Blender maps. All frequencies
// are tied to the original castings, including the fine cut through the
// blue finish. Return relief for the current tangent-plane derivative.
inline float pillarFinish(int mat,int kind,float3 p,float3 scales,float3 scar,float3 salt,
                          float footprint,float2 load,float grain,float4 film,
                          thread float3& albedo,
                          thread float& rough,thread float& metal){
    const float weld=float(kind==4||kind==3);
    const float inside=float(kind==2);
    const float stitch=float(kind==8);
    const float recess=smoothstep(.265f,.716f,scar.g+.132f*salt.r);
    const float split=smoothstep(.199f,.632f,scar.b+.138f*scales.b);
    const float pit=smoothstep(.458f,.721f,scales.g+.139f*salt.b);
    const float polish=saturate(.34f*weld+.74f*scales.r-.23f*recess);
    const float fine=1.f-smoothstep(.24f,1.66f,footprint);
    // Accumulated dirt stays in the cut even after runoff clears the
    // exposed metal. A dry casting cannot contribute a rain highlight.
    const float pocket=saturate(.44f*recess+.33f*pit+.25f*inside+.19f*split);
    const float grit=saturate(film.y*(.16f+.88f*pocket+.17f*salt.g));
    const float runoff=film.x*saturate(.52f+.41f*pocket+.19f*salt.r);
    const float beads=film.z*fine*smoothstep(.59f,.76f,scales.b+.27f*salt.g);
    const float gloss=saturate(runoff+.6f*beads);
    if(mat==66){
        const float tape=float(kind==7);
        const float strain=load.y;
        const float threadLight=(.28f*tape+.43f*stitch)*fine;
        const float trench=.36f*split+.12f*recess;
        const float rib=grain*(.98f-.45f*strain);
        albedo*=max(.31f,.79f+.41f*scales.r+.29f*salt.r-trench+threadLight*rib);
        rough=clamp(rough+.096f*pit-.112f*strain+.14f*rib,.264f,.854f);
        float wick=film.x*(.29f+.45f*tape+.59f*stitch);
        albedo*=1.f-.29f*wick-.38f*grit;
        rough=mix(rough,.30f-.06f*tape,saturate(wick*.53f+.22f*beads));
        metal=0.f;
        return (.21f*scar.r-.114f*split+.24f*rib)*(.87f-.38f*strain);
    }
    if(mat==65){
        // Cracked vitreous inlay has bare, warm metal in a few chips.
        float chip=saturate(split*.53f+pit*.18f);
        albedo=mix(albedo*(.67f+.59f*scales.r),float3(.086f,.044f,.024f),chip);
        metal=.62f*chip;
        rough=clamp(rough-.054f*polish+.29f*chip,.19f,.68f);
        albedo*=1.f-.25f*grit;
        rough=mix(rough,.127f+.076f*chip,.65f*gloss);
        return .79f*scar.r-1.93f*chip+.09f*beads;
    }
    const float warm=float(mat==64);
    const float contact=float(kind==10||kind==11);
    const float bleed=sin(.17f*p.z-.063f*p.y+salt.g*3.1f);
    const float streak=smoothstep(.264f,.636f,salt.g+.081f*bleed);
    const float old=saturate((.21f*pit+.49f*recess+.47f*split+.12f*streak)
                                 *(1.08f-.49f*weld-.23f*contact)+.29f*inside);
    const float exposed=saturate(.27f*weld+.29f*contact+.24f*polish+fine*pit*.09f);
    const float3 bare=mix(float3(.334f,.343f,.34f),float3(.49f,.31f,.133f),warm);
    const float3 oxide=mix(float3(.129f,.058f,.038f),float3(.043f,.109f,.094f),warm);
    albedo=mix(albedo*(.733f+.484f*scales.r+.137f*streak),bare,exposed*.57f);
    albedo=mix(albedo,oxide,.69f*old*old);
    albedo*=1.f-.61f*inside-.17f*split;
    rough=clamp(rough+.204f*old-.098f*polish-.061f*weld-.087f*contact*load.x+.043f*(1.f-fine),.227f,.852f);
    metal=saturate(.75f+.105f*polish+.053f*warm-.56f*old-.274f*inside);
    albedo=mix(albedo,float3(.081f,.061f,.044f)*(.86f-.4f*runoff),.6f*grit);
    metal*=1.f-.53f*grit;
    rough=mix(min(.89f,rough+.15f*grit),.147f+.119f*old,.67f*gloss);
    return (2.58f*scar.r-2.13f*split-.52f*recess+.26f*salt.r)*(.62f+.38f*fine)
         +.17f*grain-.82f*pit+.121f*beads;
}

// Pressure leaves a shallow trough in the plate. The exit edge folds
// up into a torn burr and catches a thin, interrupted bright return.
// Caller accumulates all marks before taking the surface derivative.
inline float pillarDent(float3 chart,float3 anchor,float3 facing,
                        float sizeCm,float spanCm,float severity,float age,float roll,
                        float footprint,int mat,thread float3& albedo,
                        thread float& rough,thread float& metal){
    const float3 delta=chart-anchor;
    const float outer=max(sizeCm,spanCm);
    if(severity<=0.f||outer<=0.f||dot(delta,delta)>4.f*outer*outer)return 0.f;
    const float cover=1.f-smoothstep(.085f*outer,.52f*outer,abs(dot(delta,facing)));
    if(cover<=0.f)return 0.f;
    // Basis is shared with Injuries::writeMark, including its polar case.
    const float3 pole=abs(facing.z)<.9f?float3(0,0,1):float3(0,1,0);
    const float3 side=normalize(cross(pole,facing));
    const float3 across=cross(facing,side);
    const float3 along=side*cos(roll)+across*sin(roll);
    const float2 cm=float2(dot(delta,along),dot(delta,cross(facing,along)));
    const float2 p=cm/max(float2(.001f),float2(spanCm,sizeCm));
    const float pixel=max(.003f,footprint/outer);
    const float power=sqrt(saturate(severity))*cover*(1.f-smoothstep(.41f,1.05f,pixel));
    const float hair=1.f-smoothstep(.059f,.22f,footprint);
    const float tooth=sin(16.7f*cm.x-3.5f*cm.y)*sin(31.7f*cm.y+6.29f*cm.x)*hair;
    const float progress=.51f+.49f*smoothstep(0.f,.073f,age);
    const float arc=.06f*sin(3.43f*p.x)+.095f*p.x*p.x;
    const float edge=p.y-arc+.018f*tooth;
    const float radius=length(float2((p.x+.11f)/progress,1.63f*edge));
    const float seat=1.f-smoothstep(.14f,.79f+.26f*pixel,radius);
    const float lip=1.f-smoothstep(.009f,.091f+.41f*pixel,abs(radius-.59f-.027f*tooth));
    const float notch=1.f-smoothstep(.017f,.071f+.47f*pixel,abs(edge+.031f*sin(7.f*p.x)));
    const float cut=notch*(1.f-smoothstep(.46f,1.12f,abs(p.x)/progress));
    const float ridge=lip*smoothstep(-.43f,.34f,p.x+.36f*edge);
    const float score=max(cut,.81f*ridge)*power;
    if(mat==66){
        const float fibre=.5f+.5f*sin(28.f*cm.x+6.f*cm.y);
        albedo*=1.f-.72f*cut*power;
        albedo+=float3(.19f,.13f,.074f)*ridge*power*fibre*hair;
        rough=mix(rough,.86f,score);
        return (.18f*ridge-.46f*cut)*power;
    }
    const float3 stock=mat==64?float3(.48f,.295f,.14f):float3(.4f,.416f,.401f);
    const float tarnish=1.f-.57f*smoothstep(0.f,37.f,age);
    albedo*=1.f-.47f*power*seat;
    albedo=mix(albedo,stock*(.73f+.18f*tooth)*tarnish,score);
    rough=mix(rough,.217f+.128f*(1.f-tarnish)+.16f*seat,score);
    metal=mix(metal,.92f,score);
    return power*(-.62f*seat-.31f*cut+.235f*ridge+.024f*tooth*lip);
}
