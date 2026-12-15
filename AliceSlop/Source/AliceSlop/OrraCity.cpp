#include "OrraSim.h"
#include "OrraFanlight.h"
using namespace Orra;

const TCHAR* Orra::Title(uint8 Kind)
{
    static const TCHAR* Names[] = { TEXT("The Night Beadle"), TEXT("The Usher"), TEXT("The Stitchling"), TEXT("The Uninvited"), TEXT("The Drowned"), TEXT("Bell Widow"), TEXT("False Coffin"), TEXT("The Bearer"), TEXT("Choir of Wax"), TEXT("The Penitent"), TEXT("The Chimney Sweep"), TEXT("The Bridal Veil"), TEXT("The Photographer"), TEXT("The Lamplighter"), TEXT("The Sexton"), TEXT("The Eavesdropper"), TEXT("Mrs. Vale  /  The Unfinished Mother"), TEXT("Miss Bell  /  The Glasshouse Widow"), TEXT("The Late Hearse"), TEXT("The Understudy"), TEXT("Edmund Vesper  /  The Accompanist") };
    return Names[Kind];
}
const TCHAR* Orra::Model(uint8 Kind)
{
    static const TCHAR* Models[] = { TEXT("watch"),TEXT("usher"),TEXT("crawler"),TEXT("shade"),TEXT("drowned"),TEXT("caller"),TEXT("mimic"),TEXT("warden"),TEXT("choir"),TEXT("penitent"),TEXT("sweep"),TEXT("veil"),TEXT("plate"),TEXT("moth"),TEXT("knell"),TEXT("gutter"),TEXT("vale"),TEXT("widow"),TEXT("hearse"),TEXT("paper"),TEXT("vesper") };
    return Models[Kind];
}

bool FOrraSim::On(int32 Gate) const
{
    switch(Gate)
    {
        case 1: return !Reel;
        case 2: return Pall==0;
        case 3: return Pall==1 || Arrived();
        case 4: return Arrived();
        case 5: return TrainWon;
        case 6: return !TrainWon;
        case 7: return Filled;
        case 8: return Valve;
        default: return true;
    }
}

