// Native Blender relief sampled in centimetres on the unbent casting.
// Reconstruct slopes on the bent object. The baked exposure belongs to
// the casting. Water, runoff and transferred sediment belong to the air
// and surface reservoirs shared by play, shadows and the moving camera.
float3 unit(float3 v);
float3 sideGradient(float3 p,float3 n,float ridge);
float2 workshopField(float2 xy);

float4 kilnFinish(int kind,float3 q,float3 p,float3 scale,float3 crack,float3 deposit,
                  float exposure,float footprint,float2 fire,float4 weather,int part,
                  thread float3& albedo,thread float& rough,thread float3& n,thread float& metal){
    float2 plane=float2(q.x-.37f*q.y,.84f*q.z+.52f*q.y);
    float2 pool=workshopField(plane*.069f);
    float2 rivulet=workshopField(plane*float2(.53f,.081f)+pool*.46f);
    float lod=1.f-smoothstep(.28f,.94f,footprint);
    float micro=1.f-smoothstep(.062f,.29f,footprint);
    float2 ash=workshopField(plane*2.17f+.46f*rivulet)*micro;
    float edge=smoothstep(.38f,.92f,exposure);
    float shell=smoothstep(.23f,.618f,crack.b+.17f*pool.y);
    float hole=smoothstep(.49f,.791f,scale.g+.28f*ash.x+.12f*deposit.g);
    float stain=smoothstep(.03f,.41f,rivulet.y+.37f*pool.x+.071f*deposit.g);
    float trapped=saturate(.38f*shell+.34f*hole+.36f*stain+.24f*crack.g+.22f*pool.y);
    float relief=0.f,coat=0.f,gloss=.24f,access=1.f;
    if(kind==10||kind==11){
        // Fired coke, dark glass over a hotter fractured bed.
        float crust=smoothstep(.31f,.82f,trapped+pool.y*.21f);
        albedo*=max(.08f,(.64f+.43f*scale.r+.19f*ash.x)*(1.f-.82f*crust));
        rough=clamp(rough+.247f*crust,.45f,.93f);
        relief=2.36f*scale.r+1.17f*crust-2.78f*shell;
        access=1.f-.32f*trapped;
    }else if(kind==12){
        // A gland wipes a narrow longitudinal track. The turned cuts
        // disappear in the projected pixel long before the broad film.
        float2 drag=workshopField(float2(q.x*.098f,1.15f*q.z+.731f*q.y));
        float line=q.x*5.61f+.61f*drag.y;
        float tooth=sin(6.2831853f*line)*(1.f-smoothstep(.072f,.47f,fwidth(line)));
        float oil=smoothstep(.026f,.38f,drag.x+.132f*fire.x+.19f*pool.y);
        albedo*=float3(.871f,.939f,.984f)*(.936f+.17f*lod*drag.y+.06f*tooth-.21f*stain);
        rough=clamp(rough+.16f*stain+.11f*lod*drag.x+.038f*tooth-.108f*oil,.143f,.431f);
        metal=.931f-.26f*stain;
        coat=.828f*oil;
        gloss=.097f+.062f*(1.f-micro);
        relief=.059f*tooth+.26f*lod*drag.y-.43f*shell+.21f*oil;
    }else if(kind>=7&&kind<=9){
        // Porous fireclay, a fired glaze on the biting faces and a
        // vitreous foreplate with its dark substrate visible in chips.
        bool enamel=kind==7;
        bool ivory=kind==9;
        bool broken=ivory&&part>=5&&(part-5)%3==2;
        float chip=smoothstep(.39f,.72f,shell*.61f+.39f*hole+.23f*pool.y);
        float scorch=saturate(.53f*trapped+.24f*stain+.15f*crack.g-.22f*edge);
        float bare=chip*(enamel?.97f:.45f);
        albedo*=max(.28f,.974f+.22f*pool.y+.26f*(scale.r-.45f)+.23f*ash.y-.46f*scorch);
        albedo=mix(albedo,enamel?float3(.117f,.053f,.023f):float3(.163f,.081f,.031f),bare);
        rough=clamp(rough+.269f*chip+.234f*scorch-.082f*edge,.218f,.91f);
        metal=enamel?bare*.47f:0.f;
        coat=(enamel?.63f:ivory?.312f:.038f)*(1.f-bare)*(1.f-scorch);
        gloss=.176f+.091f*stain;
        relief=(ivory?.69f:1.23f)*crack.r+.37f*ash.y-1.85f*chip-1.1f*shell;
        access=1.f-.46f*scorch;
        if(broken){
            // Porous biscuit is exposed where the old vitreous skin was
            // carried away. The chamber beneath stays closed in shadow.
            float grain=saturate(.42f+.53f*crack.r+.29f*ash.x-.33f*deposit.g);
            rough=.673f+.174f*grain;
            coat=0.f;
            albedo*=.73f+.27f*grain;
            relief+=.77f*grain-.62f*hole;
        }
    }else if(kind<=1||kind>=13){
        // Ragged scale and trapped fuel absorb the key. Corrosion does
        // not inherit a conductor highlight from the stock beneath it.
        float bed=.55f*scale.r+.38f*deposit.g+.39f*pool.x;
        albedo*=max(.273f,.712f+.83f*bed-.43f*shell+.41f*ash.x-.24f*hole);
        rough=clamp(rough+.127f*trapped-.19f*bed+.072f*ash.x,.561f,.956f);
        relief=3.8f*bed-3.1f*shell-1.47f*hole+.87f*ash.x;
        access=1.f-.51f*trapped;
    }else{
        // Broken cast iron remains matte in the hollows. Raised iron
        // takes a blue rubbed edge. Copper carries a separate green salt.
        bool alloy=kind==5||kind==6;
        float rubbed=saturate(.93f*edge+.38f*float(kind==4)+.161f*pool.x-.58f*trapped);
        float oxide=smoothstep(.112f,.784f,trapped+.18f*pool.x-.269f*rubbed);
        float backfire=smoothstep(.16f,.67f,pool.y+.31f*rivulet.x+.086f*fire.x);
        float3 salt=alloy?float3(.031f,.105f,.095f):float3(.149f,.047f,.024f);
        float3 cut=alloy?float3(.419f,.223f,.077f):float3(.281f,.297f,.301f);
        float3 heated=mix(float3(1),float3(.546f,.638f,.77f),backfire);
        albedo=mix(albedo*heated,cut,.68f*rubbed);
        albedo=mix(albedo,salt,.82f*oxide*oxide);
        albedo*=max(.35f,.959f+.29f*pool.y+.32f*ash.x+.18f*(scale.r-.51f)-.23f*hole);
        rough=clamp(rough-.153f*rubbed+.276f*oxide+.135f*ash.y+.066f*stain,.238f,.914f);
        metal=saturate((kind==2?.584f:.844f)+.17f*rubbed-.662f*oxide-.116f*stain);
        relief=(2.37f*crack.r-1.75f*shell-1.27f*hole+1.14f*oxide+.56f*ash.x)
             *(1.f-.47f*rubbed);
        access=1.f-.37f*trapped;
    }
    // The hot bed rejects water. Scaled iron holds gritty pools, clean
    // glaze sheds them, and a wiped rod still has its own oil in dry air.
    if(kind!=10&&kind!=11){
        float dust=saturate(weather.y*(.14f+.82f*trapped+.31f*hole-.23f*edge));
        float flow=saturate(.37f+.53f*stain+.21f*rivulet.x);
        float water=weather.x*(1.f-.61f*fire.x);
        float bead=weather.z*lod*smoothstep(.59f,.91f,scale.r+.31f*rivulet.x+.24f*pool.y);
        float film=saturate(water*(.38f+.42f*flow+.31f*trapped)+.42f*bead);
        float porous=kind<=1||kind==8||kind>=13?1.f:.31f;
        albedo=mix(albedo,float3(.079f,.049f,.032f),.49f*dust*(1.f-.43f*film));
        albedo*=1.f-(.09f+.24f*porous)*film;
        rough=mix(rough,.77f,.49f*dust*(1.f-film));
        rough=mix(rough,.199f+.083f*porous,.63f*film);
        metal*=1.f-.41f*dust;
        coat+=film*(1.f-coat)*(.94f-.27f*porous);
        gloss=mix(gloss,.079f+.061f*porous,film);
        relief+=.19f*dust+.36f*bead-.14f*water*stain;
    }
    n=unit(n-sideGradient(p,n,relief));
    return float4(.034f,coat,gloss,access);
}

