#include "OrraGame.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "GameFramework/PlayerController.h"

void AOrraHUD::DrawHUD()
{
    Super::DrawHUD();
    if(!Canvas || !PlayerOwner)return;
    const auto* Player=Cast<AOrraPawn>(PlayerOwner->GetPawn());
    if(!Player || !Player->PallMesh || Player->Cinematic)return;
    const auto& S=Player->Sim;
    const auto& N=S.Nell;
    const float W=Canvas->SizeX,H=Canvas->SizeY;
    const float U=FMath::Min(W/1320,H/810);
    const FLinearColor Ink(.011,.009,.017,.86),Parchment(.99,.93,.78),Gold(.98,.64,.27),Red(.87,.14,.16),Mint(.31,.87,.76);
    UFont* Font=GEngine->GetMediumFont();
    float FW=0,FH=0;
    GetTextSize(TEXT("M"),FW,FH,Font,1);
    auto Text=[&](const FString& Str,float X,float Y,float Size,FLinearColor Color,bool Center=false)
    {
        float TW,TH;
        const float Scale=Size*U/FMath::Max(FH,7.f);
        GetTextSize(Str,TW,TH,Font,Scale);
        if(Center) X-=TW/2;
        DrawText(Str,FLinearColor(0,0,0,.88),X+U,Y+1.6f*U,Font,Scale);
        DrawText(Str,Color,X,Y,Font,Scale);
    };
    auto Diamond=[&](float X,float Y,float Size,FLinearColor Color)
    {
        Size*=U;
        for(int Side:{-1,1})
        {
            DrawLine(X,Y-Size,X+Side*Size,Y,Color,2*U);
            DrawLine(X,Y+Size,X+Side*Size,Y,Color,2*U);
        }
    };
    auto Gauge=[&](float X,float Y,float Length,float V,FLinearColor Color,float Thick=7.f)
    {
        DrawRect(Ink,X-2*U,Y-2*U,(Length+4)*U,(Thick+4)*U);
        DrawRect(FLinearColor(.16,.11,.105),X,Y,Length*U,Thick*U);
        DrawRect(Color,X,Y,FMath::Clamp(V,0.f,1.f)*Length*U,Thick*U);
    };
    auto Visible=[&](FVector P) {return FVector::DotProduct(P-Player->Eye,Player->Look.Vector())>48;};
    if(S.Yard)
    {
        #include "OrraYardHUD.inl"
        return;
    }
    if(Player->Preview && !FParse::Param(FCommandLine::Get(),TEXT("ShowUI")))return;
    if(!Player->Started || S.Victory || N.HP<=0)
    {
        DrawRect(FLinearColor(.006,.005,.011,.42),0,0,W,H);
        DrawRect(Ink,0,H*.335,W,H*.335);
        DrawLine(0,H*.335,W,H*.335,Gold,U);
        DrawLine(0,H*.67,W,H*.67,Gold,U);
        Text(S.Victory?TEXT("THE INQUEST    /    REPRISE"):TEXT("THE DROWNED OPERA      /      I"),W*.5,H*.367,18,Gold,true);
        Text(S.Victory?TEXT("TESTIMONY  GIVEN"):N.HP<=0?TEXT("LOST  TO  THE  RAIN"):TEXT("S A I N T   O R R A"),W*.5,H*.414,53,Parchment,true);
        Text(S.Victory?(S.Letter?TEXT("I knew it was Evelyn. Three knocks, a pause, then two. My hands were on the lid."):TEXT("Three knocks. A pause. Two more.  This time, Nell answers.")):N.HP<=0?TEXT("The procession waits."):TEXT("I told them I heard nothing.  They never asked what I felt."),W*.5,H*.518,22,Parchment,true);
        if(N.HP>0)Text(S.Victory?TEXT("R   /   Play again"):TEXT("ENTER   /   Begin          A   /   Begin on controller"),W*.5,H*.605,18,Gold,true);
        return;
    }
    FMark Obj=S.Objective();
    if(Player->Help || Player->Map)
    {
        DrawRect(FLinearColor(.005,.006,.011,.95),0,0,W,H);
        Text(Player->Map?TEXT("S A I N T   O R R A     /     DISTRICTS"):TEXT("F I E L D   N O T E S     /     CONTROLS"),W*.5,39*U,24,Gold,true);
        if(Player->Map)
        {
            const float Unit=U*.041;
            auto X=[&](double v){return W*.5+(v-4190)*Unit;};
            auto Y=[&](double v){return H*.48+v*Unit;};
            for(const auto& D:S.Decks)
            {
                auto C=D.Center.Z<-400?FLinearColor(.016,.098,.14):
                    S.On(D.Gate)?FLinearColor(.245,.186,.118):FLinearColor(.064,.059,.054);
                DrawRect(C,X(D.Center.X-D.Size.X/2),Y(D.Center.Y-D.Size.Y/2),D.Size.X*Unit,D.Size.Y*Unit);
            }
            for(const auto& P:S.Props)
            {
                if(P.Used)continue;
                if(P.Kind==EProp::Winch || P.Kind==EProp::Tank || P.Kind==EProp::Valve)Diamond(X(P.Pos.X),Y(P.Pos.Y),5,Gold);
                if(P.Kind==EProp::Rest)Diamond(X(P.Pos.X),Y(P.Pos.Y),4,Mint);
            }
            const FVector Roof=S.RoofCenter();
            for(int s:{-1,1}){
                DrawLine(X(Roof.X-2000),Y(Roof.Y+s*1550),X(Roof.X+2000),Y(Roof.Y+s*1550),Gold,2*U);
                DrawLine(X(Roof.X+s*2000),Y(Roof.Y-1550),X(Roof.X+s*2000),Y(Roof.Y+1550),Gold,2*U);
            }
            auto Label=[&](const TCHAR* Word,double a,double b){Text(Word,X(a),Y(b),16,Parchment,true);};
            Label(TEXT("Bell St."),-2980,-1430);
            Label(TEXT("Workshop"),0,-2010);
            Label(TEXT("Quay"),3750,155);
            Label(TEXT("Glasshouse"),4220,-4740);
            Label(TEXT("Railway"),4430,4330);
            Label(TEXT("Viaduct"),7630,1940);
            Label(TEXT("Royal Opera"),10670,-315);
            Diamond(X(Obj.Pos.X),Y(Obj.Pos.Y),12,Gold);
            Diamond(X(N.Pos.X),Y(N.Pos.Y),9,Mint);
            DrawLine(X(N.Pos.X),Y(N.Pos.Y),X(N.Pos.X+Orra::Forward(Player->Yaw).X*490),Y(N.Pos.Y+Orra::Forward(Player->Yaw).Y*490),Mint,3*U);
            Text(TEXT("Gold frame  /  Pall       Diamond  /  mechanism       Green  /  shelter and Nell"),W*.5,H-128*U,17,Parchment,true);
            Text(Obj.Text,W*.5,H-94*U,22,Gold,true);
            Text(TEXT("Dry quay    /    Lamplighter          Downpour    /    Eavesdropper          Midnight    /    Sexton"),W*.5,90*U,17,Gold,true);
            if(S.Reel)Text(S.Letter?TEXT("Evelyn's letter    /    Three taps, a pause, two taps."):TEXT("The loft above Bell Street has a brass ring, too."),W*.5,H-165*U,17,Mint,true);
        }
        else
        {
            const TCHAR* Lines[]={
                TEXT("Walk    /    WASD      Look    /    Mouse, trackpad or arrows      Zoom    /    Scroll"),
                TEXT("Move and look    /    Left and right sticks      Camera speed    /    -   +"),
                TEXT("Light attack    /    Click, J or RB        Heavy    /    F, L or RT"),
                TEXT("Hold guard    /    Right click, K or LB        Parry    /    Guard at impact"),
                TEXT("Evade    /    V, Option or B       Run + evade to dash       Crouch + evade to roll"),
                TEXT("Run    /    Shift or press left stick      Jump    /    Space or A      Crouch, dive    /    C or LT"),
                TEXT("Lock on    /    Q, middle click or press right stick        Switch    /    1, 2 or D-pad up, down"),
                TEXT("Interact    /    E or X        Reel to a ring    /    G or Y        Tonic    /    T or D-pad right"),
                TEXT("Throw a distraction    /    B or crouch + interact away from a mechanism"),
                TEXT("Map    /    M or View        Return to shelter    /    R or D-pad left        Hints    /    Tab"),
                TEXT("Gold attacks can be parried. Evade red attacks. Attack during recovery."),
                TEXT("Rain masks footsteps. Break sightlines. Use the awnings, steam and rails against pursuers."),
                Player->FullWarnings?TEXT("O or X here    /    Full attack outlines on"):TEXT("O or X here    /    Body cues only for close attacks"),
                TEXT("Crouch + interact at a shelter to wait half an hour. Listen for the Sexton at midnight."),
                Player->ImpactCamera?TEXT("I or Y here    /    Camera response on"):TEXT("I or Y here    /    Camera response off")};
            for(int j=0;j<UE_ARRAY_COUNT(Lines);j++)
                Text(Lines[j],W*.5,H*.155+j*H*.051,20,j>9?Gold:Parchment,true);
        }
        Text(TEXT("ENTER   /   Resume"),W*.5,H-53*U,17,Mint,true);return;
    }
    DrawRect(Ink,25*U,22*U,292*U,110*U);
    Text(TEXT("N E L L"),41*U,31*U,18,Parchment);
    Text(FString::Printf(TEXT("%d   TONICS"),S.TonicCount),206*U,32*U,15,Gold);
    Gauge(41*U,60*U,258,N.HP/S.MaxHealth(),Red,8);
    Text(N.Swimming?TEXT("UNDERCURRENT"):N.Sneak?TEXT("MOVING QUIETLY"):N.Block?TEXT("GUARD"):S.Reel?TEXT("FLYMAN'S REEL"):TEXT("BELL STREET"),41*U,96*U,16,Gold);
    if(N.Swimming)Gauge(41*U,114*U,258,S.Breath/12,Parchment,4);
    Text(S.Area,W*.5,22*U,23,Parchment,true);
    const TCHAR* RoofName[]={TEXT("QUAY"),TEXT("GARDEN"),TEXT("STATION")};
    Text(FString::Printf(TEXT("PALL    /    %s"),RoofName[S.Pall]),W-166*U,29*U,15,Gold,true);
    Text(Player->Pad?TEXT("VIEW   Map      MENU   Help"):TEXT("M   Map         H   Controls"),W-166*U,56*U,16,Parchment,true);
    Text(S.ClockFace(),W-166*U,82*U,16,Mint,true);
    if(S.ShadowTaken()) Text(TEXT("MOVE OFF YOUR SHADOW"),W*.5,H*.255,21,Red,true);
    if(Player->Hints)
    {
        Text(Obj.Text,W*.5,55*U,17,Gold,true);
        FVector Delta=Obj.Pos-N.Pos;
        float Angle=FMath::FindDeltaAngleDegrees(Player->Yaw,float(Delta.Rotation().Yaw));
        const float Mid=W*.5+FMath::Clamp(Angle/90,-1.f,1.f)*W*.205;
        Diamond(Mid,94*U,6,Gold);
        Text(FString::Printf(TEXT("%s%d m%s%s"),Angle< -85?TEXT("<  "):TEXT(""),FMath::CeilToInt(float(Delta.Size()/100)),Angle>85?TEXT("  >"):TEXT(""),Delta.Z>255?TEXT("   ABOVE"):Delta.Z< -255?TEXT("   BELOW"):TEXT("")),Mid,105*U,15,Parchment,true);
    }
    int Bosses=0;
    for(int i=0;i<S.Enemies.Num();i++)
    {
        const auto& E=S.Enemies[i];
        if(!E.Active || E.HP<=0)continue;
        const bool Locked=i==S.Target;
        const bool Warning=E.State==EAct::Wind;
        if(E.Boss() && (E.Alert||Locked))
        {
            float BY=H-(62+Bosses*47)*U;
            Gauge(W/2-226*U,BY,452,E.HP/E.MaxHP,Red);
            Text(Orra::Title(uint8(E.Kind)),W/2,BY-28*U,19,Parchment,true);
            Bosses++;
        }
        FVector World=E.Pos+FVector(0,0,FMath::Min(375.f,150+S.BodyRadius(E)));
        if(!E.Visible || !Visible(World) || !S.Clear(N.Pos+FVector(0,0,115),E.Pos+FVector(0,0,96)))
        {
            if(Warning && E.Alert)
            {
                float A=FMath::DegreesToRadians(float((World-N.Pos).Rotation().Yaw)-Player->Yaw);
                Text(E.Parryable?TEXT("PARRY"):TEXT("DODGE"),W*(.5f+.39f*FMath::Sin(A)),H*(.5f-.26f*FMath::Cos(A)),20,E.Parryable?Gold:Red,true);
            }
            continue;
        }
        FVector Pt=Project(World);
        if(Locked)Diamond(Pt.X,Pt.Y+25*U,11,Gold);
        if(!E.Boss() && (E.Alert || E.Suspicion>.06f || Locked))
        {
            Gauge(Pt.X-49*U,Pt.Y-8*U,98,E.Alert?E.HP/E.MaxHP:E.Suspicion,E.Alert?Red:Gold,4);
            Text(E.Alert||Locked?Orra::Title(uint8(E.Kind)):TEXT("Investigating"),Pt.X,Pt.Y-32*U,15,Parchment,true);
        }
        if(Warning)
            Text(FString::Printf(TEXT("%s    /    %s"),E.MoveName(),E.Parryable?TEXT("PARRY"):TEXT("DODGE")),Pt.X+1,Pt.Y-(E.Boss()?15:57)*U,20,E.Parryable?Gold:Red,true);
    }
    for(auto& Fx:S.Events)if(Visible(Fx.Pos))
    {
        auto P=Project(Fx.Pos);Text(Fx.Text,P.X,P.Y-(.7f-Fx.End+S.Time)*99*U,20,Fx.Color,true);
    }
    if(S.Hook>=0 && S.Reel && S.HookLeft<=0)
    {
        FVector A=S.Anchors[S.Hook].Pos+FVector(0,0,154);
        if(Visible(A))
        {
            FVector P=Project(A);
            Diamond(P.X,P.Y,17,Mint); Text(Player->Pad?TEXT("Y"):TEXT("G"),P.X,P.Y-10*U,19,Parchment,true);
        }
    }
    if(S.At>=0)
    {
        const FString Label=(Player->Pad?TEXT("X    /    "):TEXT("E    /    "))+S.UseLabel();
        Text(Label,W*.5,H*.70,23,Gold,true);
        if(S.Props[S.At].Kind==EProp::Rest && !S.AdvanceWatch)
            Text(Player->Pad?TEXT("LT + X    /    Wait half an hour"):TEXT("C + E    /    Wait half an hour"),W*.5,H*.744,17,Mint,true);
    }
    if(S.MessageTime>0) Text(S.Message,W*.5,H-155*U,20,Parchment,true);
    if(S.Time<11 && S.MessageTime<=0)
        Text(Player->Pad?TEXT("RB  /  Strike      LB  /  Guard      B  /  Evade      RS  /  Focus"):TEXT("Click  /  Strike      Right click  /  Guard      V  /  Evade      Q  /  Focus"),W*.5,H-85*U,18,Parchment,true);
}

