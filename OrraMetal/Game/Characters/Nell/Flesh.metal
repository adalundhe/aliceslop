// Exposed tissue is a material state. Bind centimetres travel with the
// moving surface. Blood plasma and external water have different sources.
struct FinishLight {
    float fresnel;
    float coat;
    float width;
    float cavity;
};
enum WoundLayer {
    NoLayer, MuscleLayer, CollagenLayer, VesselLayer, MarrowLayer, CorticalLayer,
    ProtectedLayer, FatLayer, PiaLayer
};

struct OpenSurface {
    float coverage, mineral, marrow, fluid;
};

// Project the bind point onto three independent axes so bends and cut
// faces retain grain. Values are signed. The warp has no camera term.
float2 tissueGrain(float3 q) {
    float2 a=workshopField(q.xy+.253f*q.z);
    float2 b=workshopField(q.yz+.317f*q.x);
    float2 c=workshopField(q.zx-.189f*q.y);
    return .419f*a+.363f*b+.218f*c;
}
OpenSurface exposedSurface(int layer, float3 section) {
    // A cross section controls mineral and marrow independently. The
    // interpolated coverage keeps the return continuous at intact skin.
    if(layer==NoLayer)
        return OpenSurface{saturate(section.x),saturate(section.y),saturate(section.z),
                           saturate(section.x-section.y+.78f*section.z)};
    float marrow=layer==MarrowLayer?1.f:0.f;
    float mineral=layer==CorticalLayer?1.f:.61f*marrow;
    float liquid=layer==CorticalLayer?.16f:layer==CollagenLayer?.48f:
                 layer==FatLayer?.57f:layer==MuscleLayer?.76f:layer==VesselLayer?.92f:.87f;
    return OpenSurface{1.f,mineral,marrow,liquid};
}