// Integrate a finite radial density along the visible segment from
// the eye to this surface. Clipping the integral at the receiver
// avoids a hard silhouette and rejects steam behind a nearer wall.
float kilnColumn(float x){return x*(1.f+x*x*(-.6666667f+.2f*x*x));}
float kilnSteam(float3 eye,float3 p,float3 V,constant KilnCloud& field){
    float3 centre=eye-field.bounds.xyz;
    float ray=dot(centre,V),extent=field.bounds.w;
    float reach=dot(eye-p,V);
    if(ray < -extent || ray>reach+extent || dot(centre,centre)-ray*ray>extent*extent)return 0.f;
    float blur=1.f-smoothstep(1490.f,1900.f,length(centre));
    float optical=0.f;
    for(int i=0;i<4;i++){
        float4 q=field.steam[i];
        if(q.w<=0.f)break;
        float radius=kilnRadius(q.w);
        float3 diff=eye-q.xyz;
        float line=dot(diff,V);
        float3 mid=diff-V*line;
        float width=1.f-dot(mid,mid)/(radius*radius);
        if(width<=0.f)continue;
        float span=sqrt(width)*radius;
        float a=clamp(-line/span,-1.f,1.f),b=clamp((reach-line)/span,-1.f,1.f);
        float edge=kilnColumn(b)-kilnColumn(a);
        float twist=sin(mid.z*.28f-q.w*8.147f+1.71f*sin(mid.y*.195f+.18f*mid.x));
        float life=smoothstep(0.f,.089f,q.w)*(1.f-smoothstep(.346f,1.f,q.w));
        optical+=width*width*sqrt(width)*edge*life*(.229f+twist*.069f);
    }
    return min(.293f,optical)*blur;
}
