// Weathered flowers from the procession, and torn leaves of the same
// piano part leading from the dress shop to the orchestra pit.
{
    FRandomStream Scatter(32278);
    FGeo Petals, Paper, Stains;
    const FVector Up=FVector::UpVector;
    auto Range=[&](float A,float B){return Scatter.FRandRange(A,B);};
    auto Spill=[&](FVector O,int Count,double Length,double Width,float Bearing){
        for(int i=0;i<Count;i++)
        {
            const float Angle=Range(-180,180);
            const double Size=Range(.63,1.4), Twist=Range(-1.8,1.8);
            FVector X=Forward(Angle)*Size,Y=Forward(Angle+90)*Size;
            FVector P=O+Forward(Bearing)*Length*Range(-1,1)+Forward(Bearing+90)*Width*Range(-1,1)*Range(.18,1)
                     +Up*Range(.66,1.48);
            FLinearColor Dye=i%6==0 ? FLinearColor(.51,.345,.239,0) :
                i%4 ? FLinearColor(.209,.014,.026,0) : FLinearColor(.151,.099,.027,0);
            Dye*=Range(.67,1.63);
            for(int s:{-1,1})
            {
                FVector Mid=P+X*4.8+Up*.43, Tip=P+X*9.6+Up*1.4+Y*Twist;
                FVector Curl=Mid+Y*(s*2.78)+Up*Range(.36,2.3);
                Petals.Face(P,P+X*2.4+Y*(s*1.45)+Up*.36,Curl,Mid,Dye);
                Petals.Face(Mid,Curl,Tip-X*1.2+Y*(s*2.2),Tip,Dye*.91f);
            }
        }
    };
    for(int s:{-1,1})
    {
        Spill({-3495,382.*s,0},167,494,154,3*s);
        Spill({-2280,360.*s,0},98,565,121,2*s);
        Spill({3880,669.*s,0},212,646,238,-4*s);
        Spill({4120,-4520.+692*s,320},357,1130,255,2*s);
        Spill({10240,867.*s,1060},135,1024,367,-11*s);
    }
    Spill({-3700,221,0},88,447,103,-25);
    Spill({-30,425,0},110,780,92,24);
    Spill({-130,-284,0},141,901,80,20);
    Spill({11251,388,1060},132,570,140,7);
    auto Music=[&](FVector Center,int Count,double Width,double Depth){
        for(int i=0;i<Count;i++)
        {
            const float A=Range(0,360);
            FVector X=Forward(A),Y=Forward(A+90);
            FVector P=Center+FVector(Range(-Width,Width),Range(-Depth,Depth),Range(.58,2.1));
            FLinearColor Pulp=FLinearColor(.532,.413,.272,0)*Range(.6,1.04);
            const FLinearColor Ink(.048,.021,.016,0);
            auto Point=[&](double x,double y,double z=0){
                return P+X*x+Y*y+Up*(z+FMath::Max(0.,FMath::Abs(y)-9)*.42+x*.01);};
            for(int k=-2;k<2;k++)
            {
                const double V=k*8.;
                Paper.Face(Point(-11,V),Point(-11,V+8),Point(11,V+8),Point(11,V),Pulp);
                for(int j=0;j<5;j++)
                {
                    const double Row=V+1.62+j*.79;
                    Paper.Face(Point(-9,Row,.13),Point(-9,Row+.25,.13),Point(9,Row+.25,.13),Point(9,Row,.13),Ink);
                }
                for(int j=-8;j<=8;j+=2)
                {
                    double Row=V+Range(1.85,5.1);
                    Paper.Line(Point(j,Row,.16),Point(j,Row+1.6,.17),.24f,Ink);
                    Paper.Box(Point(j,Row,.17),{1.25,.9,.09},{0,A,0},Ink);
                }
            }
        }
    };
    Music({-3662,-276,0},8,201,95);
    Music({-3360,166,0},5,128,80);
    Music({-483,-393,0},12,340,188);
    Music({10463,321,1060},23,660,251);
    Music({11610,341,1060},21,223,156);
    Music({9898,-351,1060},11,243,189);
    // Concentric broken sweeps like needle scratches, left by Vale's hoop.
    const FLinearColor Oxide(.141,.004,.007,0);
    auto Drop=[&](FVector P,float R,float Angle){
        const FVector X=Forward(Angle)*R,Y=Forward(Angle+90)*R;
        const double Size=Range(.39,1.18);
        auto Rim=[&](int j){
            return P+X*FMath::Cos(j*PI/6)*Range(.87,1.14)+Y*Size*FMath::Sin(j*PI/6)*Range(.73,1.15);};
        FVector A=Rim(0);
        for(int j=1;j<12;j+=2){
            FVector B=Rim(j+1);
            Stains.Face(P,A,Rim(j),B,Oxide*Range(.41,1.14));
            A=B;
        }
    };
    auto Trail=[&](FVector Start,FVector End,double Bend,float Scale){
        const FVector Tangent=(End-Start).GetSafeNormal2D(),Side(-Tangent.Y,Tangent.X,0);
        const double YawAngle=Tangent.Rotation().Yaw;
        for(int i=0;i<14;i++){
            double Shift=Range(-28,28)*Scale;
            double Width=Range(.40,5.4)*Scale;
            const int Begin=Scatter.RandRange(0,19), Count=Scatter.RandRange(32,51);
            auto At=[&](int k){
                double T=k/52.;
                return FMath::Lerp(Start,End,T)+Side*(FMath::Sin(T*PI)*Bend+Shift+4*FMath::Cos(T*17))+Up*(.29+.025*i);};
            for(int j=Begin;j<Count;j++){
                FVector A=At(j),B=At(j+1);
                if(Range(0,1)>.12)Stains.Face(A,A+Side*Width*Range(.4,1.2),B+Side*Width*Range(.65,1.32),B,Oxide*Range(.52,.89));
                if(j%5==0)Drop(A+Side*Range(-60,60)*Scale,Range(.62,3.56)*Scale,YawAngle);
            }
        }
        for(int j=0;j<30;j++)Drop(End+Forward(Range(0,360))*Range(4,53)*Scale+Up*Range(.35,.7),Range(1,28)*Scale,YawAngle);
    };
    Trail({-3890,258,0},{-3430,45,0},-31,.56);
    Trail({-3410,22,0},{-2670,-75,0},-135,.82);
    Trail({-2130,-135,0},{-1870,-388,0},30,.74);
    Trail({-990,-118,0},{192,28,0},207,1.3);
    Trail({-590,770,0},{283,-106,0},-181,1.12);
    Trail({769,-270,0},{74,206,0},253,.71);
    Trail({3270,-486,0},{4380,-320,0},-126,1.08);
    Trail({10540,-586,1060},{11250,186,1060},125,.81);
    Trail({10270,-720,1060},{10900,108,1060},29,.42);
    Trail({3440,-4370,320},{3240,-4090,320},139,.58);
    const auto Cover=[&](const FGeo& Data,EOrraFinish Style){
        auto* M=Mesh(Base);
        M->SetCastShadow(false);
        Finish.Surface(Data,M,TEXT("traces"),Style);
    };
    Cover(Petals,EOrraFinish::Hide);
    Cover(Paper,EOrraFinish::Cloth);
    Cover(Stains,EOrraFinish::Hide);
}
