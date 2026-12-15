// What the player can see while the sound is masked. Discs mark discrete
// impacts, including the footsteps stored by the Sexton.
// Sparks tear off the shoes where the Hearse brakes, not at the centre of
// its collision volume. The same contact throws spray in flooded courtyards.
if(E->Kind==EKind::Hearse && E->Shape==EShape::Line &&
    (Swing || (E->State==EAct::Recover && E->Duration-E->Timer<.34f)))
{
    const FVector Axis=Forward(ActorYaw), Lateral=Forward(ActorYaw+90);
    const float Mass=Swing?FMath::SmoothStep(.03f,.51f,T):FMath::Max(0.f,1-(E->Duration-E->Timer)*2.94f);
    for(int n=0;n<70;n++)
    {
        const float Age=FMath::Frac(Time*3.3f+n*.618034f);
        const float Side=n%2?1.f:-1.f;
        const float Spray=(n%5==0?.94f:.42f)*Mass;
        FVector Shoe=Pos+Axis*(300.-194.*(n%4))+Lateral*Side*(157.+81*Age);
        FVector Spot=Shoe-Axis*(Age*(220+17*(n%7)))+FVector(0,0,18+Spray*182*Age*(1-Age));
        G.Line(Spot,Spot-Axis*(4+24*Age),.36f+.63f*Mass,{.99,.42,.11,Spray*(1-Age)});
    }
}
if((E->Kind==EKind::Widow || E->Kind==EKind::Vale) && E->State==EAct::Recover)
{
    const float Landed=(E->Duration-E->Timer)*2.35f;
    if(Landed<1)for(int n=0;n<32;n++)
    {
        FVector Axis=Forward(n*137.51f);
        FVector Start=Pos+Axis*(S.BodyRadius(*E)+Landed*(100+13*(n%8)));
        Start.Z+=4+Landed*(1-Landed)*(111+31*(n%9));
        G.Box(Start,{6.2,3.1,.71},{Landed*412,n*137.,Landed*560},
            n%4 ? FLinearColor(.23,.016,.022,0):FLinearColor(.48,.32,.21,0));
    }
}
if(E->Kind==EKind::Sweep)
{
    G.Line(Pos+FVector(0,0,225),FVector(E->Home.X,3745,1370),2.2,{.31,.235,.14,.07});
}
if(E->Kind==EKind::Plate && (Wind || Swing))
{
    const FVector Lens=Pos+Forward(E->Yaw)*52+FVector(0,0,138);
    G.Ring(Lens,13+T*19,3,White,0,360,true,E->Yaw);
    if(Swing)
        for(int k=-3;k<=3;k++)G.Line(Lens,Lens+Forward(E->Yaw+5*k)*166,2,White);
}
if((Wind || Swing) && E->Shape==EShape::Disc &&
   (E->Kind==EKind::Knell || E->Kind==EKind::Moth || E->Kind==EKind::Gutter))
{
    const FLinearColor Blood(.54,.012,.014,.08), Bone(.95,.65,.47,.14);
    auto Grave=[&](FVector Spot)
    {
        Spot.Z+=10;
        G.Ring(Spot,E->Reach,3.3,Red);
        for(int i=0;i<6;i++)
        {
            FVector Root=Spot+Forward(i*60)*E->Reach*.48;
            FVector Wrist=Root+FVector(0,0,19+(Swing?140:46*T));
            G.Line(Root,Wrist,8,Blood);
            G.Line(Wrist,Wrist+FVector(0,0,17),10,Bone);
            for(int n=-2;n<=2;n++)
            {
                FVector Nail=Wrist+Forward(i*60)*(n*6)+FVector(0,0,36-3*FMath::Abs(n));
                G.Line(Wrist+FVector(0,0,12),Nail,2.2,Bone);
                G.Line(Nail,Nail-Forward(i*60+90)*9,1.6,Blood);
            }
        }
    };
    Grave(E->Aim);
    if(E->Kind==EKind::Knell)
        for(auto Footprint:E->Echo)Grave(Footprint);
    if(E->Kind==EKind::Moth)
    {
        FVector A=E->Aim+FVector(0,0,8);
        const FLinearColor Sable(.002,.001,.005,0);
        FVector Axis=Forward(E->Yaw), Shoulder=Forward(E->Yaw+90);
        G.Line(A-Axis*51,A+Axis*64,22,Sable);
        for(int s:{-1,1})
        {
            G.Line(A+Axis*38,A+Shoulder*s*63,9,Sable);
            G.Line(A-Axis*39,A-Axis*94+Shoulder*s*24,12,Sable);
        }
        G.Line(Pos+FVector(0,0,78),A,1.6,Blood);
    }
}
if(E->Kind==EKind::Veil && Wind)
{
    for(int s:{-1,1})G.Ring(E->Aim+FVector(0,0,107*s),E->Reach+E->Width,2,White);
}