void FOrraSim::Layout()
{
    Nell.Pos=Checkpoint=FVector(-3720,0,3);
    const FLinearColor Iron(.068,.081,.098), Slate(.15,.17,.19), Stone(.26,.265,.26), Copper(.31,.146,.047), Oak(.16,.08,.05), Velvet(.23,.014,.015);
    auto Place=[&](const TCHAR* Asset, FVector P, float A=0, float Scale=1, int32 Gate=0){
        Set.Add({Asset,P,FVector(Scale),FRotator(0,A,0),FLinearColor::White,Gate});
    };
    auto Box=[&](FVector P,FVector D,FLinearColor C,int32 Gate=0, FRotator R=FRotator::ZeroRotator){
        Set.Add({TEXT("box"),P,D,R,C,Gate});
    };
    auto Wall=[&](FVector P,FVector D,FLinearColor C,int32 Gate=0){
        const EOrraBody Finish=C==Oak?EOrraBody::Wood:C==Velvet?EOrraBody::Fabric:
            C==Copper?EOrraBody::Metal:EOrraBody::Stone;
        Walls.Add({FBox::BuildAABB(P,D*.5),Gate,Finish});
        if((P.X<8580 && P.Y!=876 && P.Y!=-876) || Gate==6) Box(P,D,C,Gate);
    };
    auto Deck=[&](FVector P, FVector D, FLinearColor C, int32 Gate=0, float Sx=0,float Sy=0){
        Decks.Add({P,D,Sx,Sy,Gate});
        const FRotator R(FMath::RadiansToDegrees(FMath::Atan(Sx)),0,-FMath::RadiansToDegrees(FMath::Atan(Sy)));
        const FVector Ext(D.X*FMath::Sqrt(1+Sx*Sx),D.Y*FMath::Sqrt(1+Sy*Sy),D.Z);
        Box(P-FVector(0,0,D.Z*.5),Ext,C,Gate,R);
    };
    auto Patio=[&](FVector P,double X,double Y,FLinearColor Col,int Gate=0,bool Planks=false){
        Deck(P,{X,Y,40},Col*.5f,Gate);
        Set.Last().Floor=Planks?2:(P.Y< -2800 || P.X>6500)?3:1;
        Set.Last().Tint=Planks ? FLinearColor(.18,.124,.089) :
            FLinearColor(.168,.20,.234);
    };
    auto Stair=[&](FVector A,FVector B,float Width,int Gate=0){
        const FVector Delta=B-A;
        const bool AlongX=FMath::Abs(Delta.X)>0;
        const int N=FMath::Max(1,FMath::CeilToInt(FMath::Abs(Delta.Z)/15));
        const double L=Delta.Size2D();
        Deck((A+B)*.5,AlongX?FVector(L,Width,29):FVector(Width,L,29),Iron,Gate,
            AlongX?Delta.Z/Delta.X:0,AlongX?0:Delta.Z/Delta.Y);
        for (int j=0;j<N;++j)
        {
            FVector P=A+Delta*((j+.5)/N);
            Box(P-FVector(0,0,6),AlongX?FVector(L/N,Width,24):FVector(Width,L/N,24),j%4?Slate:Stone,Gate);
        }
    };
    auto Post=[&](EProp Kind,FVector P,const TCHAR* Label){Props.Add({Kind,P,Label});};
    auto Anchor=[&](double X,double Y,double Z,int Gate=0){Anchors.Add({FVector(X,Y,Z),Gate});};
    auto Lamp=[&](double X,double Y,double Z){Place(TEXT("lamp"),{X,Y,Z}); Lamps.Add({X,Y,Z});};
    auto Foe=[&](EKind Kind,FVector P,float HP,float Radius=1300,float Yaw=180){
        FOrraEnemy E; E.Home=E.Pos=E.Seen=E.Aim=E.Origin=P; E.Kind=Kind; E.Radius=Radius; E.HP=E.MaxHP=HP; E.Yaw=Yaw;
        Enemies.Add(E);
    };

    // Keep sightline blockers at the facade, leaving the actual window bays visible.
    // A working street under a collapsed row of attic rooms.
    Box({4100,0,-838},{28000,22200,115},Iron);
    Patio({-2880,0,0},2750,1700,Slate);
    Wall({-4270,0,250},{60,1860,670},Iron);
    for(int Side : {-1,1})
    {
        for(int j=0;j<3;j++)
            Place(j==1?TEXT("ruin"):TEXT("house"),{-3810.+990*j,Side*1260.,0},-90*Side);
        Wall({-2850,Side*876.,330},{2800,60,880},Iron);
        Box({-2870,Side*962.,-372},{2980,254,745},Iron);
        for(int k=0;k<4;k++)
        {
            Box({-3345.+k*530,Side*579.,160},{23,23,320},Iron);
            Box({-3345.+k*530,Side*579.,300},{41,41,39},Copper);
        }
        Patio({-2540,Side*680.,350},1730,320,Oak,0,true);
        Stair({-4060,Side*680.,0},{-3400,Side*680.,350},280);
        Anchor(-2150,Side*680,355);
        Lamp(-3600,Side*420,0);
        Lamp(-1620,Side*465,0);
    }
    // The loft is seen from the first stair. The missing landing can only
    // be reached on the way back, once Nell can reel up to the high ring.
    Patio({-2330,-657,854},1430,454,Oak,0,true);
    Anchor(-1730,-626,857);
    Patio({-2550,-104,935},637,311,Oak,0,true);
    Patio({-2530,620,971},1420,503,Oak,0,true);
    for(int k=0;k<3;k++)
    {
        Box({-3110.+k*476,802,1249},{42,54,555},Oak);
        Box({-3110.+k*476,802,1442},{59,74,57},Copper);
    }
    Box({-2600,654,1510},{1510,458,43},Oak);
    Place(TEXT("coffin"),{-2650,728,972},-37);
    Place(TEXT("sconce"),{-2630,822,1220},-90);
    Place(TEXT("debris"),{-2510,-681,856},65);
    Post(EProp::Letter,{-2430,555,971},TEXT("Unpick the name sewn inside the coat"));
    Foe(EKind::Choir,{-3050,590,971},62,730,-45);
    Place(TEXT("arch"),{-1475,0,0});
    Place(TEXT("stall"),{-2780,-437,0},90);
    Wall({-2780,-435,45},{305,153,90},Oak);
    Deck({-2780,-435,94},{305,153,4},Oak);
    Wall({-2290,350,49},{135,245,98},Oak);
    Deck({-2290,350,100},{135,245,5},Oak);
    Post(EProp::Note,{-3420,160,0},TEXT("A seamstress' note"));
    Post(EProp::Cache,{-1830,-688,350},TEXT("Recover an old locket"));
    Post(EProp::Trap,{-2860,215,0},TEXT("Drop the shop awning"));
    Foe(EKind::Knell,{-1890,62,0},124,1090,170);
    Foe(EKind::Caller,{-2470,35,0},54,1050,85);
    Foe(EKind::Crawler,{-1940,-400,0},38,850,165);
    Foe(EKind::Watch,{-1850,660,350},52,1100,155);

    Patio({0,0,0},3050,2800,Oak,0,true);
    for(int S : {-1,1})
    {
        Place(TEXT("workshop"),{-470,S*1270.,1},-90*S);
        Place(TEXT("workshop"),{597,S*1270.,1},-90*S);
        Wall({0,S*1420.,325},{3050,55,800},Iron);
        Wall({-1510,S*1090.,210},{52,600,700},Iron);
        Wall({1510,S*946.,290},{85,950,700},Iron);
        Box({0,S*1180.,855},{3020,480,70},Oak);
        Lamp(1140,S*982,1);
    }
    for(int k=-2;k<=2;k++) Box({k*620.,0,950},{40,2870,70},Iron);
    for(int k=0;k<17;k++) Wall({1510.,k*54.-432.,420},{50,26,920},Copper,1);
    Foe(EKind::Vale,{382,0,0},300,1150);
    Post(EProp::Note,{751,-665,0},TEXT("Read the dressmaker's order book"));
    Post(EProp::Rest,{-1310,-617,0},TEXT("Rest at the fitting room"));
    Post(EProp::Trap,{71,970,0},TEXT("Release hanging cloth"));
    // Quay, basin, and wading stairs. Submerged valve behind the old arch.
    Deck({4410,0,-685},{5900,6200,85},Iron);
    Patio({1850,0,0},690,920,Stone);
    for(int s:{-1,1})
    {
        for(int i=0;i<4;i++) Box({2730.+i*648,s*982.,-367},{124,122,694},Iron);
        for(int i=0;i<2;i++) Box({5160.+i*670,s*1430.,-268},{92,100,933},Oak);
        Box({4330,s*4420.,-244},{3560,2690,1105},Iron,s>0?3:0);
    }
    Patio({3710,0,0},2140,2120,Slate);
    Stair({2180,0,-4},{2470,0,-195},540);
    Stair({2360,260,-182},{2650,260,0},300);
    Anchor(2880,65,4);
    Anchor(1810,90,4);
    Place(TEXT("arch"),{2530,0,-635},0,1.23);
    Place(TEXT("stall"),{4370,-795,0},90);
    Wall({4370,-810,63},{270,122,126},Oak);
    for(int S : {-1,1})
    {
        Lamp(2980,S*911,0); Lamp(4650,S*916,0);
        Place(TEXT("ruin"),{1750,S*2190.,-340},0);
        Wall({1720,S*2260.,-150},{720,970,1030},Iron);
        Patio({5490,S*1450.,200},870,550,Oak,0,true);
        Anchor(5580,S*1450,203);
        Place(TEXT("arch"),{5450,S*1920.,-490},90);
    }
    Post(EProp::Winch,{3440,-340,1},TEXT("Dispatch the Pall"));
    Post(EProp::Rest,{3100,575,0},TEXT("Rest at Lily Quay"));
    Post(EProp::Valve,{4270,1600,-590},TEXT("Open the submerged irrigation main"));
    Post(EProp::Note,{3980,960,0},TEXT("Read the flower market survey"));
    Post(EProp::Cache,{5570,1500,200},TEXT("Take the railway locket"));
    Foe(EKind::Moth,{3140,-799,10},58,1050,112);
    Foe(EKind::Veil,{4690,2190,-545},77,965,225);
    Foe(EKind::Gutter,{4630,-5030,320},76,1220,188);
    Foe(EKind::Gutter,{5580,-1340,200},105,1180,182);
    Foe(EKind::Warden,{4180,295,0},84,940,127);
    Foe(EKind::Mimic,{4530,-311,0},68,410,165);
    Foe(EKind::Drowned,{3900,1820,-85},52,770);
    Foe(EKind::Drowned,{3100,-1730,-85},55,700);
    Foe(EKind::Shade,{5820,-320,205},54,1350);


    Stair({3380,-1030,0},{3380,-2850,320},530,2);
    Patio({4330,-4440,320},3600,3200,Stone);
    Place(TEXT("garden"),{4330,-4440,320});
    Wall({4920,-2820,460},{2400,48,315},Iron);
    Wall({4330,-6060,460},{3700,48,315},Iron);
    for(int S : {-1,1})
    {
        for(int k=-1;k<=1;k++)
        {
            const FVector P(4400.+k*1180,-4440.+S*993,320);
            Place(TEXT("palm"),P,S*82);
            Wall(P+FVector(0,0,70),{285,270,140},Slate);
        }
        Wall({4330.+S*1820,-4440,450},{60,3250,260},Iron);
    }
    Patio({5650,-4730,898},470,2050,Oak,0,true);
    Anchor(5630,-4240,900); Anchor(3080,-3150,320,2);
    Stair({4610,-5770,320},{5660,-5770,898},410);
    Deck({5630,-5710,897},{520,360,40},Iron);
    Post(EProp::Note,{4060,-3780,320},TEXT("Study the gardener's ledger"));
    Post(EProp::Tank,{5660,-5390,900},TEXT("Divert the gutter into the cistern"));
    Post(EProp::Winch,{2960,-3070,320},TEXT("Dispatch the Pall"));
    Post(EProp::Trap,{3930,-5330,320},TEXT("Vent the steam bed"));
    Lamp(2770,-3550,320); Lamp(5690,-5650,900);
    Foe(EKind::Widow,{4460,-4580,320},325,1250,100);
    Foe(EKind::Crawler,{3130,-4080,320},45,900,70);
    Stair({3490,1040,0},{3490,2990,475},490,3);
    Patio({4410,4640,475},4180,3360,Slate,3);
    Patio({3510,3240,475},1330,600,Stone);
    Post(EProp::Note,{3960,3150,475},TEXT("Read the conditions of carriage"));
    Post(EProp::Winch,{3490,3250,475},TEXT("Call the funeral train"));
    Post(EProp::Rest,{3000,3350,475},TEXT("Rest on the viaduct"));
    Lamp(2980,3210,475);
    Anchor(3550,3190,480,3);
    for(int S : {-1,1})
    {
        double Y=4660.+S*1330;
        Place(TEXT("station"),{5430,Y,475},-90*S);
        Place(TEXT("arch"),{2750,Y,-615});
        Patio({4760,Y,963},2620,370,Oak,0,true);
        Anchor(4300,Y,967); Anchor(5680,Y,967);
        Lamp(4610,Y,963);
        for(int k=-1;k<=1;k++) Box({4650.+k*1070,Y,220},{97,75,1470},Iron);
        for(int j=-1;j<=1;j++)
            Box({4440,4650.+S*245+j*17,492},{4250,16,23},j?Iron:Copper,3);
    }
    for(int k=-12;k<=12;k++) Box({4440.+k*160,4650,482},{68,707,15},Oak,3);
    Foe(EKind::Hearse,{4970,4680,475},435,1410,-150);
    Foe(EKind::Shade,{4960,5820,970},51,970);
    Post(EProp::Trap,{5900,5120,475},TEXT("Throw the points"));
    Patio({7240,4680,475},1510,1400,Slate,5);
    Place(TEXT("arch"),{7270,4600,-600});
    Stair({7290,3990,475},{7290,870,1060},740,5);
    for(int S : {-1,1})
    {
        for(int k=0;k<4;k++)
            Place(k%2?TEXT("ruin"):TEXT("house"),{7300.+S*935,1120.+k*947,50.+(3-k)*159},S>0?180:0);
        Lamp(7300+S*315,3610,546);
        Lamp(7300+S*315,1020,1033);
    }
    Foe(EKind::Choir,{6830,-2400,1080},48,910,90);
    Foe(EKind::Plate,{7950,465,1060},81,1260,141);
    Foe(EKind::Sweep,{7330,3754,813},60,894,90);
    Box({7300,3745,1370},{1920,96,87},Oak);
    Wall({7640,234,1155},{165,183,190},Slate);
    Box({7640,234,1254},{213,213,20},Copper);
    Foe(EKind::Penitent,{7370,2590,740},79,1400,90);
    Foe(EKind::Watch,{7330,3250,615},70,1010,90);
    Foe(EKind::Usher,{7190,1730,899},87,900,60);
    Foe(EKind::Choir,{7130,580,1060},47,950,150);
    Patio({7490,0,1060},2390,1810,Slate);
    Anchor(7390,3940,490,5); Anchor(7040,710,1065,5);
    Stair({4590,330,0},{6830,330,1060},430,5);
    Place(TEXT("arch"),{6280,0,501},0,1.15);
    // Abutments and pier masonry carry the upper city over the flooded district.
    for(int j=-2;j<=2;j++)
    {
        Place(TEXT("arch"),{7730.,j*1330.,-99},0,1.1);
        Box({7680.,j*1330.,-438},{560,1350,710},Iron);
        Place(TEXT("house"),{9100.,j*1330.,-796},180,1.05);
    }
    for(int s:{-1,1})
    {
        Place(TEXT("house"),{6300.,s*1240.,-760},180,1.04);
        Box({6210.,s*555.,-95},{343,305,1220},Slate);
        for(int k=0;k<3;k++) Box({5230.+k*360,s*312.,-319.+k*85},{69,69,1140.+k*164},Iron,5);
    }
    Post(EProp::Rest,{7970,-320,1060},TEXT("Rest at the royal entrance"));
    Post(EProp::Note,{8140,450,1060},TEXT("Read Nell's deposition"));
    Patio({6770,-4270,1090},800,1480,Oak,0,true);
    Anchor(6890,-4210,1091);
    Stair({6890,-3560,1090},{6890,-865,1060},320,5);
    Post(EProp::Cache,{6790,-4520,1090},TEXT("Recover Evelyn's locket"));
    Foe(EKind::Watch,{6820,-3810,1090},54,650,-130);
    Place(TEXT("opera"),{10680,0,1060});
    Patio({10680,0,1060},4000,3600,Oak,0,true);
    for(int S : {-1,1})
    {
        Wall({10680,S*1820.,1260},{4100,65,400},Velvet);
        Wall({8660,S*1110.,1510},{65,1330,960},Velvet);
        Patio({10680,S*1440.,1450},2500,300,Oak,0,true);
        Anchor(10430,S*1440,1453,5);
        Lamp(9050,S*520,1060);
        Lamp(11950,S*1180,1060);
        for(int k=-1;k<=1;k++) Box({10680.+k*1100,S*1440.,1250},{38,38,400},Copper);
    }
    Wall({12690,0,1470},{55,3630,1000},Velvet);
    Wall({8650,0,1600},{90,950,1410},Velvet,6);
    Foe(EKind::Paper,{10530,240,1060},310,1540);
    Foe(EKind::Vesper,{11600,-220,1060},290,1550);
    for(int K=0;K<21;K++)
        Box({12280.,K*104.-1040.,1090},{33,45,50},Copper);
    Place(TEXT("piano"),{11740,487,1061},-151);
    Place(TEXT("shelter"),{11980,-450,1061},164);
    Place(TEXT("plaque"),{3010,-704,0},180);
    Place(TEXT("plaque"),{7560,500,1060},180);
    Place(TEXT("plaque"),{2790,3500,475},20);
    Place(TEXT("coffin"),{-2230,355,103},90);
    for(int s : {-1,1})
    {
        for(int k=0;k<6;k++)
        {
            Place(TEXT("debris"),{-3920.+k*443,s*(438.+62*(k%2)),2},k*82, .68f);
            Place(TEXT("debris"),{-1100.+k*414,s*(976.+68*(k%2)),2},k*37,.83f);
            Place(TEXT("debris"),{2870.+k*558,-4230.+s*1071,324},k*27);
            Place(TEXT("debris"),{2830.+k*558,4740.+s*950,477},k*53);
        }
        for(int k=0;k<3;k++)
        {
            Place(TEXT("sconce"),{-3540.+k*922,s*814.,506},-90*s);
            Place(TEXT("coffin"),{4060.+k*350,4680.+s*840,475},k*8,.94,3);
        }
    }
    for(int S : {-1,1})
        for(int k=0;k<=18;k++)
        {
            const double X=-5020.+1000*k;
            const double Y=S*((X>1800 && X<8700)?6850:3750);
            Place(k%3?TEXT("house"):TEXT("ruin"),{X,Y,-300.+(k*31%9)*98},-90*S,1.11f);
            Box({X,Y,-725},{1001,800,1590},Iron);
            Box({X,Y+S*765,-230},{1050,970,2900.+(k%5)*260},Iron);
        }
    for(int k=-4;k<=4;k++) Place(TEXT("ruin"),{-4900,k*990.,-410});
    for(int k=-6;k<=6;k++) Place(TEXT("house"),{13550,k*990.,310},180);
    #include "OrraFiligree.inl"
}
bool FOrraSim::Water(FVector P) const {return !Yard && In(P.X,1480,7350) && In(P.Y,-3100,3100);}
FVector FOrraSim::RoofCenter() const
{
    if(Pall==1) return {4330,-4440,1900};
    if(Pall==2) return {4410,4640,2020};
    return {3750,0,1450};
}
static bool UnderPall(const FOrraSim& S,FVector P)
{
    const FVector Delta=P-S.RoofCenter();
    return FMath::Abs(Delta.X)<=2020 && FMath::Abs(Delta.Y)<=1550 && Delta.Z<=0;
}
bool FOrraSim::Wet(FVector P) const
{
    if(Yard)return RainStrength()>0 && Clear(P+FVector(0,0,4),P+FVector(0,0,950));
    if(P.X<1540 || P.X>8600) return false;
    if(P.Y>3040 && Irrigated()) return true;
    return !UnderPall(*this,P);
}

