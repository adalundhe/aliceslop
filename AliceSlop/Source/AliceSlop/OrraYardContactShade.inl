// DrawWorld, after the common rig lift. Both the cast and Shadows attach
// directly to the world root. Submitting in that frame also matches Decks.
auto& Traces=R.FootTrace;
Traces.Begin(Time,CutPose,S.Deaths);
for(const auto& BootPart : R.Parts)
{
    if(!BootPart.Flex || !BootPart.Flex->FootRig || !BootPart.Mesh->IsVisible())continue;
    const auto& LegRig=*BootPart.Flex;
    const auto& Tread=LegRig.Tread();
    if(Tread.IsEmpty() || Tread.Num()!=LegRig.Outsole.Num())continue;

    // Below the sole seam the ankle weight is one. Apply the same knee,
    // ankle and deformed toe chain as Flex::Pose, including the final lift.
    const FTransform& BootFrame=BootPart.Mesh->GetRelativeTransform();
    const FVector Ankle=BootFrame.TransformPosition(
        LegRig.Joint+LegRig.LastJoint.RotateVector(LegRig.Tip-LegRig.Joint));
    const FQuat BootAxis=BootFrame.GetRotation()*LegRig.LastJoint*LegRig.LastTip;
    FVector Across=BootAxis.GetAxisY().GetSafeNormal2D();
    if(Across.IsNearlyZero())Across=FVector::RightVector;
    const FVector Along(Across.Y,-Across.X,0.);
    FOrraFootTrace::FPad Contacts[3];
    float Closest=7.f;
    for(int32 DeckId=0; DeckId<S.Decks.Num(); ++DeckId)
    {
        const auto& Deck=S.Decks[DeckId];
        const FVector Limit=Deck.Size*.5;
        const FVector OffsetToBoot=Ankle-Deck.Center;
        // The longest NV01 ray from the ankle is under 25 cm.
        if(FMath::Abs(OffsetToBoot.X)>Limit.X+30. || FMath::Abs(OffsetToBoot.Y)>Limit.Y+30. ||
           !S.On(Deck.Gate))continue;
        auto DeckHeight=[&](const FVector& Point)
        {
            return Deck.Center.Z+(Point.X-Deck.Center.X)*Deck.Slope+(Point.Y-Deck.Center.Y)*Deck.CrossSlope;
        };
        if(FMath::Abs(Ankle.Z-DeckHeight(Ankle))>40.)continue;

        // Follow heel, metatarsals and toe box separately through rollover.
        // A partial plant shifts the centroid toward the supported edge.
        struct FPadShade
        {
            FVector Sum=FVector::ZeroVector;
            FVector PrintSum=FVector::ZeroVector;
            double Touch=0.;
            double Weight=0.;
            int32 Count=0;
        } Pads[3];
        for(int32 SampleId=0; SampleId<Tread.Num(); ++SampleId)
        {
            const FVector& Rest=LegRig.Outsole[SampleId];
            if(Rest.Z> -8.6)continue; // lower 1.3 cm of Nell's measured outsole
            FPadShade& ZoneShade=Pads[Rest.X<4. ? 0 : Rest.X<16. ? 1 : 2];
            ++ZoneShade.Count;
            const FVector Point=Ankle+BootAxis.RotateVector(Tread[SampleId]);
            if(FMath::Abs(Point.X-Deck.Center.X)>Limit.X || FMath::Abs(Point.Y-Deck.Center.Y)>Limit.Y)continue;
            const double Gap=Point.Z-DeckHeight(Point);
            if(Gap< -1.5 || Gap>=7.)continue;
            Closest=FMath::Min(Closest,float(Gap));
            const double Touch=1.-FMath::SmoothStep(.12,.94,Gap);
            ZoneShade.PrintSum+=Point*Touch;
            ZoneShade.Touch+=Touch;
            const double Weight=1.-FMath::SmoothStep(.25,7.,Gap);
            ZoneShade.Sum+=Point*Weight;
            ZoneShade.Weight+=Weight;
        }

        for(int32 Zone=0; Zone<3; ++Zone)
        {
            const FPadShade& ZoneShade=Pads[Zone];
            if(!ZoneShade.Count || ZoneShade.Weight<.01*ZoneShade.Count)continue;
            const double Support=ZoneShade.Weight/ZoneShade.Count;
            const FVector Centre=ZoneShade.Sum/ZoneShade.Weight;
            const float ContactWeight=float(ZoneShade.Touch/ZoneShade.Count);
            if(ContactWeight>Contacts[Zone].Weight)
            {
                FVector PrintCentre=ZoneShade.PrintSum/ZoneShade.Touch;
                PrintCentre.Z=DeckHeight(PrintCentre);
                Contacts[Zone]={PrintCentre,Along,DeckId,ContactWeight};
            }
            // Measured NV01 contact widths are 6.4, 10.5 and 8.7 cm.
            // Feather the edges beyond the silhouette on a supported foot.
            constexpr double Lengths[]={6.,7.6,4.7}, Widths[]={5.2,7.1,5.6};
            const double Scale=FMath::Sqrt(Support);
            const float Darkness=float((Zone==2?.34:.46)*Support);
            const int32 BaseIndex=Shade.P.Num();
            auto Put=[&](FVector P,float Alpha)
            {
                // Clip to the actual deck. Never bridge a ledge to the paving.
                P.X=FMath::Clamp(P.X,Deck.Center.X-Limit.X,Deck.Center.X+Limit.X);
                P.Y=FMath::Clamp(P.Y,Deck.Center.Y-Limit.Y,Deck.Center.Y+Limit.Y);
                P.Z=DeckHeight(P)+.24;
                Shade.V(P,FVector::UpVector,FLinearColor(0.f,0.f,0.f,Alpha));
            };
            Put(Centre,Darkness);
            constexpr int32 Sides=12;
            for(int32 K=0; K<Sides; ++K)
            {
                const double Angle=UE_TWO_PI*K/Sides;
                const FVector Radius=(Along*(Lengths[Zone]*FMath::Cos(Angle))+
                                     Across*(Widths[Zone]*FMath::Sin(Angle)))*Scale;
                Put(Centre+Radius*.58,Darkness*.72f);
                Put(Centre+Radius,0.f);
                const int32 A=BaseIndex+1+2*K, B=BaseIndex+1+2*((K+1)%Sides);
                Shade.Ind.Append({BaseIndex,B,A, A,B,B+1, A,B+1,A+1});
            }
        }
    }
    Traces.Plant(LegRig.Side>0?1:0,Time,Closest,Contacts,S.BootWater,float(N.Vel.Size2D()),
        S.Landing>0.f?float(S.LandingSpeed):0.f,N.Grounded);
}
Traces.Last=Time;
if(YardRecord && YardFrame>=0)
    UE_LOG(LogTemp,Display,TEXT("FANLIGHT soles %d %.3f %.3f %d %d"),YardFrame,
        Traces.Boots[0].Gap,Traces.Boots[1].Gap,Traces.Marks.Num(),Shade.P.Num());

