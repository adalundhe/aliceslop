// Include after the FinishLight declaration. Dispatch for all feature 30
// workpieces before lens and damagedSurface. The workpiece is measured
// in bind centimetres. The two state values carry wash and crest time.
FinishLight ferrySurface(float3 p,float3 q,float2 joint,float2 state,float footprint,
                         int mat,int part,float4 exposure,float2 wet,thread float3& albedo,
                         thread float& rough,thread float& metal,
                         thread float3& n,thread float& scatter){
    // Wet.x is height after all nested transforms, measured above the
    // basin. Wet.y is the drop of this lateral course. Weather belongs
    // to the moving keel, so attenuation separates low wash from rain.
    float facing=saturate(.53f+.47f*n.z);
    float2 wood=float2(q.x+.27f*q.y,q.z+.37f*q.y);
    if(joint.x==18.f)wood=float2(q.z,q.x+.61f*q.y);
    float2 st=float2(q.y+.34f*q.x,q.z-.47f*q.x);
    if(mat==41)st=wood;
    float2 coarse=workshopField(st*float2(.052f,.061f));
    float2 patch=workshopField(st*.253f+coarse*.63f);
    float2 fibre=workshopField(st*float2(1.14f,1.34f)+patch*.51f);
    float2 grit=workshopField(st*3.79f+.44f*fibre);
    float large=1.f-smoothstep(.48f,2.71f,footprint);
    float mid=1.f-smoothstep(.18f,.86f,footprint);
    float fine=1.f-smoothstep(.041f,.273f,footprint);
    float tooth=.47f*patch.y+.59f*fibre.x*mid+.61f*grit.y*fine;
    float grain=.31f*coarse.x+.27f*patch.x*large+.17f*tooth;
    float scar=smoothstep(.159f,.52f,coarse.y-.58f*patch.y+.39f*tooth);
    float relief=0.f;
    FinishLight finish{.038f,.17f,.217f,1.f};
    if(mat==42||mat==43){
        float wake=saturate(state.x);
        float t=saturate(state.y);
        float2 place=part>=3?float2(q.x+.36f*q.z,q.y):float2(q.y,q.z+.23f*q.x);
        float2 swell=workshopField(place*.067f+float2(.72f*t,-3.47f*t));
        float2 curl=workshopField(place*.22f+.94f*swell+float2(.18f*t,-3.6f*t));
        float2 detail=workshopField(place*.65f+.72f*curl);
        float front=part==2?1.f:part==1?smoothstep(126.f,221.f,q.z):.28f+.41f*wake;
        float froth=smoothstep(.15f,.67f,.61f*swell.x+.55f*curl.x+.38f*detail.x*large+
            .29f*tooth+front*.54f+(mat==43?.32f:0.f));
        float rim=1.f-smoothstep(.017f,.135f+.05f*footprint,abs(curl.y+.29f*swell.y));
        // Air is entrained at the torn edge. The middle of a spent
        // course falls into dark water rather than staying white.
        float broken=part<=2?saturate(wet.y):0.f;
        float lip=4.f*broken*(1.f-broken);
        float air=saturate(froth+rim*.43f*large+.41f*lip*(.73f+detail.y))*(1.f-.82f*broken);
        float3 brackish=mix(float3(.014f,.067f,.075f),float3(.098f,.268f,.251f),
            saturate(.37f+.73f*swell.y+.35f*curl.x+.14f*detail.x));
        float3 chalk=mix(float3(.338f,.523f,.508f),float3(.79f,.873f,.788f),
            saturate(.49f+.45f*detail.y*large+tooth));
        albedo=mix(.34f*albedo+.66f*brackish,chalk,air);
        rough=.091f+.264f*air+.052f*tooth;
        scatter=.24f+.18f*air;
        relief=.61f*swell.x+.26f*curl.y+.094f*detail.x*large+.09f*tooth*mid+.15f*air;
        finish=FinishLight{.026f,.97f-.48f*air,.086f+.22f*air,1.f};
    }else if(mat==41){
        float2 grainUV=wood+float2(.73f*coarse.x,.54f*coarse.y+.22f*patch.y);
        float2 growth=workshopField(grainUV*float2(.039f,.74f));
        float2 veneer=workshopField(grainUV*float2(.17f,2.52f));
        float2 nick=workshopField(grainUV*float2(.42f,5.61f));
        float scrape=smoothstep(.19f,.414f,saturate(-veneer.y+.44f*growth.x-.34f*patch.x))*mid;
        float check=smoothstep(.13f,.51f,growth.y+.27f*patch.y-.47f*coarse.x+.19f*tooth);
        float waterline=wet.x+.41f*patch.x+2.16f*coarse.y-4.f;
        float wash=1.f-smoothstep(-1.f,19.f,waterline);
        // Old salt is fixed to the fibres. The wet edge moves with
        // heave and the pole's changing depth.
        float line=q.z-(joint.x==18.f?89.f:4.f)+2.7f*coarse.y;
        float salt=(1.f-smoothstep(.71f,3.79f,abs(line)))*smoothstep(-.3f,.39f,patch.y+tooth);
        float pitch=grain+.22f*growth.x+.19f*veneer.y*mid+.32f*nick.y*fine;
        albedo*=max(.34f,1.16f+pitch-.35f*check);
        albedo=mix(albedo,float3(.267f,.137f,.059f),.61f*scar*scrape);
        albedo=mix(albedo,float3(.048f,.119f,.072f),.62f*wash*check);
        albedo=mix(albedo,float3(.412f,.391f,.281f),salt*.54f);
        rough=.219f+.092f*pitch+.19f*check+.095f*scrape-.094f*wash;
        relief=.19f*growth.x+.043f*nick.x*fine-.223f*scrape-.073f*check+.14f*salt;
        finish=FinishLight{.042f,.68f-.32f*scar+.21f*wash,.129f+.134f*check,1.f};
    }else if(mat==33||mat==45){
        float oxide=mat==45?.13f:.71f;
        float pits=smoothstep(.139f,.387f,patch.x-.48f*coarse.y+.31f*tooth);
        albedo*=max(.37f,1.24f+grain-.46f*pits);
        albedo=mix(albedo,float3(.067f,.169f,.127f),oxide*pits);
        metal=(mat==45?.91f:.78f)*(1.f-.59f*oxide*pits);
        rough+=.22f*pits+.073f*tooth-.067f;
        relief=-.077f*pits+.039f*tooth*mid+.021f*coarse.x;
        finish=FinishLight{mat==45?.43f:.219f,.72f,.113f+.138f*pits,1.f};
    }else if(mat==39){
        float stain=smoothstep(.154f,.432f,.62f*coarse.y+.55f*patch.y+.41f*tooth);
        float hollow=smoothstep(.15f,.47f,-fibre.y+.14f*grit.y)*mid;
        albedo*=max(.47f,1.053f+.67f*grain-.21f*hollow);
        albedo=mix(albedo,float3(.18f,.071f,.042f),.41f*stain);
        rough+=.081f*tooth-.097f*scar;
        scatter=.26f;
        relief=.068f*patch.x-.035f*hollow+.014f*grit.x*fine;
        finish=FinishLight{.028f,.34f+.24f*scar,.213f+.091f*tooth,1.f-.12f*hollow};
    }else if(mat==40||mat==46){
        rough=mat==40?.149f:.204f+.13f*scar;
        finish=FinishLight{.033f,.91f,.104f,1.f};
    }else{
        float2 warp=st*float2(2.93f,3.47f)+coarse*.47f;
        float crossThread=sin(warp.x*6.283185f)*sin(warp.y*6.283185f)*fine;
        float grainAlong=workshopField(st*float2(3.8f,.41f)).y*mid;
        float glint=mat==38?.36f:mat==44?.19f:.12f;
        albedo*=max(.41f,1.18f+grain+glint*grainAlong+.119f*crossThread);
        albedo=mix(albedo,float3(.354f,.308f,.198f),.074f*scar);
        rough+=.097f*tooth+.07f*crossThread;
        relief=.042f*crossThread+.086f*patch.x+.061f*grainAlong+.033f*tooth;
        finish=FinishLight{.032f,mat==35?.56f:.21f,.238f+.12f*scar,1.f};
    }
    if(mat!=39&&mat!=40&&mat!=42&&mat!=43){
        // Porous cloth darkens, metal breaks into discrete beads, and
        // matted hair loses its diffuse bloom. Preserve scale in bind cm.
        bool fabric=mat==36||mat==37||mat==44;
        bool conductor=mat==33||mat==45;
        float affinity=fabric?.87f:conductor?.28f:mat==38?.66f:mat==41?.57f:.43f;
        float contact=1.f-smoothstep(-.7f,12.f,wet.x+2.11f*coarse.x);
        float low=1.f-smoothstep(24.f,196.f,wet.x);
        float supply=saturate(exposure.x*(.24f+.44f*low+.32f*facing)+.17f*exposure.z*facing);
        float soak=max(contact,saturate(supply*(affinity+.17f*patch.x-.12f*tooth*mid)));
        float oxidized=saturate(.21f*exposure.y*(.71f+.46f*low)*(.53f+coarse.y-.34f*fibre.y*mid));
        float bead=smoothstep(.29f,.62f,grit.x+.16f*fibre.y)*fine*exposure.z;
        float liquid=saturate(soak*(1.f-.53f*affinity)+bead*(.78f-.32f*affinity));
        albedo*=1.f-soak*(fabric?.31f:mat==38?.22f:conductor?.056f:.134f);
        albedo=mix(albedo,float3(.083f,.061f,.041f),oxidized*(1.f-.78f*soak));
        finish.coat=saturate(finish.coat+liquid*(1.f-finish.coat));
        finish.width=mix(finish.width,.104f+.078f*affinity,liquid);
        rough=mix(rough,.105f+.211f*affinity,liquid);
        relief+=.043f*bead-.017f*oxidized;
    }
    n=unit(n-sideGradient(p,n,relief));
    rough=clamp(rough,.079f,.88f);
    return finish;
}
