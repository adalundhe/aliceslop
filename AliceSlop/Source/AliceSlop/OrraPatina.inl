// Local relief and architectural trim. Keep batches per district so
// the gallery and the concealed track bed don't share shadow bounds.
{
    FRandomStream Age(127951);
    const FVector X(1,0,0),Y(0,1,0),Z(0,0,1);
    const FLinearColor Bronze(.39,.209,.074,0),Verdigris(.067,.111,.088,0),
        Pitted(.109,.055,.029,0), Char(.027,.023,.027,0), SlateTint(.136,.126,.119,0);
    auto Rand=[&](double Low,double High){return double(Age.FRandRange(float(Low),float(High)));};
    auto Install=[&](FGeo& Part,EOrraFinish Style,int Gate=0,bool Cast=true)
    {
        if(!Part.P.Num())return;
        auto* PieceMesh=Mesh(Base);
        PieceMesh->SetCastShadow(Cast);
        Finish.Surface(Part,PieceMesh,TEXT("patina"),Style);
        Gated(PieceMesh,Gate);
        Part=FGeo{};
    };
    // A chipped paver or piece of ballast, with chipped crown and skewed silhouette.
    FGeo Wrought,Rubble,Velour;
    auto Spall=[&](FVector P,double R,FLinearColor Tint)
    {
        const FVector Edge=Forward(float(Rand(0,360)))*R;
        const FVector Wide=((-Edge)^Z)*Rand(.39,.93);
        const FVector A=P-Edge-Wide*.41,B=P-Edge*.43+Wide,C=P+Edge+Wide*.61,D=P+Edge*.64-Wide;
        const FVector Lift=Z*R*Rand(.39,.87);
        const FVector A1=P+(A-P)*.68+Lift*.72,B1=P+(B-P)*.39+Lift,C1=P+(C-P)*.79+Lift*.95,D1=P+(D-P)*.68+Lift*.61;
        Rubble.Face(A,B,B1,A1,Tint*.81f);
        Rubble.Face(B,C,C1,B1,Tint*.61f);
        Rubble.Face(C,D,D1,C1,Tint);
        Rubble.Face(D,A,A1,D1,Tint*.84f);
        Rubble.Face(A1,B1,C1,D1,Tint*1.07f);
    };
    auto Coil=[&](FVector Origin,FVector Across,FVector Above,double R,FLinearColor Tint)
    {
        FVector Prev=Origin+Across*R;
        for(int i=1;i<=25;++i)
        {
            const double A=i*.343;
            const FVector Next=Origin+(Across*FMath::Cos(A)+Above*FMath::Sin(A))*R*(1-i*.035);
            Wrought.Line(Prev,Next,float(R*(.069-.0013*i)),Tint);
            Prev=Next;
        }
    };
    // Bell Street. Remains of a cast gallery with paired scrolled brackets,
    // scalloped fan tops and fallen lintel stones at the base of each post.
    for(int s:{-1,1})
    {
        for(int i=0;i<4;++i)
        {
            const FVector P(-3345.+530*i,s*579.,0);
            for(int h:{9,25,218,294,308})
            {
                const double Width=h==9?54:h==25?46:h==218?33:48;
                Wrought.Box(P+Z*h,{Width,Width,h==9?18.:7.},{0,0,0},h==218?Bronze:Verdigris);
            }
            for(int d:{-1,1})
            {
                if((i==0 && d<0)||(i==3 && d>0))continue;
                const FVector Across=X*d;
                const FVector Corner=P+Z*305;
                Wrought.Line(Corner+Across*136,Corner-Z*104,6,Pitted);
                Coil(Corner+Across*44-Z*31,-Across,Z,33,Verdigris*1.6f);
                Wrought.Line(Corner+Across*104,Corner+Across*104-Z*24,2,Pitted);
                Coil(Corner+Across*88-Z*14,Across,-Z,16,Bronze*.71f);
            }
            for(int a=0;a<43;++a)
                Spall(P+FVector(Rand(-109,109),-s*Rand(14,83),-.5),Rand(2,16),
                    (a%5==0?Pitted:SlateTint)*float(Rand(.55,1.6)));
        }
        for(int b=0;b<3;++b)
        {
            const FVector Ridge(-3345.+530*b,s*579.,307);
            Wrought.Box(Ridge+X*265,{530,24,12},{0,0,0},Char);
            for(int j=0;j<15;++j)
            {
                const FVector C=Ridge+X*(19+35*j)-Y*(s*13);
                const FVector Top=C+Z*Rand(3,6);
                Wrought.Line(C-X*11,Top,2,Verdigris);
                Wrought.Line(C+X*11,Top,2,Verdigris);
                Wrought.Box(C,{4,4,4},{45,0,0},Bronze);
            }
        }
        // Segmented kerb with broken corners along the gutter.
        for(int k=0;k<38;++k)
        {
            const double Px=-4100+65*k;
            const double W=Rand(19,29),H=Rand(3,7);
            const FVector P(Px,494.*s,0);
            if(k%11==4 || k%19==0)
            {
                for(int j=0;j<13;++j)Spall(P+FVector(Rand(-40,40),Rand(-17,17),-.19),Rand(2,9),SlateTint);
                continue;
            }
            const FVector A=P-X*31-Y*W*.5, B=P-X*31+Y*W*.5, C=P+X*31+Y*W*.5,D=P+X*31-Y*W*.5;
            const FVector E=A+Z*H+X*Rand(1,9)+Y*2,F=B+Z*H-Y*2,G=C+Z*H-X*Rand(1,6)-Y*2,H1=D+Z*H+Y*2;
            FLinearColor Dye=SlateTint*float(Rand(.65,1.33));
            Rubble.Face(A,B,F,E,Dye);Rubble.Face(B,C,G,F,Dye);
            Rubble.Face(C,D,H1,G,Dye);Rubble.Face(D,A,E,H1,Dye);
            Rubble.Face(E,F,G,H1,Dye*1.25f);
        }
    }
    Install(Wrought,EOrraFinish::Metal);
    Install(Rubble,EOrraFinish::Castle);
    // Vale's abandoned cutting patterns. The folds share a continuous
    // selvedge, but whole strips have torn away below the beam.
    for(int s:{-1,1})for(int b=-2;b<=2;++b)
    {
        const FVector Beam(620.*b,s*1000.,915);
        const double Drop=Rand(191,463);
        auto EdgeAt=[&](int k,double h)
        {
            const double Fold=FMath::Sin(k*1.61+b)*11+4*FMath::Sin(k*.67);
            return Beam+Y*(s*(-116+9*k))+X*(Fold*(1+h*.76)+h*h*37)-Z*(Drop*h);
        };
        for(int k=0;k<26;++k)
        {
            const double H=Rand(.71,.96)+.12*FMath::Sin(k*.28);
            const FLinearColor Dye=k==0||k==25?Bronze:FLinearColor(.136,.013,.021,0)*float(Rand(.63,1.15));
            Velour.Face(EdgeAt(k,0),EdgeAt(k+1,0),EdgeAt(k+1,.44),EdgeAt(k,.44),Dye);
            if(k%9!=1)
            {
                Velour.Face(EdgeAt(k,.44),EdgeAt(k+1,.44),EdgeAt(k+1,H),EdgeAt(k,H+.056),Dye*.86f);
                if(k%3==0)Velour.Line(EdgeAt(k,H+.056),EdgeAt(k,H+Rand(.12,.38)),.55f,Dye);
            }
        }
        Wrought.Box(Beam,{34,278,15},{0,0,0},Pitted);
        for(int d:{-1,1})Wrought.Line(Beam+Y*(d*137),Beam-Z*54,4,Verdigris);
    }
    Install(Velour,EOrraFinish::Cloth);
    Install(Wrought,EOrraFinish::Metal);
    // Radial, broken brass inlays. Each region has a different wear pattern.
    auto Fillet=[&](FVector Mid,double Radius,double Width,int Spokes,double Rise,FLinearColor Hue)
    {
        const int Count=Spokes*8;
        for(int j=0;j<Count;++j)
        {
            const double Angle=j*360./Count;
            const FVector A=Forward(float(Angle)),B=Forward(float(Angle+360./Count));
            const double W=Width*Rand(.56,1.03);
            const FVector P=Mid+Z*Rise;
            if(Age.FRand()>.056f)
                Wrought.Face(P+A*Radius,P+A*(Radius+W),P+B*(Radius+W),P+B*Radius,Hue*float(Rand(.47,1.09)));
            if(j%8==0)
            {
                const FVector Cross=Z^A;
                const FVector Hub=P+A*(Radius-Width*1.42);
                Wrought.Face(Hub-A*Width*1.8,Hub+Cross*Width*.61,Hub+A*Width*1.3,Hub-Cross*Width*.61,Hue);
            }
        }
    };
    // The faint tape ring on Vale's workshop boards.
    Fillet({251,0,0},723,3,24,.38,Bronze*.6f);
    Fillet({251,0,0},734,1.6,24,.42,Verdigris);
    Install(Wrought,EOrraFinish::Metal,0,false);
    // Lily Quay. Ribs in a split cast drain encircle the winch. Grates
    // can collect ballast as the drowned street rises back to the surface.
    for(int s:{-1,1})
    {
        for(int j=0;j<5;++j)
        {
            const FVector Centre(2840.+409*j,707.*s,0);
            const double R=Rand(27,38);
            Fillet(Centre,R,5,7,.78,Verdigris*1.38f);
            for(int i=-5;i<=5;++i)
            {
                if(i==3 && j%2)continue;
                const double H=R*i*.17;
                const double Len=FMath::Sqrt(R*R-H*H);
                Wrought.Box(Centre+Z*.48+X*H,{R*.099,Len*2,1.24},{0,0,0},i%3?Pitted:Verdigris);
            }
            for(int k=0;k<24;++k)
                Spall(Centre+Forward(float(Rand(0,360)))*Rand(R,2.6*R)-Z*.32,Rand(1.4,7),SlateTint*float(Rand(.25,1.06)));
        }
        // Bands stained by salt around submerged cast-iron piers.
        for(int i=0;i<4;++i)
        {
            const FVector Pier(2730.+648*i,982.*s,0);
            for(int h:{-84,-109,-421,-437,-643})
                Wrought.Box(Pier+Z*h,{138,134,8},{0,0,0},h==-109?Bronze*.66f:Verdigris);
            for(int j=0;j<18;++j)
            {
                const FVector P=Pier+FVector(Rand(-61,61),-s*63.,-96);
                Wrought.Line(P,P+X*Rand(-6,6)-Z*Rand(23,143),float(Rand(1.5,4)),Verdigris*.75f);
            }
        }
    }
    Fillet({3440,-340,0},138,5,16,.61,Pitted);
    Install(Wrought,EOrraFinish::Metal);
    Install(Rubble,EOrraFinish::Slate,0,false);

    // Winter Gardens. A rust-coloured infection creeps down over roots
    // and into the paving, pushing up leaves and loose fragments.
    for(int s:{-1,1})for(int b=-1;b<=1;++b)
    {
        const FVector Bed(4400.+b*1180,-4440.+s*993,320);
        for(int j=0;j<13;++j)
        {
            const FVector Dir=Forward(float(-s*90+Rand(-68,68))),Across=Z^Dir;
            const double Reach=Rand(242,595);
            const double Radius=Rand(4,13);
            auto Root=[&](int k)
            {
                const double T=k/18.;
                return Bed+Dir*(Reach*T)+Across*(37*FMath::Sin(k*.72+j)+27*FMath::Sin(k*.21))
                    +Z*(73*FMath::Square(1-FMath::Min(1.,T*2.7))+.17);
            };
            for(int k=0;k<18;++k)
            {
                const double A=Radius*(1-k/19.);
                const FVector P=Root(k),Next=Root(k+1);
                Velour.Face(P-Across*A,P+Z*(A*1.43),Next+Z*(A*1.25),Next-Across*A*.9,Pitted);
                Velour.Face(P+Z*(A*1.43),P+Across*A,Next+Across*A*.9,Next+Z*(A*1.25),Char*1.8f);
                if(k<6 || k%3)continue;
                const FVector Stem=Across*(k%2?1.:-1.)+Dir*.32;
                const FVector Rib=P+Stem*Rand(17,29)+Z*Rand(5,28);
                const FVector Tip=Rib+Stem*17+Z*Rand(-3,11);
                for(int d:{-1,1})
                {
                    const FVector Edge=Rib+Dir*(d*Rand(7,16))-Z*6;
                    Velour.Face(P,Edge,Tip,Rib,(j%4?FLinearColor(.043,.116,.047,0):Pitted)*float(Rand(.54,1.39)));
                }
                for(int m=0;m<2;++m)
                    Spall(P+Across*Rand(-49,49)-Z*(P.Z-319.7),Rand(2,11),SlateTint*float(Rand(.57,1.51)));
            }
        }
    }
    Install(Velour,EOrraFinish::Hide);
    Install(Rubble,EOrraFinish::Slate);
    // Track fasteners, jaw plates, flaked sleepers and packed clinker.
    // Everything follows gate 3, including the loose stones at the points.
    for(int j=-12;j<=12;++j)
    {
        const FVector Tie(4440.+j*160,4650,475);
        for(int s:{-1,1})
        {
            const FVector Seat=Tie+Y*(s*245);
            Wrought.Box(Seat+Z*15,{63,119,5},{0,0,0},Pitted*float(Rand(.61,1.38)));
            for(int d:{-1,1})
            {
                const FVector Jaw=Seat+Y*(d*33);
                Wrought.Box(Jaw+Z*19,{51,15,11},{0,0,0},Verdigris);
                for(int f:{-1,1})
                {
                    const FVector Bolt=Jaw+X*(f*16)+Y*(d*13);
                    Wrought.Box(Bolt+Z*20,{12,12,6},{0,0,0},Char);
                    Wrought.Box(Bolt+Z*24,{8,8,5},{0,Rand(0,78),0},j%5==0?Bronze*.59f:SlateTint);
                }
            }
            for(int k=0;k<5;++k)
            {
                const FVector P=Tie+FVector(Rand(-30,30),s*Rand(279,319),14.82);
                const FVector Tip=P+FVector(Rand(-3,3),s*Rand(14,32),0);
                Wrought.Face(P-X*.59,P+X*1.17,Tip+X*.63,Tip,Char);
            }
            if(j==12)continue;
            for(int k=0;k<50;++k)
            {
                const double R=Rand(2.4,11.7);
                const FVector P=Tie+FVector(Rand(38,122),s*Rand(3,372),-.71);
                Spall(P,R,(k%7?SlateTint:Pitted)*float(Rand(.21,1.22)));
            }
        }
    }
    Install(Wrought,EOrraFinish::Metal,3);
    Install(Rubble,EOrraFinish::Castle,3,false);

    // A marquetry soundboard laid across the stage. Fine rings, alternating
    // ebony and gilt petals, and short broken checks in the old varnish.
    const FVector Soundboard(10710,0,1060);
    for(double R:{327.,341.,842.,891.,905.,1210.,1222.})
        Fillet(Soundboard,R,R==842?8:3.1,32,.53,R==891?Char:Bronze*.64f);
    for(int j=0;j<32;++j)
    {
        const FVector Axis=Forward(11.25f*j),Side=Z^Axis;
        const FVector A=Soundboard+Axis*857+Z*.47,B=Soundboard+Axis*879+Z*.47;
        const FVector C=Soundboard+Axis*1140+Z*.41;
        const FLinearColor Trim=j%2?Bronze*.61f:Pitted;
        for(int s:{-1,1})
        {
            Wrought.Face(A,B+Side*(s*36),B+Side*(s*38),A+Axis*3,Trim);
            const FVector Stem=Soundboard+Axis*987+Side*(s*32)+Z*.41;
            Wrought.Face(C,Stem,Stem+Side*(s*4),C+Side*(s*1.2),Trim);
            Wrought.Face(Stem,Stem+Side*(s*4),B+Axis*39+Side*(s*2),B+Axis*39,Trim);
        }
        for(int k=0;k<6;++k)
        {
            const FVector P=Soundboard+Axis*Rand(334,1207)+Side*Rand(-29,29)+Z*.67;
            const FVector Tail=P+X*Rand(-64,60)+Y*Rand(-3,3);
            Wrought.Face(P,P+Y*Rand(.42,1.55),Tail+Y*.21,Tail,k%4?Char:Bronze*.55f);
        }
    }
    Install(Wrought,EOrraFinish::Wood,0,false);
    // Filigree brackets beneath the balcony, anchored back to the posts.
    for(int s:{-1,1})for(int i=-1;i<=1;++i)
    {
        const FVector P(10680.+1100*i,s*1440.,1410);
        for(int d:{-1,1})
        {
            const FVector Across=X*d;
            Wrought.Line(P-Z*158,P+Across*140,6,Bronze*.68f);
            Coil(P+Across*56-Z*42,-Across,Z,45,Bronze);
            Wrought.Line(P-Z*12,P+Across*138-Z*12,4,Verdigris);
        }
        for(int h=0;h<5;++h)
            Wrought.Box(P-Z*(8.+13*h),{83.-8*h,83.-8*h,10},{0,0,0},h%2?Bronze:Char);
    }
    Install(Wrought,EOrraFinish::Metal);
}
