// Warnings live on the moving part. Gold pulls to a single white point.
// An unblockable attack splits into three spreading red streaks instead.
{
    const float Pulse=Wind?FMath::SmoothStep(.0f,.92f,T):FMath::Square(1-T);
    const bool Train=E->Kind==EKind::Hearse, Tall=E->Kind==EKind::Vale;
    FVector Signal=Pos+Forward(ActorYaw)*38+FVector(0,0,Tall?283:Train?319:137);
    const FString SocketName=Train?TEXT("head"):E->Kind==EKind::Vesper?TEXT("armL"):TEXT("armR");
    for(const auto& Body:R.Parts)if(Body.Key==SocketName)
    {
        const FVector Local=Train?FVector(507,0,351):Tall?FVector(154,202,283):
            E->Kind==EKind::Vesper?FVector(22,-34,129):Body.Pivot-FVector(0,0,23);
        Signal=Body.Mesh->GetComponentTransform().TransformPosition(Local);break;
    }
    const float Reach=Tall||Train?1.72f:1;
    FLinearColor Flare=E->Parryable?FLinearColor(1,.62,.18):FLinearColor(1,.069,.018);
    const float GlowAmount=.19f+.81f*Pulse;
    Mist.Puff(Signal,Eye,Reach*(17+24*Pulse),Flare*(GlowAmount*.46f));
    Mist.Puff(Signal,Eye,Reach*(4+8*Pulse),Flare*GlowAmount);
    for(int K=0;K<(E->Parryable?8:3);K++)
    {
        const float A=FMath::Frac(Time*1.31f+K*.618f);
        const float Radius=Reach*(E->Parryable?27*(1-A):14+27*Pulse);
        const FVector Around=Forward(K*137+Time*57);
        const FVector Beam=E->Parryable?Around:Forward(ActorYaw+90)*(K-1)*.57+FVector::UpVector;
        FVector Tip=Signal+Beam*Radius+FVector::UpVector*(E->Parryable?A*13:0);
        Mist.Puff(Tip,Eye,2.8f*Reach,Flare*GlowAmount);
        if(!E->Parryable)G.Line(Tip,Tip-Beam*(5+Radius*.57),Reach*.77f,{1,.052,.013,.24f*GlowAmount});
    }
    const double Score=FVector::DistSquared(Eye,Signal)/(.28+GlowAmount);
    if(Score<SignalRange)
    {
        SignalRange=Score;
        ThreatLamp->SetWorldLocation(Signal+FVector(0,0,16));
        ThreatLamp->SetLightColor(Flare);
        ThreatLamp->SetIntensity((Tall||Train?1250.f:459.f)*GlowAmount);
    }
}
