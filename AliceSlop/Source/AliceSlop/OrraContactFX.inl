// Material at the point of contact decides what leaves the surface.
// A parry strikes a bright spray. A glance at oak leaves curling splinters.
{
    float Brightest=0;
    FVector Hotspot=N.Pos;
    FLinearColor FlashColour(.91,.55,.22);
    for(const auto& Mark:S.Contacts)
    {
        const float Age=Time-Mark.Time;
        if(Age<0 || Age>.86f || FVector::DistSquared(Eye,Mark.Point)>1800.*1800.)continue;
        const bool Chaff=Mark.Body==EOrraBody::Wood || Mark.Body==EOrraBody::Paper || Mark.Body==EOrraBody::Fabric;
        const bool Brittle=Mark.Body==EOrraBody::Stone || Mark.Body==EOrraBody::Glass;
        const bool Steel=Mark.Body==EOrraBody::Metal;
        const bool Liquid=Mark.Body==EOrraBody::Flesh || Mark.Body==EOrraBody::Bone;
        const bool Glint=Steel || Brittle;
        const bool Catch=Mark.Type==3;
        const float Power=Mark.Force;
        FVector Out=(Mark.Point-N.Pos).GetSafeNormal2D();
        if(Mark.Type!=1 && Mark.Type!=6)Out*=-1;
        const FVector Across=FVector::UpVector^Out;
        const FVector Fan=Mark.Blow==EOrraBlow::Drop?FVector::UpVector:
            (Across*(S.Combo==1?-1:1)+FVector::UpVector*.26).GetSafeNormal();
        FRandomStream Dust(3153*Mark.Serial+145);
        const FLinearColor Heat=Mark.Body==EOrraBody::Glass?FLinearColor(.43,.87,1):
            Catch?FLinearColor(1,.77,.39):FLinearColor(1,.37,.107);
        const float Flare=(Glint?Catch?2300.f:940.f:0.f)*Power*FMath::Exp(-36.f*Age);
        if(Flare>Brightest){Brightest=Flare;Hotspot=Mark.Point-Out*26;FlashColour=Heat;}
        if(Glint)Mist.Puff(Mark.Point,Eye,(Catch?84:44)*Power,Heat*(1.7f*FMath::Exp(-24.f*Age)));
        if(Age<.29f && Liquid)
        {
            // Thin fluid sheets tear along the gesture, then fall away.
            for(int Strand=0;Strand<13;++Strand)
            {
                const FVector Flow=Fan*Dust.FRandRange(-237,532)+Out*Dust.FRandRange(35,308)+
                    FVector::UpVector*Dust.FRandRange(-125,320);
                auto Point=[&](double A){return Mark.Point+Flow*Power*A-FVector::UpVector*537*A*A;};
                const float Size=Dust.FRandRange(.78f,3.46f)*Power*(1-Age/.29f);
                const FVector A=Point(FMath::Max(0.f,Age-.071f)),B=Point(Age);
                G.Face(A-Size*Across,A+Size*Across,B+FVector::UpVector*Size*1.54,B-FVector::UpVector*Size,
                    {.216,.003,.008,.006});
            }
        }
        const int Count=Catch?56:Chaff?29:Glint?33:16;
        for(int K=0;K<Count;++K)
        {
            const double A=Age-Dust.FRandRange(0,.042);
            const float Life=Dust.FRandRange(.22,.72);
            const float Speed=Dust.FRandRange(136,Glint?660:385)*(.48f+.72f*Power);
            FVector Vel=(Out*Dust.FRandRange(-.74,1.)+Across*Dust.FRandRange(-1.,1.)+
                FVector::UpVector*Dust.FRandRange(-.63,1.14)).GetSafeNormal()*Speed;
            const float Radius=Dust.FRandRange(.36f,1.8f);
            if(A<=0 || A>=Life)continue;
            const float Fade=1-A/Life;
            const double Drag=Chaff?3.1:1.04;
            const FVector P=Mark.Point+Vel*((1-FMath::Exp(-Drag*A))/Drag)-FVector::UpVector*(Chaff?298:535)*A*A;
            if(P.Z<S.Ground(Mark.Point,10))continue;
            if(Glint)
            {
                const FVector Tail=P-(Vel-FVector::UpVector*1070*A)*.017;
                G.Line(P,Tail,.16+.36*Radius*Fade,{Heat.R,Heat.G,Heat.B,.42f*Fade});
                Mist.Puff(P,Eye,(1+Radius*2)*Fade,{Heat.R,Heat.G,Heat.B,.76f*Fade});
            }
            else if(Chaff)
            {
                const FVector Edge=Forward(K*139+Age*549)*Radius;
                const FVector Spine=(Out*FMath::Sin(K+Age*24)+FVector::UpVector*FMath::Cos(K+Age*24))*Radius*4;
                G.Face(P-Edge,P+Edge,P+Spine+Edge*.37,P+Spine-Edge*.23,{.43,.26,.128,0});
            }
            else if(Liquid)G.Line(P,P-Vel*.011,.38*Radius,{.27,.003,.006,.009});
            else Mist.Puff(P,Eye,6*Fade,{.26,.49,.57,.35f*Fade});
        }
    }
    ContactLamp->SetWorldLocation(Hotspot);
    ContactLamp->SetLightColor(FlashColour);
    ContactLamp->SetIntensity(Brightest);
}