// Return the resolved porosity, intrinsic film and mineral for inspection.
float3 finishTissue(float3 p,float3 q,float3 axis,float3 pigment,float authoredRoughness,
                    int layer,OpenSurface cut,float footprint,float rain,
                    thread float3& albedo,thread float3& n,thread float& rough,
                    thread float& scatter,thread FinishLight& light) {
    float2 body=tissueGrain(.43f*q);
    float3 bent=q+.41f*body.xyx+.12f*body.yxx;
    float2 bed=tissueGrain(bent*1.11f);
    float middle=1.f-smoothstep(.21f,.81f,footprint);
    float fine=1.f-smoothstep(.048f,.26f,footprint);
    float2 trabecula=tissueGrain(bent*2.06f+.21f*bed.yxy);
    float2 minute=tissueGrain(bent*7.43f+.47f*trabecula.xyy)*fine;
    // A sparse canal and a continuous trabecular web have distinct
    // scales. A dark recess also interrupts the specular lobe.
    float2 canal=filmCell(bent*1.98f+.21f*bed.yxx,.194f,1.98f*footprint);
    float walls=1.f-smoothstep(.023f,.114f,abs(trabecula.x+.28f*minute.y));
    float marrow=smoothstep(.054f,.82f,cut.marrow);
    float hard=smoothstep(.075f,.83f,cut.mineral)*(1.f-.74f*marrow);
    float spaces=marrow*mix(.43f,(1.f-walls)*saturate(.75f+.96f*bed.y),middle);
    float pore=canal.x*hard;
    float strand=layer==CollagenLayer?1.f:0.f;
    float vessel=layer==VesselLayer?1.f:0.f;
    float fat=layer==FatLayer?1.f:0.f;
    float web=middle*marrow*walls;
    // The axis on a wrist is the bind-space tendon axis. Use disjoint
    // long grain at the slip and shorter, oblique fascicles in the belly.
    float muscle=layer==MuscleLayer||layer==NoLayer?1.f-hard:0.f;
    float2 axisChart=q.xy+float2(.173f,-.214f)*q.z+.39f*body+.217f*bed.yx;
    float2 fibres=workshopField(axisChart*float2(4.17f,2.31f)+.36f*body);
    float2 fascicle=workshopField(float2(axisChart.y-.46f*bent.x,axisChart.x+.53f*bent.z)
                                *float2(1.97f,.73f)+.52f*bed);
    float strands=middle*(1.f-marrow)*(strand*fibres.x+muscle*(.43f*fascicle.y+.36f*bed.x));
    float patch=smoothstep(-.17f,.22f,body.y+.41f*bed.x+.35f*strands);
    float filmBreak=smoothstep(-.12f,.23f,-bed.x+.69f*trabecula.y+minute.x*.54f);
    float fluid=saturate((cut.fluid+.17f*marrow)*(.37f+.36f*patch+.36f*filmBreak+.18f*bed.x)
                          +saturate(rain)*(.32f+.18f*patch));
    // A vessel's recessed lumen must stay dark through a grazing highlight.
    float hollow=(1.f-smoothstep(.004f,.071f,pigment.r))*vessel;
    float3 material=pigment*(1.f+.34f*body.x+.32f*bed.y+.51f*minute.y);
    float fascia=smoothstep(.245f,.39f,abs(trabecula.y)+.37f*bed.y+.4f*minute.y);
    float slit=middle*fascia*(1.f-hard)*(1.f-hollow)*(1.f-marrow);
    material+=slit*float3(.085f,.036f,.023f);
    material*=1.f+strands*float3(.41f,.57f,.59f);
    material+=max(0.f,strands)*(.36f*muscle+.61f*strand)*float3(.171f,.137f,.097f);
    material*=1.f-.28f*filmBreak*slit;
    material+=float3(.052f,.037f,.019f)*strand*smoothstep(-.08f,.26f,bed.x+minute.y);
    material+=float3(.029f,.017f,.004f)*fat*patch;
    material*=1.f-fluid*float3(.083f,.192f,.18f);
    float3 matrix=mix(float3(.147f,.047f,.02f),float3(.422f,.274f,.158f),walls);
    material=mix(material,matrix*(1.f+.36f*body.x),marrow*.43f);
    material+=float3(.081f,.068f,.043f)*web;
    material*=1.f-.61f*spaces-.58f*pore;
    material=mix(material,max(material,float3(.27f,.184f,.11f))*(1.f-.48f*pore),.29f*hard);
    float relief=2.48f*strands+1.13f*trabecula.x*middle+middle*((.97f+.56f*hard)*bed.x+.36f*trabecula.y-2.37f*spaces+
                         .68f*web)+1.21f*minute.x+.81f*slit+hard*(.53f*canal.y-1.19f*canal.x);
    float3 normal=unit(axis-sideGradient(p,axis,relief));
    float coverage=smoothstep(.018f,.97f,cut.coverage);
    albedo=mix(albedo,max(float3(.0007f),material),coverage);
    n=unit(mix(n,normal,coverage));
    float finish=.417f+.37f*(authoredRoughness-.28f)+.135f*hard+.16f*spaces+
                 .12f*bed.x+.173f*pore-.132f*fluid+.06f*fat;
    rough=mix(rough,clamp(finish,.164f,.787f),coverage);
    scatter=mix(scatter,.33f+.13f*fat-.25f*hard-.073f*strand,coverage);
    light.fresnel=mix(light.fresnel,.028f+.008f*hard,coverage);
    light.coat=mix(light.coat,saturate(.041f+.73f*fluid+.124f*strand)*
                        (1.f-.83f*spaces-.78f*pore)*(1.f-.92f*hollow),coverage);
    light.width=mix(light.width,.34f+.025f*strand-.119f*fluid+.091f*hard+.082f*bed.y,coverage);
    light.cavity=mix(light.cavity,saturate(1.f-.72f*spaces-.34f*pore-.83f*hollow),coverage);
    return float3(saturate(spaces+pore),fluid,hard)*coverage;
}
