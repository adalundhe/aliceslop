// An attack has a source gesture, then a separate contact with the
// receiving surface. The interval between the two comes from Battle().
static void ContactSound(AOrraPawn* P,const FOrraContact& C,float Multi)
{
    auto& Mix=*P->Studio;
    const float Pan=Direction(P,C.Point)*.93f;
    const float Strength=(.43f+.52f*C.Force)*Multi;
    const float Tone=1.03f-.27f*C.Force;
    const float Size=FOrraContact::Resistance(C.Body);
    auto Cue=[&](const TCHAR* Name,int Count,float Gain,float Pitch,float Delay=0,float Dark=0)
    {
        Mix.Take(Name,Gain*Strength,Pan,Pitch*Tone,Delay,Count,Dark);
    };
    switch(C.Blow)
    {
        case EOrraBlow::Slice: Cue(TEXT("metal"),2,.041f+.13f*Size,1.13f,.008f,.64f);break;
        case EOrraBlow::Hew: Cue(TEXT("hit"),2,.61f,.86f);Cue(TEXT("metal"),2,.24f,1.2f,.018f);break;
        case EOrraBlow::Drop: Cue(TEXT("thud"),2,.68f,.68f,.018f);Cue(TEXT("crack"),2,.36f,.91f);break;
        case EOrraBlow::Claw: Cue(TEXT("tear"),2,.47f,1.31f);break;
        case EOrraBlow::Slam: Cue(TEXT("thud"),2,.74f,.67f);Cue(TEXT("crunch"),3,.42f,.79f,.023f);break;
        case EOrraBlow::Bell: Cue(TEXT("bell1"),0,.3f,.73f);break;
        case EOrraBlow::Steam: Cue(TEXT("wet"),3,.47f,.67f);break;
        case EOrraBlow::Film: Cue(TEXT("glass1"),0,.47f,1.6f);break;
        case EOrraBlow::Thread: Cue(TEXT("crack"),2,.43f,1.91f);break;
        case EOrraBlow::Echo: Cue(TEXT("breath"),2,.37f,.53f);break;
        case EOrraBlow::Rake: Cue(TEXT("scrape"),2,.41f,.8f);break;
        case EOrraBlow::Wing: Cue(TEXT("cloth"),3,.47f,.77f);break;
    }
    const bool Block=C.Type==2, Parry=C.Type==3;
    switch(C.Body)
    {
        case EOrraBody::Wood:
            Cue(TEXT("plank1"),0,.89f,.92f);
            Cue(TEXT("crack"),2,.54f,1.13f,.009f);
            Cue(TEXT("wood"),3,.29f,1.42f,.088f);
            Cue(TEXT("grass"),2,.19f,1.32f,.147f);break;
        case EOrraBody::Metal:
            Cue(TEXT("metal"),2,Parry?.95f:.71f,Parry?1.48f:.84f);
            Cue(TEXT("clank"),0,Block?.37f:.57f,Block?.72f:1.26f,.015f,Block?.87f:.16f);
            Cue(TEXT("thud"),2,Block?.73f:.41f,.78f,.025f);
            if(Parry)Cue(TEXT("bell1"),0,.41f,1.34f,.013f);
            if(C.Type==5)Cue(TEXT("break"),2,.84f,.89f,.049f);
            break;
        case EOrraBody::Glass:
            Cue(TEXT("glass1"),0,.73f,.87f);
            Cue(TEXT("crack"),2,.53f,1.26f,.009f);
            for(int K=0;K<4;++K)Mix.Take(TEXT("glass1"),Strength*.24f/(1+K*.51f),
                Pan*.6f+(K%2?.42f:-.43f),.97f+K*.26f,.046f+.049f*K);
            break;
        case EOrraBody::Stone:
            Cue(TEXT("stone"),3,.53f,.91f);
            Cue(TEXT("crack"),2,.77f,.79f);
            Cue(TEXT("scrape"),2,.28f,1.35f,.025f);break;
        case EOrraBody::Bone:
            Cue(TEXT("crunch"),3,.71f,1.16f);
            Cue(TEXT("crack"),2,.65f,.86f,.017f);
            Cue(TEXT("wet"),3,.29f,.92f,.038f);break;
        case EOrraBody::Paper:
        case EOrraBody::Fabric:
            Cue(TEXT("cloth"),3,.5f,.89f,.012f);
            Cue(TEXT("grass"),2,.28f,1.37f,.073f);
            if(C.Body==EOrraBody::Paper)
            {
                Cue(TEXT("wood"),3,.68f,.74f);
                Cue(TEXT("crunch3"),0,.48f,1.47f,.018f);
                Cue(TEXT("crunch1"),0,.21f,1.87f,.067f);
            }
            break;
        case EOrraBody::Flesh:
            Cue(TEXT("hit"),2,.68f,.95f);
            Cue(TEXT("wet"),3,.42f,1.18f,.014f);
            Cue(C.Force>.69f?TEXT("break"):TEXT("crunch"),C.Force>.69f?2:3,.48f,.94f,.029f);
            Cue(TEXT("splat"),2,.22f,1.13f,.131f);
            if(C.Type==4)Cue(TEXT("breath"),2,.63f,1.13f,.071f);
            break;
        case EOrraBody::Water:
            Cue(TEXT("splat"),2,.64f,.72f);Cue(TEXT("wet"),3,.66f,.91f,.033f);break;
        case EOrraBody::Mist:
            Cue(TEXT("breath"),2,.54f,.61f);break;
    }
}
static void HeardContacts(AOrraPawn* P)
{
    int Count=0;
    if(P->LastContact>P->Sim.ContactSerial)P->LastContact=0;
    for(const auto& C:P->Sim.Contacts)
    {
        if(C.Serial<=P->LastContact)continue;
        P->LastContact=C.Serial;
        if(P->Sim.Time-C.Time<.27f)ContactSound(P,C,1.f/FMath::Sqrt(1.f+Count++*.96f));
    }
}
