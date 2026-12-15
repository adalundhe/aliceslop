// Contact stops the action clock for a few milliseconds, never the camera.
// A simultaneous sweep has one strongest physical beat and individual impulses.
void FOrraSim::Touch(EOrraBody Body,EOrraBlow Blow,FVector Point,float Force,int Type)
{
    if(Contacts.Num()>=24)Contacts.RemoveAt(0);
    Contacts.Add({++ContactSerial,Body,Blow,Point,Force,Time,Type});
    if(Type==1 || Type==6)BindForce=FMath::Max(BindForce,FOrraContact::Resistance(Body));
}
void FOrraSim::Impact(int32 Id,int32 Type,float Force)
{
    FOrraEnemy& E=Enemies[Id];
    FVector Along=(E.Pos-Nell.Pos).GetSafeNormal2D();
    if(Along.IsNearlyZero())Along=Forward(Nell.Yaw);
    const float Mass=E.Resistance();
    Force=FMath::Clamp(Force,.05f,1.f);
    if(Type==1 || Type==3)
    {
        // A committed attack resists interruption. Recoil is strongest
        // against exposed flanks, during recovery and on a caught parry.
        if((E.State!=EAct::Wind && E.State!=EAct::Swing) || Type==3)
        {
            float Speed=FMath::Min(484.f,Force*(Type==3?435:342)/Mass);
            E.Recoil=(E.Recoil+Along*Speed).GetClampedToMaxSize(490);
        }
    }
    const EOrraBody Body=Type==1?FOrraContact::Surface(E.Kind):Type==4?EOrraBody::Flesh:EOrraBody::Metal;
    const auto Blow=Type==1?(Plunge?EOrraBlow::Drop:StrikeHeavy?EOrraBlow::Hew:EOrraBlow::Slice):FOrraContact::Action(E);
    const FVector Point=Type==1?E.Pos-Along*(.69*BodyRadius(E))+FVector(0,0,103):
        Yard && Type==3?Nell.Pos+Along*60+FVector(0,0,124):Nell.Pos+Along*32+FVector(0,0,111);
    Touch(Body,Blow,Point,Force,Type);
    if(ImpactLeft>.249f && Force<ImpactForce && Type==1)return;
    ++ImpactId; ImpactForce=Force; ImpactEnemy=Id; ImpactType=Type; ImpactLeft=.25f;
    const float Pause=Type==3?.068f:Type==2?.023f:Type==1?.016f+.042f*Force:.026f+.031f*Force;
    HitPause=FMath::Max(HitPause,Pause);
    const float Speed=Type==3?43.f:Type==2?158.f:Type==1?FMath::Min(89.f,26.f*Mass):Type==5?505.f:375.f;
    Recoil=(Recoil-Along*(Speed*Force)).GetClampedToMaxSize(535);
}

void FOrraSim::BeginFrame(FOrraInput& I,float& Dt)
{
    if(HitPause>0)
    {
        const float Rest=FMath::Min(HitPause,Dt);
        HitPause-=Rest;
        Dt-=Rest;
    }
    // Preserve one-shot controls, including a guard tapped wholly inside a stop.
    auto Keep=[&](bool& Tap,bool& HeldTap)
    {
        if(Dt<=0) HeldTap|=Tap;
        else {Tap|=HeldTap;HeldTap=false;}
    };
    {
        const bool NewStep=I.Evade || I.Roll || I.Burst;
        if(NewStep)StepIntent=I.Dir;
        Keep(I.Roll,Buffered.Roll);
        Keep(I.Burst,Buffered.Burst);
        if(I.Evade || I.Roll || I.Burst)
        {
            QueuedStyle=I.Roll?EDodge::Roll:I.Burst?EDodge::Burst:EDodge::Step;
            I.Evade=true;
        }
    }
    Keep(I.Evade,Buffered.Evade);Keep(I.Attack,Buffered.Attack);Keep(I.Heavy,Buffered.Heavy);
    Keep(I.Jump,Buffered.Jump);Keep(I.Guard,Buffered.Guard);Keep(I.Distract,Buffered.Distract);
    Keep(I.Use,Buffered.Use);Keep(I.Grapple,Buffered.Grapple);Keep(I.Tonic,Buffered.Tonic);
    if(Dt<=0)return;
    if(I.Evade)
    {
        FootBuffer=LinkOpen()?FMath::Max3(Strike,Settle,Dash)+.055f:0.f;
        EvadeQueue=FMath::Max(.112f,FootBuffer);
    }
    else EvadeQueue=FMath::Max(0.f,EvadeQueue-Dt);
    I.Evade=EvadeQueue>0;
    ImpactLeft=FMath::Max(0.f,ImpactLeft-Dt);
    Landing=FMath::Max(0.f,Landing-Dt);
}