// The two weather fronts are phase locked to the watch. All harmonics
// repeat after 360 seconds, including when the clock rolls back to eleven.
float FOrraSim::RainStrength() const
{
    if(Yard)return OrraFanlight::Enabled()?OrraFanlight::Rain():0.f;
    const float T=FMath::DegreesToRadians(Night);
    const float Front=FMath::SmoothStep(-.37f,.58f,-FMath::Sin(2*T));
    return .16f+.735f*Front+.064f*FMath::Sin(7*T)+.031f*FMath::Cos(19*T);
}

float FOrraSim::Sleet(FVector P) const
{
    // The station sprinklers make the floor wet under the Pall. Ice still
    // strikes the roof above, so its cold rattling stops at the eaves.
    if(P.X<1540 || P.X>8600 || P.Z<45 || UnderPall(*this,P))return 0;
    const float T=FMath::DegreesToRadians(Night);
    const float Cold=FMath::SmoothStep(.06f,.82f,-FMath::Sin(2*T));
    const float North=FMath::SmoothStep(1250.f,3780.f,float(P.Y));
    const float FreezeLine=352-224*North+58*FMath::Sin(float(P.X*.00124+P.Y*.00061)-T*4);
    const float Height=FMath::SmoothStep(FreezeLine,FreezeLine+329,float(P.Z));
    const float Gust=.89f+.105f*FMath::Cos(float((P.X-3450)*.0023+(P.Y-4260)*.00085)-8*T);
    return Height*Cold*Gust;
}

