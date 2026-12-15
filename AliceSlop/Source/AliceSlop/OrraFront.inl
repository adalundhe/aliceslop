// One weather field for volumetric fog, costume drag, stealth and sound.
{
    const FVector Up=FVector::UpVector;
    const FVector Air=S.Breeze(N.Pos+Up*130);
    const float Bank=S.FogBank(N.Pos+Up*96);
    const float Ice=S.Sleet(N.Pos+Up*130);
    const float Shower=S.RainStrength();
    const float Interval=S.HitPause>0?0.f:Dt;
    if(Preview || FMath::Abs(Bank-LastBank)>.014f || FMath::Abs(Ice-LastIce)>.05f)
    {
        LastBank=Bank; LastIce=Ice;
        CityFog->SetFogDensity(.087f+.147f*Bank+.028f*Ice);
        CityFog->SetFogHeightFalloff(.255f+.31f*Bank);
        CityFog->SetVolumetricFogExtinctionScale(1.61f+1.08f*Bank+.25f*Ice);
        CityFog->SetFogInscatteringColor(FLinearColor(.021,.05,.084)+FLinearColor(.035,.039,.045)*Bank);
        CityFog->SetStartDistance(36+92*Bank);
    }
    PrecipitationDrift+=Air*Interval;
    for(int K=Runoff.Num()-1;K>=0;--K)
    {
        auto& Drop=Runoff[K];
        Drop.Age+=Interval;
        Drop.Vel+=((Air-Drop.Vel)*.51-Up*982)*Interval;
        Drop.Pos+=Drop.Vel*Interval;
        if(Drop.Age>1.4f || Drop.Pos.Z<=Drop.Floor)
        {
            if(Drop.Age<1.4f)Mist.Puff({Drop.Pos.X,Drop.Pos.Y,Drop.Floor+1.},Eye,2.4,{.34,.53,.71,.28});
            Runoff.RemoveAtSwap(K);continue;
        }
        G.Line(Drop.Pos,Drop.Pos-Drop.Vel*.009,Drop.Radius*.53,{.31,.48,.61,.16});
        Mist.Puff(Drop.Pos,Eye,Drop.Radius*2.15f,{.72,.8,.94,.38});
    }
    auto Wrap=[](double X,double R){return X-2*R*FMath::FloorToDouble((X+R)/(2*R));};
    if(N.Pos.X>330 && N.Pos.X<9500 && N.Pos.Z>-190)
    {
        FRandomStream Cloud(2847);
        for(int K=0;K<1850;K++)
        {
            const FVector Cell(Cloud.FRandRange(-1140,1140),Cloud.FRandRange(-1140,1140),Cloud.FRandRange(-720,720));
            const float Seed=Cloud.FRand(), Cycle=Cloud.FRand(), Size=Cloud.FRand();
            if(Seed>.21f+.79f*Shower)continue;
            // Ice has less terminal velocity. Its bright faces tumble.
            const bool Pellet=Cycle<Ice;
            const double Fall=Pellet?775.+215*Size:1480.+563*Size;
            const FVector Origin=Cell+PrecipitationDrift*(.8+Size*.42)-Up*(Time*Fall)-N.Pos;
            FVector P=N.Pos+FVector(Wrap(Origin.X,1140.),Wrap(Origin.Y,1140.),Wrap(Origin.Z,720.)+470.);
            if(P.Z<-76 || !S.Wet(P))continue;
            const double Distance=FVector::Dist(P,Eye);
            if(Distance<69 || Distance>1470)continue;
            const float Fade=FMath::SmoothStep(69.,167.,Distance)*(1-FMath::SmoothStep(941.,1470.,Distance));
            const float Spark=FMath::Square(FMath::Sin(Time*(14+Size*7)+K));
            if(Pellet)
            {
                const FVector Tilt=FVector::CrossProduct(Up,Air).GetSafeNormal()*FMath::Sin(Time*11+K);
                P+=Tilt*5;
                const FVector Trail=(Up*Fall-Air)*.004+Tilt*1.3;
                const float Rho=FMath::Min(.83,Distance*.0014)*(.49+.66*Size);
                Mist.Puff(P,Eye,Rho*3.f,{.67,.81,.97,Fade*(.17f+.46f*Spark)});
                G.Line(P,P+Trail,Rho*.60,{.51,.58,.71,Fade*(.058f+.149f*Spark)});
            }
            else
            {
                const FVector Trail=(Up*Fall-Air)*(.008+.005*Seed);
                G.Line(P,P+Trail,FMath::Min(.32,Distance*.00054),{.19,.31,.41,Fade*(.027f+.062f*Spark)});
            }
        }
        // Ballistic impacts of cold pellets and rebounding rain crowns.
        FRandomStream GroundSeed(1731);
        for(int K=0;K<128;K++)
        {
            const float Phase=FMath::Frac(Time*1.53f+K*.617f);
            const double X=GroundSeed.FRandRange(-740,740),Y=GroundSeed.FRandRange(-740,740);
            const float Type=GroundSeed.FRand();
            FVector P=N.Pos+FVector(Wrap(X-N.Pos.X,740.),Wrap(Y-N.Pos.Y,740.),0);
            if(Phase>.56f || !S.Wet(P) || Type>.19f+.81f*Shower)continue;
            P.Z=S.Ground(P,86)+1;
            if(S.Water(P) && P.Z<-81)P.Z=-76;
            if(P.Z< -100)continue;
            const float A=Phase*(1/.56f);
            const float H=Ice>Type?19.f:7.f;
            FVector Drop=P+Forward(K*137)*A*16+Up*H*4*A*(1.-A)+Air*(.044*A);
            Mist.Puff(Drop,Eye,1.82f,{.62,.72,.84,(1-A)*.49f});
            Mist.Puff(P+Up*2.,Eye,5+12*A,{.35,.46,.62,.085f*(1-A)});
        }
    }
}
