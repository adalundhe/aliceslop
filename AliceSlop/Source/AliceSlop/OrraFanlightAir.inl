// Motes are confined to the actual window returns. A fixed sequence
// in world space keeps particles from following camera moves.
for(int Bay=0;Bay<3;++Bay)
{
    const auto& Source=OrraFanlight::Lights[Bay==0?1:Bay==1?4:7];
    if(FVector::DistSquared(Source.At,Eye)>1300.*1300.)continue;
    for(int J=0;J<42;++J)
    {
        const double Seed=J+Bay*42.;
        const double Phase=Time*(.21+.11*FMath::Frac(Seed*.197))+Seed*1.91;
        const FVector C=FMath::Lerp(Source.At,Source.Aim,.15+.53*FMath::Frac(Seed*.33663));
        const FVector Drift=S.Breeze(C)*(.37*FMath::Sin(Phase*.57));
        const FVector P=C+Drift+FVector(61.*FMath::Sin(Phase),114.*FMath::Cos(Phase*.61),139.*FMath::Sin(Phase*.77));
        const float Alpha=float(.053*(.5+.5*FMath::Sin(Phase*2.5)))*(1.f-OrraFanlight::Rain());
        Mist.Puff(P,Eye,.34f,{1,.66,.32,Alpha});
    }
}
const float Shower=OrraFanlight::Rain();
if(Shower>0)
{
    const FVector Flow=S.Breeze(N.Pos+FVector(0,0,160))+FVector(0,0,-808.);
    for(int I=0;I<int(1050*Shower);++I)
    {
        const double Age=FMath::Frac(Time*1.18+I*.378495);
        FVector P=N.Pos+FVector(-500+1000*FMath::Frac(.252273*I),-490+980*FMath::Frac(.59334*I),615.);
        P+=Flow*(Age/1.18);
        if(P.Z<=0 || !S.Wet(P))continue;
        G.Line(P,P+Flow*.012,.061,{.25,.38,.57,.058});
    }
}