float FOrraSim::FogBank(FVector P) const
{
    if(P.Z<-145 || P.Z>720 || P.X<990 || P.X>8120 || FMath::Abs(P.Y)>4040)return 0;
    // A drifting bank forms above the water as the cloudburst passes.
    // The Pall blocks precipitation, but vapour can drift under its edge.
    const float T=FMath::DegreesToRadians(Night-205);
    const float X=float(P.X), Y=float(P.Y), Z=float(P.Z);
    const float Basin=FMath::SmoothStep(990.f,2640.f,X)*(1-FMath::SmoothStep(6310.f,8120.f,X))
        *(1-FMath::SmoothStep(2090.f,4040.f,FMath::Abs(Y)));
    const float Crest=3970+1710*FMath::Sin(3*T)+490*FMath::Sin(5*T+.0011f*Y);
    const float Drift=1-FMath::SmoothStep(650.f,2960.f,FMath::Abs(X-Crest));
    const float Dew=FMath::SmoothStep(-.18f,.85f,FMath::Cos(2*T));
    const float Top=185+367*Dew+64*FMath::Sin(.0027f*X+.0017f*Y-7*T);
    const float Rise=FMath::SmoothStep(-145.f,-76.f,Z)*(1-FMath::SmoothStep(90.f,Top,Z));
    return Basin*Rise*(.07f+.91f*Dew)*(.35f+.65f*Drift);
}

