using Mode=FOrraSim::ETraverse;
const bool PadMode=Player->Pad;
const bool Ring=FVector::Dist2D(N.Pos,FVector(320,954,0))<508;
const bool Rail=FMath::Abs(N.Pos.Y+620)<205;
const bool WetLane=N.Pos.Y< -1360 && N.Pos.X>=-800 && N.Pos.X<=300 && N.Pos.Z<6;
const float Water=S.Fabric.WaterKg();
const FLinearColor Blue(.38,.72,.98);
const auto& Partner=S.Enemies[0];
const TCHAR* Phase=TEXT("At rest");
switch(S.Traverse)
{
    case Mode::Vault: Phase=!S.VaultOver?TEXT("Mantle"):S.TuckVault()?TEXT("Tuck"):
        S.SideVault()?(S.VaultPlan.LeftHand?TEXT("Sweep L"):TEXT("Sweep R")):TEXT("Step down"); break;
    case Mode::Catch: Phase=TEXT("Catch"); break;
    case Mode::Hang: Phase=FMath::Abs(S.SlideSpeed)>5?TEXT("Traverse"):TEXT("Hang"); break;
    case Mode::Climb: Phase=TEXT("Pull up"); break;
    case Mode::Descend: Phase=TEXT("Lower"); break;
    case Mode::Mount: case Mode::Ladder: case Mode::Dismount: Phase=TEXT("Ladder"); break;
    default:
        if(S.DashRollTime>=0.f)Phase=TEXT("Rolling landing");
        else if(S.DashRun)Phase=TEXT("Full stride");
        else if(S.DashJump && S.SpringTime>0)Phase=S.SpringLeft>0?TEXT("Dash load"):TEXT("Long jump");
        else if(S.SpringLeft>0)Phase=TEXT("Gather");
        else if(S.Stun>0)Phase=TEXT("Hit");
        else if(S.Dash>0)Phase=S.DodgeStyle==FOrraSim::EDodge::Step?TEXT("Evade"):
            S.DodgeStyle==FOrraSim::EDodge::Burst?TEXT("Dash"):TEXT("Roll");
        else if(S.Strike>0)Phase=S.StrikeHeavy?TEXT("Heavy"):S.Combo==0?TEXT("Cut I"):S.Combo==1?TEXT("Cut II"):TEXT("Cut III");
        else if(S.Parry>FOrraSim::YardGuardActive)Phase=TEXT("Raising guard");
        else if(S.Parry>0)Phase=TEXT("Parry window");
        else if(N.Block)Phase=TEXT("Guard");
        else if(!N.Grounded)Phase=N.Vel.Z>0?TEXT("Jump"):TEXT("Fall");
        else if(S.Landing>.08f)Phase=TEXT("Land");
        else if(S.Settle>0)Phase=TEXT("Recover");
        else if(N.Sneak)Phase=N.Vel.Size2D()>16?TEXT("Creep"):TEXT("Crouch");
        else if(N.Vel.Size2D()>16)Phase=N.Vel.Size2D()>235?TEXT("Run"):TEXT("Walk");
}
if(Player->Help || Player->Map)
{
    DrawRect(FLinearColor(.007,.011,.017,.93),0,0,W,H);
    const float L=W*.5f-461*U, T=H*.5f-325*U;
    Text(TEXT("REHEARSAL    /    NELL"),L,T,28,Gold);
    Text(TEXT("Left    Ladders and jump gap             Ahead    Vault and ledge             Right    Sparring ring"),L,T+54*U,19,Mint);
    int RowIndex=0;
    auto Row=[&](const TCHAR* MoveName,const TCHAR* Keyboard,const TCHAR* Controller)
    {
        const float Y=T+(94+28*RowIndex++)*U;
        Text(MoveName,L,Y,18,Parchment); Text(Keyboard,L+427*U,Y,18,Gold); Text(Controller,L+700*U,Y,18,Mint);
    };
    Row(TEXT("Move  /  Jog  /  Run  /  Strafe"),TEXT("WASD    X    Shift    Alt"),TEXT("Left stick    L3    LT"));
    Row(TEXT("Crouch     /     Creep"),TEXT("Hold Z    /    Z + WASD"),TEXT("D-pad down"));
    Row(TEXT("Look around     /     Target"),TEXT("Mouse or arrows    Q"),TEXT("Right stick    R3"));
    Row(TEXT("Jump     /     Vault     /     Pull up"),TEXT("Space"),TEXT("A"));
    Row(TEXT("Catch a lip while airborne"),TEXT("Move into wall"),TEXT("Move into wall"));
    Row(TEXT("Ladder     /     Lower to edge     /     Let go"),TEXT("E"),TEXT("X"));
    Row(TEXT("Climb up or down     /     Shimmy"),TEXT("W S    /    A D"),TEXT("Left stick"));
    Row(TEXT("Evade     /     Roll     /     Dash"),TEXT("V    C    G"),TEXT("B    D-pad right    Y"));
    Row(TEXT("Chain up to three cuts     /     Heavy"),TEXT("J or LMB    /    F"),TEXT("RB    /    RT"));
    Row(TEXT("Hold guard     /     Tap just before impact"),TEXT("K or RMB"),TEXT("LB"));
    Row(TEXT("Stow or draw sword     /     Grip or free shield"),TEXT("Y    /    P"),TEXT(""));
    Row(TEXT("Soak the dress     /     Hold"),TEXT("U"),TEXT(""));
    Row(TEXT("Reset yard     /     Toggle impact camera"),TEXT("R    /    I"),TEXT("D-pad left    /    Y here"));
    Row(TEXT("Zoom     /     Aim sensitivity"),TEXT("Wheel    /    -  +"),TEXT(""));
    Row(TEXT("Prompts     /     Joint view"),TEXT("Tab    /    B"),TEXT(""));
    Text(TEXT("3 Walk     4 Run     5 Evasion     6 Rail     7 Balcony     8 Ladder     9 Gap"),L,T+538*U,18,Mint);
    Text(TEXT("The marked water beyond the ladders wets the hem. Wet cloth adds weight and dries as you move."),L,T+567*U,18,Blue);
    Text(TEXT("H    /    START       Resume"),L,T+618*U,20,Gold);
    return;
}
if(Player->YardJoints)
{
    const FLinearColor SideColour[2]={FLinearColor(.19,.86,1.),FLinearColor(1.,.43,.13)};
    auto BoneLine=[&](FVector A,FVector B,FLinearColor Tint,float Width)
    {
        if(!Visible(A) || !Visible(B))return;
        const FVector P=Project(A),Q=Project(B);
        DrawLine(P.X,P.Y,Q.X,Q.Y,Ink,(Width+2.5f)*U);
        DrawLine(P.X,P.Y,Q.X,Q.Y,Tint,Width*U);
    };
    if(S.SupportPhase!=FOrraSim::ESupport::None)
    {
        const auto& Plan=S.VaultPlan;
        const TCHAR* ModeNames[]={TEXT("Blocked"),TEXT("Mantle"),TEXT("Step"),TEXT("Sweep"),TEXT("Tuck")};
        Text(FString::Printf(TEXT("%s    %d options    %.2f"),ModeNames[int(Plan.Move)],Plan.Alternatives,Plan.Score),
            46*U,190*U,16,Gold);
    }
    const auto& Limbs=Player->YardChain;
    for(int I=0;I<25;I++)BoneLine(Player->YardBack[I],Player->YardBack[I+1],Parchment,2.7f);
    for(int I:{0,2})BoneLine(Limbs[I][0],Limbs[I+1][0],Parchment,2.3f);
    BoneLine(Player->YardBack[0],.5*(Limbs[2][0]+Limbs[3][0]),Parchment,2.3f);
    for(int I:{3,2,1,0})
    {
        const auto& Chain=Limbs[I];
        const auto Tint=SideColour[I%2];
        for(int J=0;J<2;++J)BoneLine(Chain[J],Chain[J+1],Tint,I<2?2.3f:3.2f);
        for(const auto& Point:Chain)if(Visible(Point))
        {
            const FVector P=Project(Point);
            DrawRect(Ink,P.X-4.5*U,P.Y-4.5*U,9*U,9*U);
            Diamond(P.X,P.Y,4,Tint);
        }
    }
    DrawRect(Ink,W-229*U,29*U,199*U,106*U);
    Text(TEXT("K N E E    /    B E N D"),W-211*U,40*U,15,Parchment);
    for(int Side=0;Side<2;++Side)
    {
        const float Y=(68+27*Side)*U;
        Text(Side?TEXT("Right"):TEXT("Left"),W-211*U,Y,18,SideColour[Side]);
        Text(FString::Printf(TEXT("%3.0f°"),Player->YardFlexion[Side]),W-105*U,Y,18,SideColour[Side]);
    }
}
if(!Player->Hints)return;
DrawRect(Ink,30*U,29*U,252*U,(Water>.01f?155:109)*U);
Text(TEXT("N E L L    /"),46*U,40*U,17,Gold);
Text(Phase,147*U,39*U,19,Parchment);
Gauge(46*U,75*U,219,N.HP/100,Red,5);
Text(S.YardShieldHeld || N.Block || S.Parry>0?TEXT("L   Shield"):TEXT("L   Free"),46*U,105*U,16,Parchment);
Text(S.YardSwordHeld?TEXT("R   Sword"):TEXT("R   Free"),159*U,105*U,16,Parchment);
if(Water>.01f)
{
    Text(FString::Printf(TEXT("Wet cloth     +%.2f kg"),Water),46*U,131*U,18,Blue);
    Gauge(46*U,161*U,219,S.Fabric.Load(),Blue,4);
}
if(Ring)
{
    const bool Windup=Partner.State==EAct::Wind && Partner.Duration>0;
    const float Earliest=FOrraSim::YardGuardActive+FOrraSim::YardGuardLift;
    const bool Window=Windup && Partner.Timer<=Earliest && Partner.Timer>FOrraSim::YardGuardLift && S.Stun<=0 && S.GuardDelay<=0 &&
        !S.PrevGuard && FMath::Max3(S.Settle,S.Strike,S.Dash)<=Partner.Timer;
    const bool Broken=S.Opening>0;
    const bool Linked=S.BeatGlow>0;
    const float Edge=W-416*U;
    DrawRect(Ink,Edge,29*U,386*U,102*U);
    Text(Broken?TEXT("OFF BALANCE"):TEXT("PRESSURE"),Edge+17*U,40*U,17,Broken?Mint:Gold);
    if(S.Chain>0 || Linked)
        Text(FString::Printf(TEXT("%d %s"),S.Chain,S.Chain==1?TEXT("beat"):TEXT("beats")),
            Edge+294*U,40*U,18,Linked?Mint:Parchment,true);
    Gauge(Edge+17*U,69*U,352,Broken?1.f:S.Pressure,Broken?Mint:Gold,5);
    const int Counts[]={S.YardHits,S.YardBlocks,S.YardParries,S.YardAvoids};
    const TCHAR* Labels[]={TEXT("Hits"),TEXT("Blocks"),TEXT("Parries"),TEXT("Evades")};
    for(int Index=0;Index<4;++Index)
        Text(FString::Printf(TEXT("%s  %d"),Labels[Index],Counts[Index]),
            Edge+(49+96*Index)*U,91*U,17,Parchment,true);

    // One timing cue at a time. The tick marks the beginning of the
    // parry interval, even when the partner varies the wind-up length.
    FString Cue;
    FLinearColor Accent=Mint;
    if(Windup)
    {
        if(Window)Cue=Player->YardRecord?TEXT("PARRY"):PadMode?TEXT("LB     Parry now"):TEXT("K     Parry now");
        else {Cue=TEXT("Incoming"); Accent=Gold;}
    }
    else if(S.LinkOpen())Cue=Player->YardRecord?TEXT("LINK"):PadMode?TEXT("RB     Link next cut"):TEXT("J     Link next cut");
    else if(Broken)Cue=FString::Printf(TEXT("Opening     %.1f s"),S.Opening);
    else if(Linked)Cue=TEXT("On beat");
    if(!Cue.IsEmpty())
    {
        const float Mid=W*.5f;
        DrawRect(Ink,Mid-127*U,29*U,254*U,(Windup?64:44)*U);
        Text(Cue,Mid,39*U,21,Accent,true);
        if(Windup)
        {
            const float Start=Mid-109*U;
            const float Mark=FMath::Clamp(1-Earliest/Partner.Duration,0.f,1.f);
            Gauge(Start,72*U,218,1-Partner.Timer/Partner.Duration,Accent,6);
            DrawRect(Mint,Start+218*Mark*U,68*U,2*U,14*U);
        }
    }
}
if(S.Target>=0 && Visible(Partner.Pos+FVector(0,0,130)))
{
    const FVector Pin=Project(Partner.Pos+FVector(0,0,130));
    Diamond(Pin.X,Pin.Y,7,Mint);
}
if(Player->YardRecord)return;
FString Tip;
if(S.Attached() && S.RailIndex>=0)Tip=PadMode?TEXT("Stick   climb     /     X   release     /     A   jump away"):TEXT("W S   climb     /     E   release     /     Space   jump away");
else if(S.Attached())Tip=PadMode?TEXT("Stick   traverse     /     A   pull up     /     X   release"):TEXT("A D   traverse     /     Space   pull up     /     E   release");
else if(Ring && !S.YardSwordHeld)Tip=TEXT("Y   draw sword to resume sparring");
else if(Ring)Tip=PadMode?TEXT("R3   target     /     LB   guard or parry     /     RB   chain     /     RT   heavy"):TEXT("Q   target     /     K   guard or parry     /     J   chain     /     F   heavy");
else if(WetLane)Tip=PadMode?TEXT("Wet hem     /     Move onto dry stone to let the dress dry"):TEXT("Wet hem     /     Hold U to soak the dress");
else if(Rail)Tip=PadMode?TEXT("X   enter ladder at either end     /     Run and jump across the gap"):TEXT("E   enter ladder at either end     /     Run and jump across the gap");
else if(N.Pos.Z>180 && N.Grounded)Tip=PadMode?TEXT("X   lower yourself at the edge"):TEXT("E   lower yourself at the edge");
else if(N.Pos.X>170 && FMath::Abs(N.Pos.Y)<240)Tip=PadMode?TEXT("A   vault near low barrier     /     Jump toward high lip to hang"):TEXT("Space   vault near low barrier     /     Jump toward high lip to hang");
else Tip=TEXT("Ladders to the left     /     Vault ahead     /     Spar to the right");
DrawRect(Ink,W*.5-407*U,H-76*U,814*U,45*U);
Text(Tip,W*.5,H-65*U,18,Parchment,true);
Text(PadMode?TEXT("Start    Controls"):TEXT("H    Controls"),W-158*U,H-65*U,17,Gold);
