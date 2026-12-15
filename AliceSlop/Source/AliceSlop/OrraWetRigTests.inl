{
    struct FClothReading
    {
        FVector Front{}, Back{}, Ribbon{}, Waist{};
        double TravelFrom(const FClothReading& Still) const
        {
            // Compare in the direction of travel after subtracting the
            // resting wet silhouette. Vertical sag is not wind deflection.
            return .5*(Still.Front.X-Front.X+Still.Back.X-Back.X);
        }
    };
    FOrraMoisture DrySkirt, SoakedSkirt;
    SoakedSkirt.Saturate(1);
    auto ReadHem=[](int Hz,float Speed,const FOrraMoisture* WaterState,bool Restart=false)
    {
        FOrraDrape Skirt;
        const auto Front=Skirt.Bind(FVector(25,0,34),2);
        const auto Back=Skirt.Bind(FVector(-39,0,34),2);
        const auto Ribbon=Skirt.Bind(FVector(25,0,34),5);
        if(Restart)
        {
            FOrraFabricAir Sideways{FVector(0,420,0),.42,0};
            for(int K=0;K<22;++K)
                Skirt.Step(1.f/60,K/60.f,{},50,.9f,0,0,false,{},&Sideways,WaterState);
            Skirt.Reset();
        }
        FOrraFabricAir Airflow{FVector(Speed,0,0),0,0};
        for(int K=0;K<Hz;++K)
            Skirt.Step(1.f/Hz,float(K)/Hz,{},0,Speed/540.f,0,0,false,{},&Airflow,WaterState);
        return FClothReading{Skirt.Offset(Front),Skirt.Offset(Back),Skirt.Offset(Ribbon),Skirt.Nodes[8].D};
    };
    const auto DryStill=ReadHem(60,0,&DrySkirt), WetStill=ReadHem(60,0,&SoakedSkirt);
    const auto DryRun=ReadHem(60,540,&DrySkirt), WetRun=ReadHem(60,540,&SoakedSkirt);
    const auto LegacyRun=ReadHem(60,540,nullptr);
    Verify(DryStill.Front.IsZero() && DryStill.Back.IsZero() &&
        DryRun.Front.Equals(LegacyRun.Front,.00001) && DryRun.Back.Equals(LegacyRun.Back,.00001),
        TEXT("Yard dry guides remain unchanged at rest and while running"));
    Verify(WetStill.Front.Z<-.3 && WetStill.Back.Z<-.3 && WetStill.Front.X<0 && WetStill.Back.X>0 &&
        WetStill.Waist.IsZero() && WetRun.Waist.IsZero(),
        TEXT("Yard soaked skirt settles downward and inward at rest"));
    const double DryTravel=DryRun.TravelFrom(DryStill), WetTravel=WetRun.TravelFrom(WetStill);
    Verify(WetTravel>.2 && WetTravel<DryTravel*.86,
        TEXT("Yard retained water reduces motion relative to each resting silhouette"));
    const auto Restarted=ReadHem(60,540,&SoakedSkirt,true);
    Verify(Restarted.Front.Equals(WetRun.Front,.00001) && Restarted.Back.Equals(WetRun.Back,.00001) &&
        Restarted.Ribbon.Equals(WetRun.Ribbon,.00001),TEXT("Yard pose reset clears panel and ribbon history, preserving water"));
    const auto SlowFrame=ReadHem(30,540,&SoakedSkirt), FastFrame=ReadHem(120,540,&SoakedSkirt);
    Verify(WetRun.Front.Equals(SlowFrame.Front,.23) && WetRun.Front.Equals(FastFrame.Front,.23) &&
        WetRun.Back.Equals(SlowFrame.Back,.23) && WetRun.Back.Equals(FastFrame.Back,.23),
        TEXT("Yard wet skirt travel agrees at 30, 60 and 120 fps"));
    UE_LOG(LogTemp,Display,TEXT("YARD wet drape test, induced travel %.2f dry, %.2f wet, resting wet sag %.2f cm"),
        DryTravel,WetTravel,-WetStill.Front.Z);
}
