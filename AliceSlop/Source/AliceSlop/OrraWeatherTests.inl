// Included by AOrraPawn::SelfTest. These are live perception checks with
// the same watch, walls, listener and sound reports as regular play.
{
    FOrraSim Weather;
    const FVector Station(3450,4260,475);
    const FVector Quay(3110,204,0);
    const FVector Bridge(7130,-122,1060);
    Weather.Pall=1;
    Weather.Night=135;
    Weather.Nell.Pos=Station;
    Verify(Weather.Storm() && Weather.RainStrength()>.8f &&
           Weather.Sleet(Station)>.9f && Weather.Sleet(Bridge)>.8f &&
           Weather.Sleet(Quay)==0 && Weather.ClockFace().Contains(TEXT("Sleet")),
           TEXT("ice on the station and viaduct, rain on the lower quay"));
    const double OpenWind=Weather.Breeze(Station).Size();
    Weather.Pall=2;
    Verify(!Weather.Wet(Station) && Weather.Sleet(Station)==0 &&
           Weather.Breeze(Station).Size()<OpenWind*.3,
           TEXT("the Pall shields its occupants from sleet and gusts"));
    Weather.Filled=Weather.Valve=true;
    Verify(Weather.Arrived() && Weather.Wet(Station) && Weather.Sleet(Station)==0,
           TEXT("sprinklers restore the railway without letting ice through the roof"));
    Weather.Pall=0;
    Weather.Night=205;
    Weather.Nell.Pos=Quay;
    Verify(!Weather.Wet(Quay) && Weather.FogBank(Quay)>.8f &&
           Weather.FogBank(Bridge)==0 && Weather.FogBank({3900,0,-480})==0 &&
           Weather.ClockFace().Contains(TEXT("Fog")),
           TEXT("canal fog drifts beneath the roof and thins with height"));
    bool Bounded=true;
    float PriorRain=Weather.RainStrength();
    for(int k=1;k<=720;++k)
    {
        Weather.Night=FMath::Fmod(205.f+.5f*k,360.f);
        const float Rain=Weather.RainStrength();
        const float Ice=Weather.Sleet(Station);
        const float Bank=Weather.FogBank(Quay);
        const FVector Wind=Weather.Breeze(Bridge);
        Bounded &= Rain>=0 && Rain<=1 && Ice>=0 && Ice<=1 && Bank>=0 && Bank<=1 &&
            Wind.Z==0 && !Wind.ContainsNaN() && FMath::Abs(PriorRain-Rain)<.04f;
        PriorRain=Rain;
    }
    Verify(Bounded,TEXT("weather is bounded and rain is continuous at all four watch changes"));

    auto Sees=[&](float Clock,double Range,bool Blocked)
    {
        FOrraSim Trial;
        Trial.Night=Clock; Trial.Time=1;
        Trial.Decks.Add({{3600,0,0},{2500,1800,30}});
        Trial.Nell.Pos={3240+Range,0,0};
        auto& Witness=Trial.Enemies.AddDefaulted_GetRef();
        Witness.Home=Witness.Pos=Witness.Origin={3240,0,0};
        Witness.Active=true; Witness.Yaw=0;
        if(Blocked)Trial.Walls.Add({FBox::BuildAABB({3340,0,135},{8,225,150})});
        Trial.TickAI(.01f);
        return Witness.LastSight==Trial.Time;
    };
    Verify(Sees(135,800,false) && !Sees(205,800,false) &&
           Sees(205,210,false) && !Sees(205,210,true),
           TEXT("fog hides a distant crossing and preserves close sight and solid cover"));
    auto Hears=[](double Z,float Clock)
    {
        FOrraSim Trial;
        Trial.Pall=1; Trial.Night=Clock; Trial.Time=1;
        Trial.Decks.Add({{3700,4260,Z},{2500,1800,30}});
        Trial.Nell.Pos={3950,4260,Z};
        auto& Witness=Trial.Enemies.AddDefaulted_GetRef();
        Witness.Home=Witness.Pos=Witness.Origin={3450,4260,Z};
        Witness.Active=true; Witness.Yaw=180;
        Trial.Noise(Trial.Nell.Pos,1200);
        Trial.TickAI(.01f);
        return Witness.Suspicion>0 && !Witness.Alert && Witness.LastSight<0;
    };
    Verify(Hears(0,135) && !Hears(475,135) && Hears(475,205),
           TEXT("station sleet masks an unseen sound that carries through rain alone"));
}