FVector FOrraSim::Breeze(FVector P) const
{
    if(Yard)
    {
        if(!OrraFanlight::Enabled() || OrraFanlight::Wind()<=0)return FVector::ZeroVector;
        const double Wave=Time*1.55+P.X*.003+P.Y*.002;
        const double Strength=OrraFanlight::Wind()*(109.+31.*FMath::Sin(Wave)+9.*FMath::Cos(1.7*Wave));
        return FVector(.91,-.41+.16*FMath::Cos(Wave*.61),.065*FMath::Sin(Wave*1.8))*Strength;
    }
    const float T=FMath::DegreesToRadians(Night);
    const float Wave=float(P.X*.00134+P.Y*.00071);
    const float Yaw=-27+35*FMath::Sin(3*T)+19*FMath::Sin(Wave-11*T);
    const float Gust=1+.19f*FMath::Cos(Wave-15*T)+.1f*FMath::Sin(37*T-Wave*1.6f);
    const float Lift=1+.49f*FMath::SmoothStep(175.f,1020.f,float(P.Z));
    const float Air=FMath::SmoothStep(-132.f,-60.f,float(P.Z));
    const float Cover=UnderPall(*this,P) ? .22f : Wet(P) ? 1.f : .12f;
    return Forward(Yaw)*((54+184*RainStrength())*Gust*Lift*Cover*Air);
}