// Use the bound deck plane for the whole lifetime. Clip every pad to
// its own support, including on ramps and across the edge of a step.
for(const auto& Mark : Traces.Marks)
{
    const auto& PrintPad=Mark.Pad;
    if(!S.Decks.IsValidIndex(PrintPad.Deck))continue;
    const auto& Deck=S.Decks[PrintPad.Deck];
    if(!S.On(Deck.Gate))continue;
    const FVector Limit=Deck.Size*.5;
    auto Surface=[&](FVector P)
    {
        P.X=FMath::Clamp(P.X,Deck.Center.X-Limit.X,Deck.Center.X+Limit.X);
        P.Y=FMath::Clamp(P.Y,Deck.Center.Y-Limit.Y,Deck.Center.Y+Limit.Y);
        P.Z=Deck.Center.Z+(P.X-Deck.Center.X)*Deck.Slope+(P.Y-Deck.Center.Y)*Deck.CrossSlope;
        return P;
    };
    if(FVector::DistSquared(Surface(PrintPad.Centre),PrintPad.Centre)>.01)continue;
    const FVector Across(-PrintPad.Along.Y,PrintPad.Along.X,0.);
    const float Age=Time-Mark.Start;
    const bool Wet=Mark.Water>.03f;
    if(Wet)
    {
        const float Fade=1.f-FMath::SmoothStep(.08f,Mark.Life(),Age);
        const float Opacity=.30f*Mark.Water*Fade;
        if(Opacity>.003f)
        {
            constexpr double Length[]={4.2,5.1,3.3}, Width[]={2.95,4.65,3.9};
            const double Pressure=.54+.46*FMath::SmoothStep(.04f,.48f,PrintPad.Weight);
            const int32 Base=Shade.P.Num();
            auto Ink=[&](FVector P,float Alpha)
            {
                Shade.V(Surface(P)+FVector(0,0,.14),FVector::UpVector,FLinearColor(.005f,.008f,.012f,Alpha));
            };
            Ink(PrintPad.Centre,Opacity);
            constexpr int32 Rim=10;
            for(int32 K=0; K<Rim; ++K)
            {
                const double Angle=UE_TWO_PI*K/Rim;
                const FVector Extent=(PrintPad.Along*(Length[Mark.Zone]*FMath::Cos(Angle))+
                    Across*(Width[Mark.Zone]*FMath::Sin(Angle)))*Pressure;
                Ink(PrintPad.Centre+Extent*.77,Opacity*.86f);
                Ink(PrintPad.Centre+Extent,0.f);
                const int32 A=Base+1+2*K, B=Base+1+2*((K+1)%Rim);
                Shade.Ind.Append({Base,B,A, A,B,B+1, A,B+1,A+1});
            }
        }
    }
    if(Mark.Impact<.05f || Age>=.41f)continue;
    // Two short wisps or three small drops per impact. Evaluate directly
    // from time of contact, with no random numbers sampled on later draws.
    for(int32 K=0; K<(Wet?3:2); ++K)
    {
        const FVector Drift=Across*(K==0?-1.:1.)+PrintPad.Along*(K==2?.85:-.32-.42*K);
        const FVector Origin=Surface(PrintPad.Centre+Drift*(2.8+Age*(11.+22.*Mark.Impact)));
        if(Wet)
        {
            const double Height=Age*(50.+41.*Mark.Impact+9.*K-490.*Age);
            if(Height<=0.)continue;
            const float Glint=.42f*Mark.Water*Mark.Impact*float(FMath::Min(1.,Height*1.5));
            Mist.Puff(Origin+FVector(0,0,Height),Eye,.38f+.23f*Mark.Impact,{.54f,.69f,.78f,Glint});
        }
        else
        {
            const float U=Age/.41f;
            const float Density=.058f*Mark.Impact*FMath::SmoothStep(0.f,.09f,U)*FMath::Square(1.f-U);
            Mist.Puff(Origin+FVector(0,0,1.1+U*(4.+1.4*K)),Eye,2.3f+6.f*U,{.39f,.27f,.17f,Density});
        }
    }
}
