// Test-only sound comparison. Hold the room and gesture constant so the
// difference between receiver materials is audible without the ambient beds.
bool OrraAudition(AOrraPawn* Pawn)
{
    constexpr int Rate=FOrraStudio::Rate;
    const EKind Source[]={EKind::Watch,EKind::Mimic,EKind::Usher,EKind::Warden,
        EKind::Widow,EKind::Paper,EKind::Drowned,EKind::Watch};
    Pawn->Mix.SetNumZeroed(16*2*Rate);
    Pawn->Studio=MakeShared<FOrraStudio>();
    auto& Mix=*Pawn->Studio;
    if(Mix.Library.Num()!=52)return false;
    for(int Index=0;Index<8;++Index)
    {
        auto& S=Pawn->Sim;
        S=FOrraSim();
        S.Nell.Pos={-3200,0,0};
        auto& Enemy=S.Enemies.AddDefaulted_GetRef();
        Enemy.Pos=S.Nell.Pos+FVector(126,37,0);
        Enemy.Kind=Source[Index];
        Enemy.Active=true;
        Pawn->PriorImpactId=0; Pawn->LastContact=0;
        Pawn->PriorContact=false; Pawn->PriorStrike=0;Mix.LastAirPhase=0;
        Mix.Dice.Initialize(927);Mix.Last.Reset();
        for(int Frame=0;Frame<60;++Frame)
        {
            Pawn->MotionFrame=Index*60+Frame;
            S.Time=Frame/30.f;
            S.StrikeTime=.38f;
            S.Strike=Frame<8 || Index==7 ? 0.f : FMath::Max(0.f,.38f-float(Frame-8)/30);
            S.StrikeDone=Frame>=12 && Index!=7;
            if(Frame==12 && Index!=0)S.Impact(0,Index==7?3:1,Index==7?.92f:.67f);
            Mix.Gathering=true;
            OrraAudio::HeardContacts(Pawn);
            OrraAudio::Hero(Pawn,1/30.f);
            Mix.Print(Pawn);
        }
    }
    TArray<uint8> Output;
    for(float V:Pawn->Mix)if(!FMath::IsFinite(V))return false;
    Output.Append(reinterpret_cast<const uint8*>(Pawn->Mix.GetData()),Pawn->Mix.Num()*sizeof(float));
    Pawn->MotionFrame=-1000;
    return FFileHelper::SaveArrayToFile(Output,*(FPaths::ProjectSavedDir()/TEXT("OrraAudition.f32")));
}
