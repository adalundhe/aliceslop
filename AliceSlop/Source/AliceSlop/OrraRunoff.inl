// Seed beads in the actual animated vertex buffer. While pinned, the
// drop stretches along the surface. Separation inherits surface velocity.
if(R.Soak>.085f && !Dead && !Statue && !(!E && N.Swimming) &&
    (!E || (E->Kind!=EKind::Shade && E->Kind!=EKind::Veil)) &&
    FVector::DistSquared(Pos,Eye)<1260.*1260.)
{
    const bool Hero=!E;
    const int Num=Hero?97:E->Boss()?86:37;
    const float Range=(Pos-Eye).Size();
    const float Reach=1-FMath::SmoothStep(540.f,1260.f,Range);
    if(R.Beads.Num()!=Num)R.Beads.SetNum(Num);
    FRandomStream Source(3612+1147*j);
    for(int k=0;k<Num;++k)
    {
        auto& Part=R.Parts[Source.RandRange(0,R.Parts.Num()-1)];
        if(!Part.Mesh->GetNumSections())continue;
        const int Slot=Source.RandRange(0,Part.Mesh->GetNumSections()-1);
        const auto* Sec=Part.Mesh->GetProcMeshSection(Slot);
        if(!Sec || !Sec->ProcVertexBuffer.Num())continue;
        const auto& V=Sec->ProcVertexBuffer[Source.RandRange(0,Sec->ProcVertexBuffer.Num()-1)];
        const FTransform& Tm=Part.Mesh->GetComponentTransform();
        const FVector SurfaceP=Tm.TransformPosition(V.Position);
        const FVector Normal=Tm.TransformVectorNoScale(V.Normal);
        auto& Drop=R.Beads[k];
        const float Weight=Source.FRandRange(.096f,.972f);
        const float Clock=Time*Source.FRandRange(.35f,1.28f)+k*.381966f;
        const float Age=FMath::Frac(Clock);
        const bool Spill=!CutPose && Drop.Cycle>=0 && Drop.Cycle<FMath::FloorToInt(Clock);
        Drop.Cycle=FMath::FloorToInt(Clock);
        const FVector Motion=((SurfaceP-Drop.Last)/FMath::Max(.003f,Dt)).GetClampedToMaxSize(880.);
        Drop.Last=SurfaceP;
        // The face, hair and fingers have their own continuous film.
        // Never stamp camera-facing bright puffs on these surfaces. Keep
        // the RNG sequence and contact history stable for every other bead.
        if(Hero && (Part.Key==TEXT("head") || Part.Key.StartsWith(TEXT("arm"))))continue;
        if(R.Soak<Weight || SurfaceP.Z<Floor+2)continue;
        const float Size=FMath::Min(.46f,.11f+Range*.00025f)*(.51f+.67f*Weight);
        const FVector Down=(Normal*Normal.Z-FVector::UpVector).GetSafeNormal();
        const FVector Start=SurfaceP+Normal*Size;
        const FVector Tail=Start+Down*(Size*(.6f+7.5f*Age*Age));
        if(Spill && (Normal.Z<-.33 || Motion.SizeSquared()>205.*205.) && Runoff.Num()<162)
        {
            Runoff.Add({Tail,Motion*.81+Normal*15+Down*16,Size,Floor,0.f});
        }
        if(Normal.Dot(Eye-SurfaceP)<0)continue;
        const float Sheen=Reach*(.67f+.33f*FMath::Sin(Clock*UE_TWO_PI));
        G.Line(Start,Tail,Size*.57,{.15,.25,.31,.13f*Sheen});
        // The streak remains. Fade the distant glint before individual
        // droplets become resolvable against cloth.
        const float Glint=Hero?FMath::SmoothStep(254.f,445.f,Range):1.f;
        if(Glint>0)Mist.Puff(Tail,Eye,Size*2.26f,{.65,.86,.96,.55f*Sheen*Glint});
    }
}