float FOrraSim::SoundCarry(FVector Source,FVector Listener) const
{
    // At either end, falling water masks a step. Hard pellets on the
    // station canopy and bare iron are especially loud. Masonry is handled
    // separately by Clear, so an open long-range call still needs a path.
    if(!Wet(Source) && !Wet(Listener)) return 1.f;
    const float Ice=FMath::Max(Sleet(Source),Sleet(Listener));
    return .785f-.355f*RainStrength()-.13f*Ice;
}
float FOrraSim::Exposure(FVector P) const
{
    if(ShadowTaken())return .22f;
    if(P.X>8580) return 1.f;
    for(const FVector& A:Lamps) if(FVector::DistSquared(P,A)<400*400) return .95f;
    return Wet(P)?.71f-.21f*RainStrength():.3f;
}
FString FOrraSim::District(FVector P) const
{
    if(P.X< -1510) return P.Z>755 ? TEXT("Vale & Daughters") : TEXT("Bell Street");
    if(P.X<1520) return TEXT("The Cutting Room");
    if(P.X>=8650) return TEXT("Royal Opera");
    if(P.X>6420) return TEXT("Upper Viaduct");
    if(P.Y< -2800) return TEXT("Winter Gardens");
    if(P.Y>2880) return TEXT("Necropolis Station");
    if(P.Z< -175) return TEXT("Old Flower Market");
    return TEXT("Lily Quay");
}

