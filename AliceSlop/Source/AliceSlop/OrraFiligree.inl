// Decorative castings, fascias and rigging. All pieces share the existing
// static batches. Open bays line up with the grapple landings and crossovers.
{
    const FVector Up(0,0,1), Along(1,0,0), Across(0,1,0);
    const FLinearColor BlackIron(.037f,.052f,.062f), Enamel(.035f,.124f,.115f),
        Patina(.092f,.207f,.175f), Brass(.51f,.297f,.105f), Tarnish(.266f,.145f,.067f),
        Bone(.477f,.395f,.258f), Claret(.266f,.029f,.045f), Soot(.052f,.029f,.025f);

    auto Rib=[&](FVector A,FVector B,double Gauge,FLinearColor Paint,int Gate=0)
    {
        const FVector V=B-A;
        Box((A+B)*.5,{V.Size()+.4,Gauge,Gauge},Paint,Gate,V.Rotation());
    };
    auto Medallion=[&](FVector Center,FVector Axis,double R,FLinearColor Paint,int Gate=0)
    {
        FVector Prev=Center+Up*R;
        for(int n=1;n<=12;n++)
        {
            const double A=UE_DOUBLE_PI*n/6;
            FVector Tip=Center+(Axis*FMath::Sin(A)+Up*FMath::Cos(A))*R;
            Rib(Prev,Tip,R*.107,Paint,Gate);
            if(n%2==0)Rib(Center,Tip,R*.075,Tarnish,Gate);
            Prev=Tip;
        }
        Box(Center,FVector(R*.32),Brass,Gate,{36,0,28});
    };
    // Ogee corbels share a stepped capital with the rail posts.
    auto Corbel=[&](FVector Top,FVector Axis,double Span,double Rise,int Gate=0)
    {
        FVector Previous=Top-Up*Rise;
        for(int i=1;i<=6;i++)
        {
            const double A=UE_DOUBLE_PI*i/12;
            FVector Node=Top+Axis*(Span*(1-FMath::Cos(A)))-Up*(Rise*(1-FMath::Sin(A)));
            Rib(Previous,Node,11,Enamel,Gate);
            if(i==3 || i==5)Rib(Node,Top+Axis*(Span*(1-FMath::Cos(A))),5,Tarnish,Gate);
            Previous=Node;
        }
        Rib(Top,Top+Axis*Span,12,BlackIron,Gate);
        Box(Top-Up*(Rise*.82),{31,31,8},Tarnish,Gate);
        Box(Top-Up*Rise,{32,32,7},Patina,Gate);
    };
    auto Pillar=[&](FVector Foot,double H,double W,int Gate=0)
    {
        Box(Foot+Up*(H*.5),{W,W,H},Enamel,Gate);
        Box(Foot+Up*15,{W*1.72,W*1.72,30},BlackIron,Gate);
        Box(Foot+Up*41,{W*1.34,W*1.34,27},Patina,Gate);
        Box(Foot+Up*58,{W*1.51,W*1.51,8},Tarnish,Gate);
        Box(Foot+Up*(H-21),{W*1.54,W*1.54,29},Patina,Gate);
        Box(Foot+Up*(H-6),{W*1.96,W*1.96,12},BlackIron,Gate);
        for(double Z:{H-43,H-32,31.}) Box(Foot+Up*Z,{W*1.39,W*1.39,5},Brass,Gate);
        for(double Sign:{-1.,1.})
            Box(Foot+FVector(0,Sign*W*.502,(H+21)*.5),{W*.24,2.2,H-107},Patina,Gate);
    };
    auto Lace=[&](FVector A,FVector B,int Bays,int Gate=0)
    {
        const FVector Span=(B-A)/Bays;
        Rib(A+Up*13,B+Up*13,5.6,BlackIron,Gate);
        Rib(A+Up*77,B+Up*77,4.5,Enamel,Gate);
        Rib(A+Up*85,B+Up*85,6.5,Tarnish,Gate);
        for(int n=0;n<=Bays;n++)
        {
            const FVector P=A+Span*n;
            Box(P+Up*46,{7,7,93},BlackIron,Gate);
            Box(P+Up*94,{11,11,14},Patina,Gate,{0,45,0});
            Box(P+Up*101,{6,6,6},Brass,Gate);
            if(n==Bays)break;
            const FVector Peak=P+Span*.5+Up*77;
            for(double T:{.22,.78})
            {
                const FVector Shoulder=P+Span*T+Up*60;
                Rib(P+Span*T+Up*13,Shoulder,4,Enamel,Gate);
                Rib(Shoulder,Peak,4,Patina,Gate);
                Rib(Shoulder,P+Span*.5+Up*30,3.4,Tarnish,Gate);
            }
            Box(P+Span*.5+Up*51,{9,9,14},Brass,Gate,{0,45,0});
            Rib(P+Span*.5+Up*13,Peak,3,BlackIron,Gate);
        }
    };
    auto Fascia=[&](FVector A,FVector B,int Bays,int Gate=0)
    {
        Rib(A-Up*25,B-Up*25,45,BlackIron,Gate);
        Rib(A-Up*10,B-Up*10,50,Enamel,Gate);
        Rib(A-Up*36,B-Up*36,49,Tarnish,Gate);
        Rib(A-Up*50,B-Up*50,54,BlackIron,Gate);
        for(int n=0;n<=Bays;n++)
        {
            const FVector P=FMath::Lerp(A,B,double(n)/Bays);
            Box(P-Up*25,{58,58,56},Patina,Gate);
            Box(P-Up*25,{42,42,13},Brass,Gate,{0,45,0});
        }
    };
    auto Pipe=[&](FVector Base,FVector Bend,double H)
    {
        Rib(Base+Up*36,Base+Up*H,16,Enamel);
        Rib(Base+Up*36,Base+Up*10+Bend*42,18,Patina);
        Rib(Base+Up*H,Base+Up*(H+46)-Bend*46,17,Patina);
        for(double Z:{41.,H*.36,H*.72,H-7})
        {
            Box(Base+Up*Z,{24,24,14},Tarnish);
            Box(Base+Up*(Z+7),{27,27,3},Brass);
        }
    };
    // A slack rope above the street, black and red strips tied in pairs.
    auto MourningLine=[&](FVector A,FVector B,double Sag,int Count)
    {
        FVector Last=A;
        for(int n=1;n<=Count;n++)
        {
            const double T=double(n)/Count;
            const FVector Knot=FMath::Lerp(A,B,T)-Up*(4*Sag*T*(1-T));
            Rib(Last,Knot,2.8,Tarnish);
            Last=Knot;
            if(n%4==0 || n==Count)continue;
            const FLinearColor Cloth=n%3 ? Claret : BlackIron;
            const double Width=n%2 ? 31 : 19;
            const double Drop=44.+(n*29)%55;
            const FVector End=Knot+FVector(18.+n%5,5, -Drop);
            Box((Knot+End)*.5,{3,Width,Drop+2},Cloth,0,{13,8,-4});
            Box(End+Up*6,{4,Width,4},n%2 ? Tarnish : Bone,0,{13,8,-4});
            for(int j:{-1,1})
                Rib(End+Across*(j*Width*.3),End+FVector(11.,j*Width*.32,-17.-(n+3*j+6)%5*6),6,Cloth);
        }
    };

    // Bell Street. Follow the stairs into a two-storey cast-iron arcade.
    for(double Sign:{-1.,1.})
    {
        const FVector Out=Across*Sign;
        auto Street=[&](double X,double Y,double Z){return FVector(X,Y*Sign,Z);};
        Fascia(Street(-3390,540,341),Street(-1690,540,341),8);
        Lace(Street(-3380,536,350),Street(-2630,536,350),7);
        Lace(Street(-2500,536,350),Street(-2270,536,350),2);
        Lace(Street(-1990,536,350),Street(-1690,536,350),3);
        Lace(Street(-4045,814,9),Street(-3400,814,350),6);
        Rib(Street(-4050,551,-9),Street(-3380,551,336),31,Enamel);
        Rib(Street(-4050,533,-4),Street(-3380,533,341),5,Brass);
        for(int k=0;k<4;k++)
        {
            const double X=-3345.+530*k;
            const FVector Foot=Street(X,579,0);
            Pillar(Foot,309,28);
            if(k)Corbel(Foot+Up*300,-Along,221,109);
            if(k<3)Corbel(Foot+Up*300,Along,221,109);
            Rib(Foot+Up*298,Foot+Up*298+Out*235,23,BlackIron);
            Rib(Foot+Up*210,Foot+Up*296+Out*113,13,Patina);
            for(double Side:{-1.,1.}) Rib(Foot+Up*82+Along*(Side*15),Foot+Up*216+Along*(Side*15),4,Tarnish);
            if(k==3)continue;
            const FVector Crown=Foot+Up*283+Along*265;
            Rib(Crown,Crown-Up*30,9,Enamel);
            Medallion(Crown-Up*47,Along,19,Brass);
        }
        for(double X:{-3790.,-3198.,-2202.,-1590.})Pipe(Street(X,824,0),-Out,760);
        for(int k=0;k<3;k++)
        {
            const FVector PostBase=Street(-3540.+k*922,831,463);
            Rib(PostBase,PostBase+Up*166,17,BlackIron);
            Corbel(PostBase+Up*149,-Out,127,103);
            Rib(PostBase+Up*149-Out*116,PostBase+Up*115-Out*116,4,Brass);
            Box(PostBase+Up*105-Out*116,{12,12,19},Tarnish,0,{27,45,14});
        }

        const double Upper=Sign<0 ? 854 : 971;
        const double Inner=Sign<0 ? 448 : 385;
        const double Start=Sign<0 ? -3025 : -3220;
        Fascia(Street(Start,Inner,Upper-9),Street(Start+1390,Inner,Upper-9),7);
        Lace(Street(Start,Inner,Upper),Street(Start+398,Inner,Upper),4);
        Lace(Street(Start+821,Inner,Upper),Street(Start+1095,Inner,Upper),3);
        for(int n=0;n<4;n++)
        {
            const FVector Back=Street(Start+30+n*439,823,Upper-71);
            Rib(Back-Up*245,Back+Up*44,27,Enamel);
            Rib(Back,Back-Out*(823-Inner),25,Oak);
            Corbel(Back-Up*12,-Out,810-Inner,210);
            Rib(Back-Up*184,Back-Out*230,10,Tarnish);
        }
    }
    // Suspend the broken landing from the high trusses, preserving both jump gaps.
    for(double X:{-2830.,-2270.})
    {
        Rib({X,-445,869},{X,-210,886},21,BlackIron);
        Rib({X,-235,889},{X,402,889},24,Enamel);
        Rib({X,165,898},{X,391,932},18,Tarnish);
        for(double Y:{-228.,21.})Rib({X,Y,884},{X,Y,916},29,Patina);
    }
    for(double Y:{-222.,19.})Rib({-2860,Y,890},{-2240,Y,890},29,BlackIron);
    MourningLine({-3198,-819,766},{-3110,823,801},178,21);
    MourningLine({-1905,-446,788},{-1980,382,911},186,14);

    // The cutting room. Tall blind fanlights either side of the grille.
    // Scarlet uprights inside the panel moulding read as bolts of fabric.
    for(double Sign:{-1.,1.})
    {
        const FVector Out=Across*Sign;
        Fascia({-1490,957*Sign,888},{1490,957*Sign,888},10);
        const FVector Mid(1454,944*Sign,0);
        for(int n=-1;n<=1;n++)
        {
            const FVector Bay=Mid+Out*(295*n);
            Box(Bay+Up*283,{29,279,512},Soot);
            Box(Bay+Up*314-Along*18,{15,230,401},n ? Velvet : Claret);
            Box(Bay+Up*426-Along*26,{8,217,152},BlackIron);
            for(double Side:{-1.,1.})
            {
                const FVector Frame=Bay+Out*(124*Side)-Along*18;
                Rib(Frame+Up*83,Frame+Up*529,15,Tarnish);
                Rib(Frame+Up*529,Bay+Up*665-Along*18,17,Brass);
                Rib(Frame+Up*505,Bay+Up*625-Along*18,12,Enamel);
                for(int Fold=1;Fold<=3;Fold++)
                {
                    const FVector Panel=Bay+Out*(Side*Fold*30)-Along*29;
                    Rib(Panel+Up*115,Panel+Up*346,13,Velvet*.46f);
                }
            }
            Medallion(Bay+Up*432-Along*31,Across,76,Tarnish);
            for(double Z:{101.,344.,524.}) Box(Bay+Up*Z-Along*18,{44,296,12},Tarnish);
        }
        Box(Mid+Up*46-Along*13,{51,928,85},Soot);
        Box(Mid+Up*85-Along*14,{55,938,11},Copper);
        for(double X:{-1239.,-620.,0.,620.,1239.})
        {
            const FVector Joint(X,Sign*968,818);
            Rib(Joint-Up*120+Out*324,Joint+Out*324,26,Oak);
            Rib(Joint-Up*115+Out*325,Joint,14,Tarnish);
            Rib(Joint,Joint+Out*412,27,BlackIron);
            Corbel(Joint+Out*310-Up*22,-Out,305,147);
            Rib(Joint,Joint+Up*93-Out*125,15,Iron);
            Box(Joint+FVector(0,0,43),{59,93,91},Patina);
        }
        Pillar({1438,Sign*467,0},808,51);
    }
    for(double Z:{56.,176.,612.,771.})
    {
        Box({1481,0,Z},{23,905,21},Enamel,1);
        for(int k=-8;k<=8;k++)Box({1465,54.*k,Z},{10,11,11},Brass,1,{0,0,45});
    }
    for(int k=-4;k<=4;k++)
    {
        const double Y=108.*k;
        for(double Side:{-1.,1.})
        {
            Rib({1472,Y,172},{1472,Y+46*Side,371},7,BlackIron,1);
            Rib({1472,Y+46*Side,371},{1472,Y,615},7,Tarnish,1);
        }
    }
    Box({1466,0,837},{92,1070,78},BlackIron);
    Box({1466,0,878},{102,1090,12},Tarnish);
    Medallion({1433,0,389},Across,119,Brass,1);
    for(int k=-2;k<=2;k++)
    {
        const double X=k*620.;
        Rib({X,-953,898},{X,953,898},34,BlackIron);
        for(int n=-4;n<=4;n++)
            Rib({X,n*212.-106,901},{X,n*212.+106,918},10,Tarnish);
    }
    MourningLine({-618,-962,889},{-586,962,891},133,20);

    // The winter garden. Use the pipework and cast mouldings to outline the
    // palm beds, with small copper lancets around their dark recessed panels.
    for(double Sign:{-1.,1.})
    {
        for(int k=-1;k<=1;k++)
        {
            const FVector P(4400.+k*1180,-4440.+Sign*993,320);
            Box(P+Up*15,{312,296,29},BlackIron);
            Box(P+Up*33,{305,290,12},Tarnish);
            Box(P+Up*77,{295,280,77},Enamel);
            Box(P+Up*120,{313,297,16},Patina);
            Box(P+Up*134,{322,304,13},Tarnish);
            Box(P+Up*142,{290,267,6},Soot);
            for(double Side:{-1.,1.})
            {
                for(int kx=-1;kx<=1;kx++)
                {
                    const FVector Face=P+FVector(88.*kx,143*Side,42);
                    Box(Face+Up*33,{68,7,63},BlackIron);
                    Rib(Face+FVector(-26,4*Side,9),Face+FVector(0,4*Side,63),5,Patina);
                    Rib(Face+FVector(26,4*Side,9),Face+FVector(0,4*Side,63),5,Patina);
                    Box(Face+Up*25,{10,17,13},Brass,0,{45,0,0});
                }
                for(double Corner:{-1.,1.})
                    Box(P+FVector(144*Corner,137*Side,75),{18,18,86},Copper);
            }
        }
        const double Y=Sign>0 ? -2862 : -6016;
        const double X0=Sign>0 ? 3720 : 2530;
        for(double Z:{375.,554.,617.})
            Rib({X0,Y,Z},{6120,Y,Z},Z==617 ? 29 : 15,Z==617 ? Patina : BlackIron);
        const int Count=Sign>0 ? 6 : 9;
        for(int k=0;k<Count;k++)
        {
            const double X=X0+(6120-X0)*(k+.5)/Count;
            Box({X,Y,467},{38,33,290},Enamel);
            for(double Side:{-1.,1.})
                Corbel({X,Y,554},Along*Side,168,134);
        }
    }
    Fascia({5430,-5730,892},{5430,-3710,892},11);
    Lace({5427,-5380,898},{5427,-4820,898},5);
    Lace({5427,-4010,898},{5427,-3720,898},3);
    for(int n=0;n<4;n++)
    {
        const FVector P(5850,-5530.+560*n,320);
        Pillar(P,530,31);
        Corbel(P+Up*521,-Along,403,247);
        Rib(P+Up*224,P+Up*514-Along*354,18,Patina);
        Rib(P+Up*512,P+Up*512-Along*413,22,BlackIron);
        Pipe(P+Across*48,-Across,476);
    }

    // Waterside pier collars, tide stains and great timber knees visible on
    // the dive. Keep the main channel between the bents open for swimming.
    for(double Sign:{-1.,1.})
    {
        const double Y=982*Sign;
        Rib({2680,Y,-51},{4755,Y,-51},62,Oak);
        for(int n=0;n<4;n++)
        {
            const FVector P(2730.+n*648,Y,-685);
            for(double Z:{37.,74.,461.,565.,591.})
                Box(P+Up*Z,{137,135,18},Z==461 ? Patina : Tarnish);
            Box(P+Up*20,{164,163,45},BlackIron);
            Box(P+Up*628,{177,174,62},Enamel);
            for(double Side:{-1.,1.})
            {
                if((n==0 && Side<0) || (n==3 && Side>0))continue;
                Rib(P+Up*414,P+Up*618+Along*(Side*271),32,Oak);
                Rib(P+Up*366,P+Up*619+Along*(Side*271),11,Copper);
            }
        }
        const FVector Bank(4330,Sign*3072,-685);
        const int Gate=Sign>0 ? 3 : 0;
        for(double Z:{27.,535.,603.,911.,967.})
            Box(Bank+Up*Z,{3560,60,38},Z==603 ? Patina : Stone,Gate);
        for(int n=-3;n<=3;n++)
        {
            const FVector Pier=Bank+Along*(492*n);
            Box(Pier+Up*480,{129,103,946},Slate,Gate);
            for(double Z:{69.,500.,890.,938.})
                Box(Pier+Up*Z,{169,136,37},Stone,Gate);
            if(n==3)continue;
            for(double Side:{-1.,1.})
            {
                const FVector Foot=Pier+Along*(246+Side*210)+Up*610;
                const FVector Knee=Foot+Up*194-Along*(Side*104);
                Rib(Foot,Knee,32,Enamel,Gate);
                Rib(Knee,Pier+Along*246+Up*883,27,Patina,Gate);
                Box(Knee,{49,49,49},Tarnish,Gate,{35,0,0});
            }
        }
    }

    // Necropolis Station and uphill viaduct. Stiffened girders under the
    // inclined walks, tapering out at the handoffs to the masonry landings.
    auto Girder=[&](FVector A,FVector B,int Panels,int Gate)
    {
        Rib(A,B,28,BlackIron,Gate);
        Rib(A-Up*78,B-Up*78,19,Enamel,Gate);
        Rib(A-Up*91,B-Up*91,8,Tarnish,Gate);
        for(int n=0;n<Panels;n++)
        {
            FVector P=FMath::Lerp(A,B,double(n)/Panels);
            FVector Q=FMath::Lerp(A,B,double(n+1)/Panels);
            if(n%2) P.Z-=78;
            else Q.Z-=78;
            Rib(P,Q,11,Patina,Gate);
            Box(P,{22,22,22},Tarnish,Gate,{0,45,0});
        }
    };
    for(double Sign:{-1.,1.})
    {
        const double Y=4660.+Sign*1330;
        const double Lip=Y-Sign*168;
        Fascia({3465,Lip,951},{6055,Lip,951},11);
        Lace({3465,Lip,963},{3950,Lip,963},4);
        Lace({4560,Lip,963},{5340,Lip,963},7);
        Lace({5830,Lip,963},{6040,Lip,963},2);
        for(int n=-1;n<=1;n++)
        {
            const FVector Foot(4650.+n*1070,Y,475);
            Pillar(Foot,437,98);
            Rib(Foot+Up*412-Across*170,Foot+Up*412+Across*170,37,BlackIron);
            Rib(Foot+Up*269,Foot+Up*411-Across*(164*Sign),17,Patina);
            for(double Side:{-1.,1.})
            {
                const double End=n*Side>0 ? 203 : 444;
                Corbel(Foot+Up*414,Along*Side,End,173);
                Rib(Foot+Up*396,Foot+Up*396+Along*(End*Side),27,Tarnish);
            }
        }
        for(int n=0;n<2;n++)
        {
            const FVector Crown(4115.+n*1070,Y,876);
            Rib(Crown,Crown-Up*45,9,BlackIron);
            Medallion(Crown-Up*78,Along,39,Tarnish);
        }
        Girder({3380+Sign*245,-1040,-46},{3380+Sign*245,-2840,273},12,2);
        Girder({3490+Sign*228,1050,-47},{3490+Sign*228,2980,428},13,3);
        Girder({7290+Sign*344,3980,435},{7290+Sign*344,876,1015},18,5);
        Girder({4600,330+Sign*202,-43},{6820,330+Sign*202,1013},13,5);
        Girder({6890+Sign*146,-3560,1049},{6890+Sign*146,-865,1018},14,5);
        const FVector Buttress(6210,Sign*555,-682);
        for(double Z:{63.,550.,615.,939.,1110.,1170.})
            Box(Buttress+Up*Z,{391,350,37},Z==615 ? Tarnish : Stone);
        Pipe(Buttress-Along*188,-Along,1095);
        const double RampSide=7290+Sign*344;
        for(int n=0;n<=12;n++)
        {
            const double T=double(n)/12;
            const FVector P(RampSide,3980-3104*T,477+580*T);
            Box(P+Up*46,{11,11,98},BlackIron,5);
            Box(P+Up*97,{16,16,21},Patina,5,{0,45,0});
        }
        for(double Z:{498.,558.})
            Rib({RampSide,3980,Z},{RampSide,876,Z+580},7,Z==498 ? BlackIron : Tarnish,5);

        // The royal boxes repeat the trim at the street's entrance.
        Fascia({9440,Sign*1304,1441},{11920,Sign*1304,1441},11);
        for(int n=-1;n<=1;n++)
        {
            const FVector Capital(10680.+1100*n,Sign*1440,1389);
            for(double Side:{-1.,1.})
                Corbel(Capital,Along*Side,n*Side>0 ? 137 : 359,141);
        }
    }
}
