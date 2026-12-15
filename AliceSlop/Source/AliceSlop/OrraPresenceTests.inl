// Exercise the rendered attention clock independently of the live pawn.
for(int32 Hz:{30,60,120})
{
    FOrraSim Room;
    Room.YardReset();
    Verify(Room.Enemies.Num()==1,TEXT("Presence fixture has a single Yard partner"));
    if(Room.Enemies.Num()!=1)continue;
    auto& Partner=Room.Enemies[0];
    Orra::FPresence P;
    const float Dt=1.f/Hz;
    P.Step(Room,Dt,true);
    Verify(!P.Engaged && P.Subject==INDEX_NONE && P.Vigilance==0.f,
           TEXT("Distant idle Yard partner leaves Nell at ease"));
    FOrraAttention Mind;
    int32 TickIndex=0;
    auto Attend=[&](float Debt)
    {
        const bool Cut=TickIndex==0;
        Mind.Step(TickIndex*Dt,Dt,Orra::FPresence::Demand(Room),Debt,1.f,P.Vigilance,0.f,Cut);
        Mind.ListenToYard(Dt,!P.Engaged,Cut,false);
        Mind.Respond(P.Vigilance,Orra::FPresence::Recovery(Debt),1.f);
        FQuat Pose=FQuat::Identity;
        const FVector Ray=P.Subject==0?Partner.Pos-Room.Nell.Pos:FVector(300,0,0);
        Mind.Fixate(Pose,Ray,P.Subject,Dt,Cut,1.f);
        ++TickIndex;
    };
    Attend(0.f);
    Room.Nell.Pos=Partner.Pos-FVector(150,0,0);
    Room.Walls.Reset(); Room.Decks.Reset();
    auto Steady=[&](int32 Expected)
    {
        bool Valid=true;
        for(int32 F=0;F<3*Hz;++F)
        {
            const float Before=P.Vigilance;
            P.Step(Room,Dt,false);
            Valid &= P.Subject==Expected && P.Engaged && FMath::IsFinite(P.Vigilance)
                && P.Vigilance>=0 && P.Vigilance<=1 && FMath::Abs(P.Vigilance-Before)*Hz<6.f;
            if(F>=2*Hz)Valid &= P.Vigilance>.5f && FMath::Abs(P.Vigilance-Before)<.001f;
        }
        return Valid;
    };
    Room.Target=0;
    Verify(Steady(0),TEXT("Explicit focus settles without a discontinuity or drift"));
    for(int32 F=0;F<Hz;++F)Attend(0.f);
    Verify(Mind.Subject==0 && !Mind.Resting && Mind.Calm<.002f && Mind.Inspect>.4f &&
           Mind.FaceTrack==0.f && Mind.BlendTrack<.002f,
           TEXT("A visible subject interrupts borrowed gestures and redirects the live gaze"));
    Room.Target=INDEX_NONE;
    Partner.State=EAct::Seek;
    Verify(Steady(0),TEXT("Visible active partner holds attention without a lock"));
    Room.Walls.Add({FBox(Room.Nell.Pos+FVector(60,-50,0),Room.Nell.Pos+FVector(70,50,220))});
    P.Step(Room,Dt,false);
    Verify(P.Subject==INDEX_NONE && P.Engaged && P.Vigilance>.5f,TEXT("Occlusion releases gaze before vigilance"));
    for(int32 F=0;F<7*Hz;++F){P.Step(Room,Dt,false);Attend(.8f);}
    Verify(!P.Engaged && P.Subject==INDEX_NONE && P.Vigilance<.001f,TEXT("Vigilance decays after separation"));
    const float Open=Mind.Part,Contact=Mind.LipContact;
    const bool Winded=Mind.Resting && Mind.Subject==INDEX_NONE && Mind.Calm>.99f &&
        Mind.Recuperating>.99f && Mind.FaceTrack==0 && Mind.BlendTrack<.2f;
    for(int32 F=1;F<=Hz;++F)Attend(.8f*(1.f-float(F)/Hz));
    Verify(Winded && Mind.Recuperating==0.f && Mind.Part<Open-.09f &&
           Mind.LipContact>Contact+.25f && Mind.FaceTrack==0.f,
           TEXT("Residual breathing survives loss of focus and eases back to relaxed lip contact"));
    Room.Walls.Reset(); Room.Target=0;
    auto Ignored=[&](){P.Step(Room,Dt,true);return !P.Engaged && P.Subject==INDEX_NONE && P.Vigilance==0;};
    Partner.Visible=false;
    Verify(Ignored(),TEXT("Invisible actor cannot retain a stale lock"));
    Partner.Visible=true; Partner.Present=false;
    Verify(Ignored(),TEXT("Absent actor cannot retain a stale lock"));
    Partner.Present=true; Partner.State=EAct::Dead;
    Verify(Ignored(),TEXT("Dead actor cannot retain a stale lock"));
    Partner.State=EAct::Seek; Partner.HP=0;
    Verify(Ignored(),TEXT("Depleted actor releases focus before state update"));
    Room.Target=INDEX_NONE; Room.Enemies.Reset(); Room.Nell.Block=true;
    Verify(Steady(INDEX_NONE),TEXT("Guard raises vigilance without inventing a subject"));

    using Motion=FOrraSim::ETraverse;
    auto Demand=[&](){return Orra::FPresence::Demand(Room);};
    bool Active=Demand()==0.f;
    for(auto State:{Motion::Climb,Motion::Mount,Motion::Vault,Motion::Ladder,Motion::Hang,
                    Motion::Descend,Motion::Dismount,Motion::Catch})
    {
        Room.Traverse=State;
        Active &= Demand()>0.f && Demand()<=1.f;
    }
    Verify(Active,TEXT("Stationary capsule still carries traversal effort"));
    Room.Traverse=Motion::Ladder; Room.RailSpeed=90;
    const float Ascent=Demand();
    Room.RailSpeed=-90;
    Verify(Ascent>.6f && Ascent==Demand(),TEXT("Ladder effort follows speed in either direction"));
    Room.Traverse=Motion::Free; Room.RailSpeed=0; Room.SpringTime=.2f;
    const float Gather=Demand();
    Room.SpringTime=0; Room.Nell.Grounded=false;
    Verify(Gather>.5f && Demand()>.5f,TEXT("Jump effort starts on the ground and persists in flight"));
    Room.Nell.Grounded=true; Room.Traverse=Motion::Vault; const float Vault=Demand();
    Room.Traverse=Motion::Free; Room.Nell.Vel=FVector(580,0,0); const float Run=Demand();
    Room.Traverse=Motion::Vault;
    Verify(Run>.6f && Vault>Run && Demand()==Vault && Steady(INDEX_NONE),
           TEXT("Vigilance and physical demand coexist without adding travel twice"));
    Room.Effort.Breath=1;
    Verify(Demand()==1 && Orra::FPresence::Recovery(0)==0 && Orra::FPresence::Recovery(1)==1 &&
           Orra::FPresence::Recovery(.35f)<Orra::FPresence::Recovery(.65f),
           TEXT("Exertion saturates and recovery follows residual breath demand"));
}