FString FOrraSim::ClockFace() const
{
    const int Minutes=int(Night/3);
    const FVector P=Nell.Pos;
    const TCHAR* Sky=Nell.Swimming && P.Z<-230 ? TEXT("Submerged") :
        Sleet(P)>.42f ? TEXT("Sleet") : FogBank(P+FVector(0,0,90))>.52f ? TEXT("Fog") :
        RainStrength()>.6f ? TEXT("Downpour") : RainStrength()>.32f ? TEXT("Rain") : TEXT("Drizzle");
    return FString::Printf(TEXT("%02d:%02d   /   %s"),Minutes<60?23:0,Minutes%60,Sky);
}
bool FOrraSim::Manifest(const FOrraEnemy& E) const
{
    switch(E.Kind)
    {
        case EKind::Moth: return !Wet(E.Home);
        case EKind::Knell: return Watch()==2;
        case EKind::Gutter: return Storm() && Wet(E.Home);
        default: return true;
    }
}
bool FOrraSim::ShadowTaken() const
{
    for(const auto& E:Enemies)
        if(E.Kind==EKind::Moth && E.HP>0 && E.Active && E.Alert &&
           E.Shape==EShape::Disc && (E.State==EAct::Wind || E.State==EAct::Swing))return true;
    return false;
}
