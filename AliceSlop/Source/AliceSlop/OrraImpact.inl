// Read damage at the rig. The simulation and its random stream are untouched.
// Keep the impact fixed at contact even if the witness recoils or vanishes.
for(int32 Id=0;Id<S.Enemies.Num();++Id)
{
    const auto& Victim=S.Enemies[Id];
    auto& Last=Rigs[Id+1].LastHealth;
    if(Last>Victim.HP && Victim.HitFlash>0 && Victim.Present)
    {
        const float High=Victim.Kind==EKind::Crawler || Victim.Kind==EKind::Drowned?46:
            Victim.Boss() && Victim.Kind!=EKind::Paper && Victim.Kind!=EKind::Vesper ? 175 : 110;
        const auto D=(Victim.Pos-N.Pos).GetSafeNormal2D();
        if(Impacts.Num()>=20)Impacts.RemoveAt(0);
        Impacts.Add({Victim.Pos+FVector(0,0,High), D, Time, Victim.HP<=0?1.4f:1.f, Victim.Kind, Id*187+int(Time*64)});
    }
    Last=Victim.HP;
}
for(int32 I=Impacts.Num()-1;I>=0;--I)
{
    const auto& Fx=Impacts[I];
    const bool Spark=Fx.Kind==EKind::Hearse || Fx.Kind==EKind::Gutter || Fx.Kind==EKind::Widow;
    const bool Spent=Fx.Kind==EKind::Veil || Fx.Kind==EKind::Shade || Fx.Kind==EKind::Moth;
    const bool Wax=Fx.Kind==EKind::Choir || Fx.Kind==EKind::Paper;
    const float Age=Time-Fx.Time;
    const bool Raining=S.Wet(Fx.Origin);
    const float Life=Spark || Spent ? .69f : Raining?3.8f:16.f;
    if(Age<0 || Age>Life){Impacts.RemoveAtSwap(I);continue;}
    if(FVector::DistSquared(N.Pos,Fx.Origin)>2000.*2000.)continue;
    const FLinearColor Colour=Spark?FLinearColor(1,.38,.093,.47f*(1-Age/Life)):
        Spent?FLinearColor(.15,.43,.48,.18f*(1-Age/Life)):
        Wax?FLinearColor(.51,.329,.151,0):FLinearColor(.315,.003,.008,0);
    FRandomStream Scatter(Fx.Seed);
    for(int k=0;k<24;++k)
    {
        auto Range=[&](float A,float B){return Scatter.FRandRange(A,B);};
        const float Angle=Range(-180,180);
        FVector Axis=Forward(Angle);
        FVector V=(Fx.Travel*Range(80,253)+Axis*Range(45,235)+FVector(0,0,Range(-73,263)))*Fx.Spread;
        float Radius=Range(.54,2.38)*Fx.Spread;
        auto Flight=[&](float T){return Fx.Origin+V*T-FVector(0,0,(Spent?-149:649)*T*T);};
        FVector A=Flight(Age);
        if(Age<1.23f && (Spent || A.Z>S.Ground(FVector(A.X,A.Y,Fx.Origin.Z),0)))
        {
            FVector B=Flight(FMath::Max(0.f,Age-(Spark?.051f:.027f)));
            if(Wax)G.Box(A,{Radius*2,Radius*3,Radius},{Angle,Age*411.,Angle+Age*420.},Colour);
            else G.Line(A,B,Radius*(Spark?.56f:1.f),Colour);
        }
        else if(!Spark && !Spent)
        {
            // Intersect the arc with the deck at its landing point. Runoff
            // shrinks spots rapidly on streets that lose the Pall.
            float GroundZ=S.Ground(Fx.Origin,0);
            if(GroundZ< -90)continue;
            float T=(V.Z+FMath::Sqrt(V.Z*V.Z+2596.*(Fx.Origin.Z-GroundZ)))/1298.;
            FVector Spot=Flight(T);
            const float SurfaceZ=S.Ground(Spot,35);
            if(FMath::Abs(SurfaceZ-GroundZ)>34 || Age<T)continue;
            Spot.Z=SurfaceZ+.62+.012*k;
            float R=Radius*2.94f*FMath::Clamp((Life-Age)/(Life*.41f),0.f,1.f);
            FVector X=Axis*R,Y=Forward(Angle+90)*R*.51;
            for(int Side:{-1,1})
                G.Face(Spot-X,Spot-X*.54+Y*Side,Spot+X*.62+Y*Side*.77,Spot+X,Colour*.62f);
        }
    }
}
