// Evaluated after all the channels of the current figure have been posed.
// Rest coordinates below include the asymmetrical posing in orra_horror.py.
if (E->Boss() && E->Visible && FVector::DistSquared(Pos,Eye)<3200.*3200.)
{
    const FVector Up=FVector::UpVector, Ahead=Forward(ActorYaw), Across=Forward(ActorYaw+90);
    const float Stage=FMath::Clamp(T,0.f,1.f);
    const float Load=Wind?FMath::SmoothStep(0.f,.92f,Stage):Swing?1-FMath::SmoothStep(.02f,.31f,Stage):0.f;
    const float Release=Swing?FMath::Sin(PI*Stage):0.f;
    const float Shock=FMath::Clamp(E->HitFlash/.18f,0.f,1.f);
    const float Brake=E->State==EAct::Recover?1-FMath::SmoothStep(0.f,.44f,E->Duration-E->Timer):0.f;
    const float Draft=.24f+.62f*Walk+.87f*Release+.58f*Brake+.33f*Shock;
    const float Pacing=Time+1.337f*j;
    const bool Close=FVector::DistSquared(Pos,Eye)<1450.*1450.;
    const double GroundZ=Floor>-650?Floor:E->Pos.Z;
    const FVector Airflow=FVector(19,-13,0)-Ahead*(Walk*49+Release*76)-Across*(R.Swerve*2.3);

    auto Diffuse=[&](FVector Where,FVector Camera,float Radius,FLinearColor Colour)
    {
        if(Radius<.08f || Colour.A<.001f) return;
        const float Range=float(FVector::Dist(Where,Camera));
        Colour.A*=FMath::SmoothStep(Radius*.71f,Radius*1.86f,Range)*(1-FMath::SmoothStep(2350.f,3150.f,Range));
        if(Colour.A>.001f) Mist.Puff(Where,Camera,Radius,Colour);
    };

    // Evaluate attachments in the same two-joint frame as FOrraFlex. A
    // shoulder-only transform would let the string slip through the hand.
    auto Pin=[&](const FOrraRig& Figure,const TCHAR* Key,FVector Rest,EKind Kind)
    {
        for (const FOrraLimb& Link:Figure.Parts)
        {
            if (Link.Key!=Key) continue;
            if (Link.Flex)
            {
                const auto& Skin=*Link.Flex;
                const FVector A=Skin.Joint, B=Skin.Tip;
                double W=0;
                if (Link.Key==TEXT("skirt"))
                {
                    const double H=1-Rest.Z/A.Z;
                    W=FMath::SmoothStep(.02,.42,H)+FMath::SmoothStep(.42,.85,H);
                }
                else if (Kind==EKind::Vesper)
                    W=FMath::SmoothStep(-1.,11.,Rest.X-A.X-(Rest.Z-A.Z)*.56)+FMath::SmoothStep(-4.,4.,Rest.X-B.X);
                else if (Kind==EKind::Vale)
                    W=FMath::SmoothStep(-34.,39.,.51*(Rest.X-A.X)+A.Z-Rest.Z)+FMath::SmoothStep(-25.,26.,Rest.X-B.X);
                else W=FMath::SmoothStep(-5.,5.,A.Z-Rest.Z)+FMath::SmoothStep(-4.,4.,B.Z-Rest.Z);
                if (W>1) Rest=B+FQuat::Slerp(FQuat::Identity,Skin.LastTip,W-1).RotateVector(Rest-B);
                Rest=A+FQuat::Slerp(FQuat::Identity,Skin.LastJoint,FMath::Min(1.,W)).RotateVector(Rest-A);
            }
            return Link.Mesh->GetComponentTransform().TransformPosition(Rest);
        }
        return Figure.Last+Rest;
    };
    auto Socket=[&](const TCHAR* Key,FVector Rest){ return Pin(R,Key,Rest,E->Kind); };

    // Sewn edge, centre ridge and a separate frayed tip. Integrate by
    // arc length so an abrupt turn cannot stretch the fabric.
    auto Silk=[&](FVector Start,FVector Pull,float Span,float Width,float Seed,FLinearColor Dye)
    {
        FVector Center=Start, RightEdge{}, LeftEdge{}, Ridge{};
        const int32 Count=Close?14:9;
        for(int32 Sample=0;Sample<=Count;++Sample)
        {
            const float U=float(Sample)/Count;
            const float Phase=Seed+Time*4.1f-U*6.73f;
            const float Fold=FMath::Sin(Phase)+.31f*FMath::Sin(2.77f*Phase);
            FVector Tangent=Pull+Airflow*(U*.015)+Across*(Fold*U*.39f)
                -Up*(1.1-.58*Draft*U+.17*Fold);
            Tangent.Normalize();
            if(Sample) Center+=Tangent*(Span/Count);
            Center.Z=FMath::Max(GroundZ+2.,Center.Z);
            FVector Warp=(Tangent^Ahead).GetSafeNormal();
            Warp=FQuat(Tangent,.68f*Fold+.36f*Seed+.19f*U).RotateVector(Warp);
            const FVector Normal=Tangent^Warp;
            const float Radius=Width*(1-.41f*U-.55f*FMath::Pow(U,6.f));
            const FVector L=Center-Warp*Radius;
            const FVector H=Center+Normal*(.42f*Radius);
            const FVector D=Center+Warp*(Radius*(.89f+.11f*FMath::Sin(37*U+Seed)));
            if(Sample)
            {
                G.Face(LeftEdge,Ridge,H,L,Dye);
                G.Face(L,H,Ridge,LeftEdge,Dye*.77f);
                G.Face(Ridge,RightEdge,D,H,Dye*.77f);
                G.Face(H,D,RightEdge,Ridge,Dye);
                G.Line(LeftEdge,L,.16f+.083f*(1-U),{.23,.126,.073,.018});
            }
            LeftEdge=L; RightEdge=D; Ridge=H;
        }
    };
    // Let gravity pull each length of linen below
    // its chord. Tension travels from the master to the marionette.
    auto Thread=[&](FVector Start,FVector Finish,float Sag,float Pull,float Seed,FLinearColor Dye)
    {
        const int32 Count=FMath::Clamp(FMath::CeilToInt(float(FVector::Dist(Start,Finish))/27.f),9,46);
        const FVector Crosswise=((Finish-Start)^Up).GetSafeNormal();
        FVector Previous=Start;
        for(int32 Sample=1;Sample<=Count;++Sample)
        {
            const float U=float(Sample)/Count;
            const float Belly=4*U*(1-U);
            const float Pulse=FMath::Sin(19*Time-13*U+Seed);
            const float Waver=FMath::Sin(Time*3+Seed-4*U);
            FVector Knot=FMath::Lerp(Start,Finish,U)
                +Belly*(Crosswise*(3.6*Waver+.58*Pulse*Pull)-Up*(Sag*(1-.9*Pull)+1.5*Pulse*Pull));
            Knot.Z=FMath::Max(GroundZ+1.,Knot.Z);
            const float Glint=.5f+.5f*FMath::Cos(Seed+7*U-2.1f*Time);
            G.Line(Previous,Knot,Sample==1 || Sample==Count?.36f:.205f,Dye*(.59f+.54f*Glint));
            Previous=Knot;
        }
    };

    if(E->Kind==EKind::Vale)
    {
        // The loops beneath the wrist tighten before the fingers close.
        for(int32 Side:{-1,1})
        {
            const bool Left=Side<0;
            const TCHAR* ArmName=Left?TEXT("armL"):TEXT("armR");
            const FVector Cuff=Socket(ArmName,Left?FVector(176.7,-217.5,331.3):FVector(120.2,214.2,274.4));
            const FVector Palm=Socket(ArmName,Left?FVector(214.4,-220.7,312.3):FVector(148.7,216.9,243.0));
            for(int k=0;k<3;k++)
            {
                const FVector Seam=Socket(TEXT("skirt"),FVector(97.-18*k,Side*(126.+15*k),238.-29*k));
                Thread(k?Cuff:Palm,Seam,42+17*k,Load,Side*2.17f+k,{.58,.33,.215,.032});
            }
            Silk(Cuff,Across*(Side*.39)-Ahead*.28,119,6.7f,Side*1.9f,{.143,.019,.036,.008});
            Silk(Cuff+Across*Side*4,Across*(Side*.25)-Ahead*.59,78,3.8f,Side*4.2f,{.102,.062,.081,.007});
            // Loose carded fibres catch light as they leave the cuff.
            for(int k=0;k<(Close?14:7);k++)
            {
                const float U=FMath::Frac(Time*.79f+.618034f*k);
                const float Phase=k*2.39f+U*7;
                FVector Strand=Cuff+Airflow*U+Across*(Side*(9+23*U*FMath::Sin(Phase)))
                    +Up*(12*U*FMath::Cos(Phase)-98*U*U);
                const FVector Curl=Forward(Phase*57.f);
                const float Thickness=.29f*FMath::Sin(PI*U)*(.55f+Draft);
                G.Line(Strand,Strand+Curl*2+Up*2,Thickness,{.53,.34,.29,.08});
                G.Line(Strand+Curl*2+Up*2,Strand+Curl*2.3+Up*4,.7f*Thickness,{.42,.25,.21,.05});
            }
        }
    }
    else if(E->Kind==EKind::Widow)
    {
        // Each rib of the glasshouse canopy forms a bead. At the bottom of
        // its ballistic fall the bead becomes three short secondary arcs.
        for(int k=0;k<18;k++)
        {
            const float A=k*PI/9;
            FVector Spout=Socket(TEXT("head"),FVector(10.4+61.2*FMath::Cos(A),61.9*FMath::Sin(A),248.2));
            const float Fall=FMath::Sqrt(float(FMath::Max(1.,Spout.Z-GroundZ)/490.));
            const float Age=FMath::Frac(Time*(.57f+.056f*(k%5))+.618034f*k)*1.21f-.21f;
            const FVector Drift=Airflow*.51+Forward(ActorYaw+k*20)*(8+13*Release);
            const FLinearColor Ice(.46,.69,.68,.105);
            if(Age<0)
                Diffuse(Spout,Eye,1.8f+10*(Age+.21f),{.52,.73,.79,.29});
            else if(Age<Fall)
            {
                const FVector Drop=Spout+Drift*Age-Up*(490*Age*Age);
                G.Line(Drop,Drop+Up*(1+9*Age),.36f,Ice);
                Diffuse(Drop,Eye,2.3f,{.61,.77,.85,.34});
            }
            else if(Age<Fall+.22f)
            {
                const float Age2=(Age-Fall)/.22f;
                const FVector Wet=Spout+Drift*Fall-Up*(490*Fall*Fall);
                Diffuse(Wet+Up*2,Eye,6+14*Age2,{.38,.58,.68,.18f*(1-Age2)});
                for(int b=0;b<3;b++)
                {
                    const FVector Ray=Forward(137.5f*k+120*b);
                    const FVector Fleck=Wet+Ray*(Age2*(12+3*b))+Up*(1+39*Age2*(1-Age2));
                    G.Line(Fleck,Fleck+Ray*1.7,.29f*(1-Age2),Ice);
                }
            }
        }
        const FVector Crown=Socket(TEXT("head"),FVector(0,0,383));
        for(int k=0;k<18;k++)
        {
            const float Age=FMath::Frac(.49f*Time+.618f*k);
            const float Bloom=FMath::Sin(PI*Age);
            const FVector Fleck=Crown+Forward(k*137.51f+Time*23)*(Age*(30+51*Draft))
                +Up*(59*Age-102*Age*Age)+Airflow*(.68*Age);
            Diffuse(Fleck,Eye,(1.9f+2.6f*Load)*Bloom,{.93,.59,.33,.24f*Bloom});
        }
    }
    else if(E->Kind==EKind::Hearse)
    {
        // Alternating exhaust strokes at opposite ends of the undercarriage.
        // The brake vents both sides together. Hot condensate rises after
        // the initial horizontal jet loses pressure.
        for(int32 Side:{-1,1})
        {
            const FVector Rail=Socket(TEXT("body"),FVector(-413,Side*168,223));
            const FVector Exhaust=Socket(TEXT("body"),FVector(313,Side*168,223));
            const FVector Valance=Socket(TEXT("body"),FVector(-447,Side*182,503));
            Silk(Valance,-Ahead*(.2+.97*Walk+1.46*Release)+Across*(.45*Side),
                224,11,Side*3.81f,{.047,.021,.036,.005});
            for(int k=0;k<(Close?28:15);k++)
            {
                const float Age=FMath::Frac(1.05f*Time+k*.618034f);
                const float Cycle=R.Gait*.47f+Pacing*2.8f-4*Age;
                const float Pressure=FMath::Clamp(.32f+.58f*Load+.51f*Release+.83f*Brake
                    +.21f*Side*FMath::Sin(Cycle),.04f,1.f);
                const double Vent=Pressure*(1-FMath::Exp(-5*Age));
                const float Spiral=8.2f*Age+k*2.399f;
                const FVector Plume=(k%2?Rail:Exhaust)+Across*(Side*(19+106*Vent))
                    +Up*(Age*(128*Age-39)+Age*21*FMath::Sin(Spiral))
                    -Ahead*(Age*(31+197*Walk+186*Release+26*FMath::Cos(Spiral)));
                Diffuse(Plume,Eye,13+Age*(46+48*Pressure),
                    {.41,.48,.55,.147f*Pressure*FMath::Square(1-Age)});
            }
            // Brief, cooling flakes of furnace scale ride the hot air.
            for(int k=0;k<13;k++)
            {
                const float Age=FMath::Frac(Time*1.49f+k*.618f);
                const float Heat=(1-Age)*(.27f+.31f*Walk+.42f*Load+.56f*Release+.4f*Brake);
                const FVector Ember=Rail+Across*Side*(18+Age*(29+9*(k%7)))
                    -Ahead*(Age*(67+97*Walk+29*(k%5)))+Up*(Age*(143+17*(k%4)-237*Age));
                Diffuse(Ember,Eye,3.2f*Heat,{1.f,.35f,.096f,.72f*Heat});
            }
        }
    }
    else if(E->Kind==EKind::Paper)
    {
        // A torn edge of testimony, turned in the air about its long axis.
        // During the copied stroke sheets catch on the skirt then peel free.
        for(int k=0;k<(Close?17:9);k++)
        {
            const float Age=FMath::Frac(.71f*Time+.618034f*k);
            const float TurnAngle=Time*1.4f+Age*6.2f+2.39f*k;
            const FVector Out=Forward(k*137.51f);
            const FVector HemPin=Socket(TEXT("skirt"),Out*25+FVector(-6,0,67+8*Out.X));
            const float Lift=FMath::Sin(PI*Age);
            FVector Leaf=HemPin+Out*(Age*(24+29*Draft))+Airflow*(Age*.6)
                +Up*(Lift*(13+21*Draft)-76*Age*Age);
            Leaf.Z=FMath::Max(GroundZ+2.,Leaf.Z);
            const FVector Along=Forward(k*137.f+Age*228);
            const FVector Curl=(Up*FMath::Cos(TurnAngle)+(Along^Up)*FMath::Sin(TurnAngle))*Lift;
            const FVector Axis=Along*(Lift*(2.3+.49*(k%5)));
            const FVector Crease=Leaf+Up*(.59*Lift);
            const FLinearColor Vellum=k%3?FLinearColor(.44,.316,.189,.008):FLinearColor(.22,.143,.069,.01);
            G.Face(Leaf-Axis-Curl,Leaf-Axis+Curl,Crease+Curl*1.3,Crease-Curl,Vellum);
            G.Face(Crease-Curl,Crease+Curl*1.3,Leaf+Axis+Curl*.61,Leaf+Axis*.67-Curl,Vellum*.75f);
            G.Face(Crease-Curl,Crease+Curl*1.3,Leaf-Axis+Curl,Leaf-Axis-Curl,Vellum*.78f);
            G.Face(Leaf+Axis*.67-Curl,Leaf+Axis+Curl*.61,Crease+Curl*1.3,Crease-Curl,Vellum);
            if(Close && !(k%3))
                G.Line(Leaf-Axis*.83+Up*.36,Crease+Up*.24,.14f*Lift,{.068,.034,.021,0});
        }
        for(int32 Side:{-1,1})
        {
            const FVector Cuff=Socket(Side<0?TEXT("armL"):TEXT("armR"),
                Side<0?FVector(24.97,-60.6,102.75):FVector(8.15,43.94,83.19));
            Silk(Cuff,Across*(Side*.27)-Ahead*.25,38,1.63f,Side*2.13f,{.41,.28,.19,.009});
        }
    }
    else if(E->Kind==EKind::Vesper)
    {
        // Paper is posed earlier in the cast loop. Follow the actual hand
        // and forearm sockets, including the recoil of the copied gesture.
        const int32 DollId=S.Nearest(EKind::Paper);
        const bool Paired=S.Enemies.IsValidIndex(DollId) && Rigs.IsValidIndex(DollId+1)
            && S.Enemies[DollId].HP>0 && S.Enemies[DollId].Visible && S.Enemies[DollId].Present
            && FVector::DistSquared(N.Pos,S.Enemies[DollId].Pos)<4800.*4800.;
        for(int32 Side:{-1,1})
        {
            const bool Left=Side<0;
            const TCHAR* ArmName=Left?TEXT("armL"):TEXT("armR");
            for(int k=0;k<2;k++)
            {
                const FVector Finger=k?(Left?FVector(43.23,-32.47,140.44):FVector(33.65,37.17,93.34)):
                    (Left?FVector(36.69,-30.44,154.68):FVector(36.64,36.64,108.85));
                const FVector Start=Socket(ArmName,Finger);
                const float Seed=Side*1.78f+3.1f*k;
                const float Tension=FMath::Clamp(.12f+.08f*FMath::Sin(Pacing*3.3f+Seed)+Load+.34f*Release,0.f,1.f);
                if(Paired)
                {
                    const FVector Joint=k?(Left?FVector(4.19,-41.29,112.74):FVector(-5.52,34.68,108.33)):
                        (Left?FVector(27.84,-61.63,99.38):FVector(8.62,43.33,78.72));
                    const FVector Finish=Pin(Rigs[DollId+1],ArmName,Joint,EKind::Paper);
                    const float Sag=FMath::Clamp(float(FVector::Dist(Start,Finish))*.089f,9.f,59.f);
                    Thread(Start,Finish,Sag+k*13,Tension,Seed,{.337,.217,.116,.057});
                    Diffuse(Start,Eye,2.5f,{.95,.61,.27,.17f+.17f*Tension});
                }
                else
                {
                    const FVector Loose=Start-Up*(55+21*k)+Across*(11*FMath::Sin(Pacing*2.7f+Seed))-Ahead*11;
                    Thread(Start,Loose,8,.1f,Seed,{.23,.122,.093,.018});
                }
            }
        }
        const FVector Lips=Socket(TEXT("head"),FVector(14,-1,150));
        const FVector Voice=(Socket(TEXT("head"),FVector(28,-1,150))-Lips).GetSafeNormal();
        for(int k=0;k<9;k++)
        {
            const float Age=FMath::Frac(1.27f*Time+k*.618f);
            const float Breath=FMath::Max(Load,FMath::Max(0.f,FMath::Sin(2.08f*Time-Age*1.52f)));
            const FVector Exhaled=Lips+Voice*(3+Age*(16+25*Breath))+Up*(13*Age*Age)
                +Across*(Age*4*FMath::Sin(k*2.4f+Age*4));
            Diffuse(Exhaled,Eye,3+Age*12,{.53,.55,.58,.043f*Breath*(1-Age)});
        }
    }
}
