// Small material cues attached to the current pose. All drift and decay
// use simulation seconds, so droplets and airborne fibres stop on impact.
if (E->Active && !E->Boss() && FVector::DistSquared(Pos,Eye)<1700.*1700.)
{
    const float RangeFade = 1-FMath::SmoothStep(940.f,1700.f,float((Eye-Pos).Size()));
    const bool Near = RangeFade>.64f;
    const float ClockFX = Time+j*1.731f;
    const float Stage = FMath::Clamp(T,0.f,1.f);
    const float StrikeFX = Swing ? FMath::Sin(PI*Stage) : 0.f;
    const float After = E->State==EAct::Recover ? 1-FMath::SmoothStep(0.f,.41f,E->Duration-E->Timer) : 0.f;
    const float Agitation = Wind ? FMath::SmoothStep(.16f,.96f,Stage) : Swing ? 1.f : After;
    const FVector Front = Forward(ActorYaw);
    const FVector Across = Forward(ActorYaw+90);
    const FVector UpFX = FVector::UpVector;
    const FVector Wake = (Time-E->LastWalk < 1.8f*E->TravelStep ? E->Approach :
                         Front*(Walk*112.f)).GetClampedToMaxSize(268.);
    const FVector Draught = FVector(13,-5,0)-Wake*.74;
    const FLinearColor Brine(.19f,.29f,.33f,.041f);
    const FLinearColor Ochre(.41f,.22f,.095f,.057f);
    const FLinearColor SootFX(.054f,.047f,.061f,.014f);

    // Anchors are in the original Blender part's rest frame in cm. Resolve
    // elbow and wrist rotation before the component's shoulder rotation.
    auto SocketFX = [&](const TCHAR* Key,FVector P)
    {
        for(const auto& Limb:R.Parts)
        {
            if(Limb.Key!=Key)continue;
            if(Limb.Flex && (Limb.Key.StartsWith(TEXT("arm")) || Limb.Key.StartsWith(TEXT("leg"))))
            {
                const auto& Flex=*Limb.Flex;
                const double Low=FMath::SmoothStep(-4.,4.,Flex.Tip.Z-P.Z);
                const double High=FMath::SmoothStep(-5.,5.,Flex.Joint.Z-P.Z);
                if(Low>0) P=Flex.Tip+FQuat::Slerp(FQuat::Identity,Flex.LastTip,Low).RotateVector(P-Flex.Tip);
                if(High>0) P=Flex.Joint+FQuat::Slerp(FQuat::Identity,Flex.LastJoint,High).RotateVector(P-Flex.Joint);
            }
            return Limb.Mesh->GetRelativeTransform().TransformPosition(P);
        }
        return Pos+Whole.RotateVector(P);
    };
    auto CycleFX = [&](int Index,float Rate)
    {
        return FMath::Frac(ClockFX*Rate+.618034f*Index);
    };
    auto HazeFX = [&](FVector P,float Radius,FLinearColor Colour,float Opacity)
    {
        Colour.A=FMath::Clamp(Opacity*RangeFade,0.f,.21f);
        if(Colour.A>.002f && FVector::DistSquared(P,Eye)>Radius*Radius*3.)
            Mist.Puff(P,Eye,Radius,Colour);
    };
    // A mote turns edge-on and dwindles as it leaves its source.
    auto FlakeFX = [&](FVector P,float Age,float Size,FLinearColor Dye,float Spin)
    {
        const float W=Size*RangeFade*FMath::Sin(PI*Age);
        if(W<.067f)return;
        const float Angle=Age*8+Spin;
        const FVector A=(Across*FMath::Cos(Angle)+Front*FMath::Sin(Angle))*W;
        const FVector B=(UpFX*FMath::Cos(Angle*1.74f)+Front*FMath::Sin(Angle*1.74f)*.54)*W*1.68;
        G.Face(P-A,P+B,P+A*.69,P-B*.76,Dye);
        G.Face(P-A,P-B*.76,P+A*.69,P+B,Dye);
    };
    auto ThreadFX = [&](FVector RootFX,float Length,float Width,float Pulse,FLinearColor Dye)
    {
        FVector Last=RootFX;
        for(int i=1;i<=6;i++)
        {
            const float U=i/6.f;
            const float Flap=FMath::Sin(Pulse-3.7f*U);
            const FVector P=RootFX+Length*U*(-UpFX*(1-.19f*Walk)
                + Across*(.112*Flap+.013*R.Swerve)*U
                - Front*(.32*Walk+.077*FMath::Cos(Pulse*.79f-4*U))*U);
            G.Line(Last,P,Width*RangeFade*(1-.76f*U),Dye);
            Last=P;
        }
    };
    auto DropsFX = [&](FVector Source,FVector Launch,int Count,float Life,float Spray,FLinearColor Dye)
    {
        // Ballistic arcs. Use a short backward sample as the specular streak.
        for(int n=0;n<Count;n++)
        {
            const float Age=CycleFX(n,1.f/Life);
            const float Flight=Age*Life;
            const FVector V0=Launch + (Across*FMath::Sin(4.38f*n+ClockFX-Flight)
                            +Front*FMath::Cos(2.11f*n)+UpFX*(.17f*(n%6)))*Spray - Wake*.59;
            const FVector P=Source+V0*Flight-UpFX*(490*Flight*Flight);
            if(P.Z<FMath::Max(double(Floor),E->Pos.Z-73.)+1)continue;
            const FVector Delta=(V0-UpFX*(980*Flight))*.013;
            const float Width=RangeFade*(.19f+.29f*FMath::Sin(PI*Age));
            if(Width>.057f)G.Line(P,P-Delta,Width,Dye);
            if(Near && n%3==0)HazeFX(P,1.75f,Dye,.19f*FMath::Sin(PI*Age));
        }
    };
    switch(E->Kind)
    {
    case EKind::Watch:
    {
        // Cold breath escapes unevenly through the sewn mask.
        const FVector Mouth=SocketFX(TEXT("head"),{19,0,150});
        for(int i=0;i<6;i++)
        {
            const float A=CycleFX(i,.96f);
            const float Exhale=FMath::Max(0.f,FMath::Sin((ClockFX-A/.96f)*2.75f));
            const FVector P=Mouth+Front*(A*(34+24*Agitation))+Draught*A*.44
                          + UpFX*(12*A*A)+Across*(3*FMath::Sin(A*5+i)*A);
            HazeFX(P,5+15*A,Brine,(.078f*Exhale+.053f*Agitation)*(1-A));
        }
        if(Near)ThreadFX(SocketFX(TEXT("head"),{17,7,147}),32,.51f,ClockFX*4.7f,SootFX);
        break;
    }
    case EKind::Usher:
    {
        // The open chest exhales between ribs. Strands pull taut and
        // separate across the wound as the torso opens to swallow.
        const FVector Heart=SocketFX(TEXT("body"),{37,2,145});
        for(int i=0;i<4;i++)
        {
            const float Pulse=.5f+.5f*FMath::Sin(ClockFX*7.6f+.33f*i);
            const FVector A=Heart+UpFX*(6*i-5)-Across*12;
            const FVector B=A+Across*25+UpFX*(2-i);
            const FVector Mid=(A+B)*.5-UpFX*((6+4*Pulse)*(1-.87f*Agitation));
            G.Line(A,Mid,.28f*RangeFade,{.29,.066,.041,.022});
            G.Line(Mid,B,.23f*RangeFade,{.49,.21,.17,.047});
        }
        if(Agitation>.15f)DropsFX(Heart,Front*(48*Agitation),5,.49f,21,{.31,.061,.031,.018});
        break;
    }
    case EKind::Crawler:
    {
        const FVector Lip=SocketFX(TEXT("head"),{68,5,27});
        const float Stretch=CycleFX(0,1.42f);
        const FVector Drop=Lip+Front*(6*StrikeFX)-UpFX*(12*Stretch*Stretch);
        G.Line(Lip,Drop-UpFX*.33f,.42f*(1-Stretch*.71f)*RangeFade,{.39,.32,.21,.044});
        DropsFX(Lip-UpFX*9,Front*(56*StrikeFX),2,.32f,11,{.34,.27,.21,.046});
        if(Near && Walk>.13f)for(int s:{-1,1})
        {
            const float Scratch=FMath::Max(0.f,-s*FMath::Cos(R.Gait*1.94f));
            HazeFX(E->Pos+Front*42+Across*(s*48)+UpFX*4,9+10*Scratch,
                   {.24,.171,.118,0},.11f*Scratch*Walk);
        }
        break;
    }
    case EKind::Shade:
    {
        // Vapour condenses into the palms during the windup and tears
        // backward in the slipstream when the ghost surges forward.
        for(int s:{-1,1})
        {
            const FVector Hand=SocketFX(s>0?TEXT("armR"):TEXT("armL"),FVector(16,91*s,141));
            for(int i=0;i<6;i++)
            {
                const float A=CycleFX(i+(s>0?6:0),.89f);
                const float Drift=Wind ? 1-A : A;
                const FVector P=Hand+(Draught*.37-Front*(13+59*StrikeFX))*Drift
                            +Across*(Drift*8*FMath::Sin(6*A+i))+UpFX*(23*Drift*Drift);
                HazeFX(P,6+16*Drift,{.186,.32,.319,0},(.069f+.082f*Agitation)*FMath::Sin(PI*A));
            }
        }
        break;
    }
    case EKind::Drowned:
    {
        const FVector Fin=SocketFX(TEXT("extra"),{-163,-14,62});
        const float Twitch=FMath::Abs(FMath::Sin((Time+j*1.731f)*5));
        DropsFX(Fin,UpFX*53-Front*26,Near?8:4,.55f,44*Twitch,Brine);
        const FVector Lure=SocketFX(TEXT("head"),{82,0,91});
        HazeFX(Lure,10+5*Twitch,{.18,.47,.39,0},.111f+.079f*Agitation);
        if(Agitation>0)DropsFX(SocketFX(TEXT("head"),{62,-9,38}),Front*58,5,.34f,49,Brine);
        break;
    }
    case EKind::Caller:
    {
        // A worn bell thong swings after her wrist arrests.
        const FVector Rim=SocketFX(TEXT("armL"),{36,-29,88});
        ThreadFX(Rim,17+3*After,.69f,ClockFX*7+5*StrikeFX+4*After,Ochre);
        if(Swing || After>0)
            for(int n=0;n<11;n++)
            {
                const float A=CycleFX(n,2.65f);
                const FVector P=Rim+Forward(n*137.5f)*(6+A*31)+Draught*A*.27-UpFX*(37*A*A);
                FlakeFX(P,A,.83f*Agitation,Ochre,n);
            }
        break;
    }
    case EKind::Mimic:
    {
        // Dormant coffins must not betray themselves.
        if(!E->Alert)break;
        for(int s:{-1,1})
        {
            const FVector Hinge=SocketFX(s>0?TEXT("armR"):TEXT("armL"),FVector(42,55*s,108));
            ThreadFX(Hinge,37,.64f,ClockFX*3.6f+4*StrikeFX+s,{.119,.037,.027,.013});
            if(Agitation>.02f)for(int i=0;i<6;i++)
            {
                const float A=CycleFX(i,1.66f);
                const FVector P=Hinge+Across*(s*42*A)+Front*(39*A)+Draught*A*.47
                              +UpFX*(i*9+52*A-135*A*A);
                FlakeFX(P,A,1.46f*Agitation,{.26,.115,.059,.022},s*i);
            }
        }
        break;
    }
    case EKind::Warden:
    {
        // Mortar sloughs from the weight of the shrine. The grit falls
        // from different corners when he braces and when he sweeps.
        const FVector Rim=SocketFX(TEXT("armL"),{66,-17,28});
        const float Brace=FMath::Max(Agitation,Walk*FMath::Abs(Beat));
        if(Brace>.06f)for(int n=0;n<9;n++)
        {
            const float A=CycleFX(n,2.13f);
            const float Edge=FMath::Sin(n*7.11f);
            const FVector P=Rim+Across*(Edge*(42+17*A))+UpFX*(29*FMath::Abs(Edge)-93*A*A)
                          +Front*(A*25*StrikeFX)+Draught*A*.21;
            if(P.Z>Floor)FlakeFX(P,A,1.4f*Brace,{.236,.197,.16,.019},n);
        }
        if(Near)ThreadFX(SocketFX(TEXT("armL"),{79,-48,162}),44,.79f,ClockFX*2.7f+3*StrikeFX,{.147,.032,.026,0});
        break;
    }
    case EKind::Choir:
    {
        // The flames bend in one draught. The wicks leave separate
        // trails, with a sudden gust of soot when the chord is struck.
        const FVector Wax=SocketFX(TEXT("head"),{0,0,155});
        for(int n=0;n<10;n++)
        {
            const float A=CycleFX(n,1.16f);
            const float Bend=FMath::Sin(6*A+ClockFX+n);
            const FVector P=Wax+Forward(137.5f*(n%5))*12+Draught*A*.51
                         +UpFX*(6+43*A)+Across*((6+9*Agitation)*A*Bend);
            HazeFX(P,3.4f+A*11,{.299,.207,.143,0},.091f*(1-A));
            if(Agitation>.1f)FlakeFX(P,A,.76f*Agitation,SootFX,n);
        }
        HazeFX(Wax+UpFX*7,23,{.71,.33,.101,0},.067f+.027f*FMath::Sin(ClockFX*16));
        if(Near)DropsFX(SocketFX(TEXT("body"),{38,4,61}),Front*3,2,.43f,7,{.48,.367,.219,.024});
        break;
    }
    case EKind::Penitent:
    {
        // Loose leaves curl from the ledger in the stilt walker's wake.
        const FVector Ledger=SocketFX(TEXT("armL"),{38,-27,226});
        const float Loose=FMath::Max(Walk,Agitation);
        if(Loose>.07f)for(int i=0;i<5;i++)
        {
            const float A=CycleFX(i,.87f);
            const FVector P=Ledger+Across*(16*A*FMath::Sin(10*A+i))+Draught*A*.72
                          +UpFX*(17*A-153*A*A+6*FMath::Sin(12*A+i));
            FlakeFX(P,A,(1.6f+.32f*i)*Loose,{.445,.339,.217,.028},i*.43f);
        }
        if(Walk>.24f && Pos.Z-Floor<18)
        {
            const float Tap=FMath::Square(FMath::Abs(FMath::Sin(R.Gait)));
            const FVector Tip=E->Pos+Front*10+Across*(Beat>0 ? 32 : -32)+UpFX*3;
            HazeFX(Tip,6+7*Tap,Ochre,.139f*Tap*Tap*Walk);
        }
        break;
    }
    case EKind::Sweep:
    {
        const FVector Brush=SocketFX(TEXT("armL"),{22,-42,15});
        const float Dust=FMath::Max(.24f,Agitation);
        for(int i=0;i<(Near?18:9);i++)
        {
            const float A=CycleFX(i,1.23f);
            const FVector P=Brush+Forward(137.51f*i)*(12+35*Dust*A)
                         +Across*(64*StrikeFX*A)+Draught*A*.46+UpFX*((18+39*Dust)*A-81*A*A);
            if(P.Z<Floor)continue;
            FlakeFX(P,A,.61f+Dust*.84f,i%3 ? SootFX : FLinearColor(.216,.163,.137,.034),i);
            if(i%4==0)HazeFX(P,7+13*A,{.226,.193,.17,0},Dust*.124f*(1-A));
        }
        break;
    }
    case EKind::Veil:
    {
        // Two ends of the bridal net drag behind the arms. Water
        // separating from the open lace falls faster than the cloth.
        for(int s:{-1,1})
        {
            const FVector Lace=SocketFX(s>0?TEXT("armR"):TEXT("armL"),FVector(0,54*s,73));
            ThreadFX(Lace,41,.49f,ClockFX*2.16f+s+Agitation,Brine);
            DropsFX(Lace,Across*(s*22*StrikeFX),5,.38f,19,Brine);
            if(!Near)continue;
            for(int i=0;i<4;i++)
            {
                const float A=CycleFX(i+(s>0?4:0),.97f);
                const FVector P=Lace+Across*(s*(3+13*A))+Draught*A*.31-UpFX*(59*A*A);
                HazeFX(P,5+9*A,{.156,.249,.221,0},.075f*FMath::Sin(PI*A));
            }
        }
        break;
    }
    case EKind::Plate:
    {
        // Flash powder rises from the reflector as the shutter closes.
        const FVector Flash=SocketFX(TEXT("armL"),{45,-46,177});
        const FVector LensFX=SocketFX(TEXT("extra"),{94,0,112});
        if(Wind)HazeFX(LensFX,4+6*Stage,{.379,.338,.244,0},.099f*Stage);
        if(Swing || E->State==EAct::Recover)
        {
            const float Age=Swing ? Stage*.16f : .16f+(E->Duration-E->Timer)*1.32f;
            if(Age>=1)break;
            HazeFX(Flash,19+36*Age,{.77,.636,.416,0},.205f*FMath::Max(0.f,1-7*Age));
            for(int i=0;i<12;i++)
            {
                const FVector P=Flash+Forward(i*137.51f)*((21+3*(i%6))*Age)+Draught*Age*.34
                               +UpFX*((37+9*(i%5))*Age);
                HazeFX(P,5+19*Age,{.346,.282,.213,0},.135f*(1-Age));
                if(i%3==0)FlakeFX(P-UpFX*(124*Age*Age),Age,.95f,Ochre,i);
            }
        }
        break;
    }
    case EKind::Moth:
    {
        // Each downstroke sheds a short pulse of charred scales. The
        // moving wing edge is the source, rather than the moth's centre.
        for(int s:{-1,1})
        {
            const FVector Edge=SocketFX(s>0?TEXT("wingR"):TEXT("wingL"),FVector(-25,s*109,106));
            const float Down=.5f+.5f*FMath::Cos(Time*11);
            for(int n=0;n<(Near?14:6);n++)
            {
                const float A=CycleFX(n+(s>0?14:0),1.34f);
                const float Shed=.5f+.5f*FMath::Cos(11*(Time-A/1.34f));
                const FVector P=Edge+Draught*A*.56+Across*(s*(42*A-7*(n%6)))
                             -UpFX*(A*(47+39*Shed)+A*A*44)+Front*(A*14*FMath::Sin(9*A+n));
                FlakeFX(P,A,(.79f+.85f*Shed)*(1+.4f*Agitation),n%4 ? SootFX : Ochre,n);
            }
            HazeFX(Edge-UpFX*11,22,{.245,.165,.086,0},.041f*Down);
        }
        HazeFX(SocketFX(TEXT("head"),{12,0,128}),14,{.638,.287,.067,0},
            .098f+.044f*FMath::Sin(ClockFX*15));
        break;
    }
    case EKind::Knell:
    {
        // Breath in three catches. Dust shakes from the rear bell at
        // the toll, with little moving highlights on its key ring.
        const FVector Jaw=SocketFX(TEXT("head"),{47,5,183});
        for(int n=0;n<6;n++)
        {
            const float A=CycleFX(n,1.18f);
            const float Catch=FMath::Max(0.f,FMath::Sin(ClockFX*4.8f-A*3));
            HazeFX(Jaw+Front*(27*A)+Draught*A*.48+UpFX*(8*A),5+10*A,
                   {.316,.317,.29,0},(.052f*Catch+.074f*Agitation)*(1-A));
        }
        if(Agitation>.05f)
        {
            const FVector Clapper=SocketFX(TEXT("body"),{-42,0,77});
            for(int n=0;n<10;n++)
            {
                const float A=CycleFX(n,1.64f);
                const FVector P=Clapper+Forward(n*137.51f)*(28+16*A)+Draught*A*.41-UpFX*(62*A*A);
                FlakeFX(P,A,1.04f*Agitation,Ochre,n);
            }
        }
        const FVector Keys=SocketFX(TEXT("armL"),{56,-31,94});
        HazeFX(Keys,4,Ochre,.18f*FMath::Square(FMath::Max(0.f,FMath::Sin(6*ClockFX))));
        break;
    }
    case EKind::Gutter:
    {
        // The runoff follows the jaw until it separates into drops.
        const FVector Drain=SocketFX(TEXT("head"),{101,2,79});
        const float Jet=StrikeFX*(E->Shape==EShape::Line ? 147.f : 56.f);
        DropsFX(Drain,Front*(8+Jet),Near?13:7,.45f,9+34*StrikeFX,Brine);
        if(Near)for(int s:{-1,1})
        {
            const FVector Ear=SocketFX(TEXT("head"),FVector(46,43*s,81));
            DropsFX(Ear,Across*(6*s),3,.41f,12,Brine);
        }
        if(Pos.Z-Floor<20 && Jet<18)
        {
            FVector Splash=Drain+Front*5;
            Splash.Z=Floor+3;
            for(int i=0;i<7;i++)
            {
                const float A=CycleFX(i,4.13f);
                const FVector P=Splash+Forward(137.51f*i)*(17*A)+UpFX*(23*A*(1-A));
                HazeFX(P,2.6f,Brine,.16f*FMath::Sin(PI*A));
            }
        }
        break;
    }
    default: break;
    }
}
