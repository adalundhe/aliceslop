#include "OrraFanlight.h"

// The four elevations share the original stone collision hulls. Each bay
// is drawn in its own wall plane. Positive recess goes into the masonry.
namespace OrraYardGallery
{
static void Build(FOrraSim& Yard)
{
    const FLinearColor Ash(.26f,.285f,.31f), Pale(.43f,.412f,.375f), Shade(.107f,.122f,.158f);
    const FLinearColor Black(.045f,.049f,.061f), Bronze(.59f,.27f,.075f), Copper(.092f,.228f,.202f);
    const FLinearColor Masonry[]={{.203f,.142f,.135f},{.154f,.181f,.208f},
        {.17f,.137f,.161f},{.146f,.179f,.183f}};
    // Lit rooms form small groups along each wing. Each mask is read
    // from the negative end of its world axis, irrespective of facing.
    constexpr int Bays[]={8,7,7,6};
    constexpr int Lamps[]={0x52,0x29,0x34,0x2a};
    const bool Fanlight=OrraFanlight::Enabled();
    // The two lit practice windows face the ring and the high eastern deck.
    // The west arcade has a dark central bay and two occupied rooms beside it.
    constexpr int Occupied[]={0x52,0x24,0x14,0x02};
    // Retain the original wall indices used by the traversal probe.
    for(int Wing:{0,2,1,3})
    {
        const bool LongWall=Wing<2;
        const double Sign=(Wing%2)?1.:-1.;
        const FVector Mid=LongWall?FVector(650,Sign*1720,420):FVector(670+Sign*1770,0,420);
        const FVector Size=LongWall?FVector(3580,40,840):FVector(80,3400,840);
        Yard.Walls.Add({FBox(Mid-Size*.5,Mid+Size*.5),0,EOrraBody::Stone});
        Yard.Decks.Add({Mid+FVector(0,0,420),Size});
        const FVector Axis=LongWall?FVector(1,0,0):FVector(0,1,0);
        const FVector Out=LongWall?FVector(0,Sign,0):FVector(Sign,0,0);
        const double Depth=LongWall?40.:80.;
        const FVector Origin=Mid-Out*(Depth*.5)-FVector(0,0,420);
        // Restrict ornament to the visible inner rectangle. The original
        // horizontal walls extend behind both corner returns.
        const double Width=LongWall?3460.:3400.;
        const double Centre=LongWall?20.:0.;
        const double Pitch=Width/Bays[Wing];
        auto Cut=[&](double U,double Z,double W,double H,double Recess,double Thick,
                     FLinearColor Tint,uint8 Finish=5,double Angle=0.,bool Pane=false)
        {
            const FVector Pos=Origin+Axis*U+Out*(Recess+.5*Thick)+FVector(0,0,Z);
            Yard.Set.Add({Pane?TEXT("yardpane"):TEXT("box"),Pos,FVector(W,Thick,H),
                FRotator(Angle,LongWall?0.:90.,0.),Tint,0,Finish});
        };
        auto Rail=[&](double U,double Z,double DU,double DZ,double Gauge,double Recess,FLinearColor Tint)
        {
            Cut(U,Z,FMath::Sqrt(DU*DU+DZ*DZ),Gauge,Recess,3.5,Tint,8,
                FMath::RadiansToDegrees(FMath::Atan2(DZ,DU)));
        };
        auto Ring=[&](double U,double Z,double R,double Gauge,double Recess,
                      FLinearColor Tint,int Parts,bool Full)
        {
            const double Angle=(Full?2.:1.)*UE_DOUBLE_PI/Parts;
            const double Length=2.*R*FMath::Tan(.5*Angle);
            for(int I=0;I<Parts;++I)
            {
                const double A=(I+.5)*Angle;
                const bool Stone=Gauge>9.;
                const bool Key=Stone && I==Parts/2;
                Cut(U+R*FMath::Cos(A),Z+R*FMath::Sin(A),Length+(Stone?-1.4:.45),
                    Gauge+(Key?11.:0.),Recess-(Key?3.:0.),Stone?20.:4.,
                    Key?Pale:Stone && I%3==1?Ash:Tint,Stone?5:8,FMath::RadiansToDegrees(A)-90.);
            }
        };
        // Deep shadow courses, copper sill and a dentilled cornice.
        Cut(0,420,LongWall?3580.:3400.,840,28.,Depth-28.,Masonry[Wing],4);
        Cut(Centre,44,Width,88,8,23,Shade);
        Cut(Centre,17,Width,34,1,13,Ash);
        Cut(Centre,90,Width,13,4,25,Pale);
        Cut(Centre,105,Width,9,11,19,Copper,8);
        Cut(Centre,700,Width,28,12,18,Ash);
        Cut(Centre,714,Width,5,8,10,Bronze,8);
        Cut(Centre,771,Width,30,10,19,Shade);
        Cut(Centre,799,Width,29,5,24,Pale);
        Cut(Centre,815,Width,9,3,9,Copper,8);
        Cut(0,829,LongWall?3580.:3400.,22,0,Depth,Shade);
        for(int I=0;I<=Bays[Wing];++I)
        {
            // Buttresses are flush at their widest point. A player walking
            // beside one never encounters an invisible collision step.
            const bool Edge=I==0 || I==Bays[Wing];
            const double U=Centre+I*Pitch-Width*.5+(Edge?(I?-38.:38.):0.);
            Cut(U,407,58,646,7,23,Ash);
            Cut(U,398,36,528,4,9,Shade);
            for(int Side:{-1,1})Cut(U+Side*12.,398,7,524,2,7,Pale);
            Cut(U,105,72,51,.5,16,Ash);
            Cut(U,137,67,14,1,14,Pale);
            Cut(U,657,66,11,1,12,Copper,8);
            Cut(U,676,72,26,.7,12,Pale);
            Cut(U,694,76,12,.2,20,Ash);
            Cut(U,724,48,48,3,14,Copper,8,45);
            Cut(U,724,21,21,1,6,Bronze,8,45);
            if(I==Bays[Wing])break;
            const double X=Centre+(I+.5)*Pitch-Width*.5;
            const int Pattern=(I*3+Wing*5)%7;
            const bool CentreBay=FMath::Abs(X-Centre)<Pitch*.6;
            const double R=(Wing==3?119.:Wing==0?88.:99.)+(CentreBay?11.:0.);
            const double Sill=Wing==1?191.:Wing==2?162.:148.;
            const double Spring=Wing==0?456.:Wing==1?494.:468.;
            const bool Warm=((Fanlight?Occupied[Wing]:Lamps[Wing])&(1<<I))!=0;
            const bool Dusk=!Warm && Pattern%3==0;
            FLinearColor Pane=Warm?FLinearColor(1,.487f,.164f,.235f+.019f*Pattern):
                Dusk?FLinearColor(.76f,.29f,.105f,.075f):FLinearColor(.055f,.112f,.16f,.023f);
            if(Fanlight)
            {
                if(Warm)Pane=FLinearColor(1,.41f+.018f*Pattern,.161f+.012f*Pattern,.20f+.013f*Pattern);
                else if(Wing==2 && (I==1 || I==3))Pane=FLinearColor(.121f,.162f,.215f,.021f);
                else if(!Dusk)Pane=FLinearColor(.156f,.24f,.37f,.026f+.004f*Pattern);
            }
            const double H=Spring-Sill;
            const double Z=Sill+.5*H;
            Cut(X,Z,2*R+24,H,19,11,Black,8);
            // Three separately tinted lights, bent lead lines and a fan
            // above the transom. The arch stones cover the stepped pane edge.
            const int Lights=Wing==3 || CentreBay?5:3;
            const double Cell=2*R/Lights;
            for(int J=0;J<Lights;++J)
            {
                const double PaneX=X-R+(J+.5)*Cell;
                FLinearColor Glass=Pane;
                Glass.A*=J==Lights/2?1.15f:((Pattern+J)%4==0?.52f:.81f);
                if(Fanlight && Warm)
                {
                    // Four courses of cast glass. Shelf shadows sit below the
                    // transom and a partly drawn blind cuts one outside light.
                    const int Blind=(Pattern%2)?0:Lights-1;
                    constexpr float Transmission[]={.49f,.94f,.81f,.63f};
                    for(int Row=0;Row<4;++Row)
                    {
                        FLinearColor Tile=Glass;
                        Tile.A*=Transmission[Row]*(J==Blind && Row<2?.25f:1.f);
                        Cut(PaneX,Sill+H*(Row+.5)/4.,Cell,H*.25,17,3,Tile,8,0.,true);
                    }
                }
                else Cut(PaneX,Z,Cell,H,17,3,Glass,8,0.,true);
                if(J)Cut(PaneX-Cell*.5,Z,5,H,11,9,Black,8);
                if(Warm || CentreBay)
                {
                    const double Rise=FMath::Min(48.,Cell*.92);
                    for(int Side:{-1,1})
                        Rail(PaneX+Cell*.25*Side,Sill+62.,Cell*.5,Rise*Side,3.3,13,Bronze);
                }
            }
            for(int J=0;J<10;++J)
            {
                const double V=J*R*.1;
                FLinearColor Crown=Pane;
                if(Fanlight && Warm)Crown.A*=.54f;
                Cut(X,Spring+V+R*.05,2*FMath::Sqrt(R*R-V*V),R*.1,17,12,Crown,8,0.,true);
            }
            for(int Side:{-1,1})
            {
                const double Post=X+Side*(R+12.);
                Cut(Post,Z,27,H,9,21,Ash);
                Cut(Post-Side*13.,Z,7,H,5.5,13,Copper,8);
                Cut(Post,Spring-9,42,18,4,25,Pale);
                Cut(Post,Sill+12,34,24,6,20,Pale);
                Cut(Post,Sill-33,24,37,8,22,Ash);
            }
            Cut(X,Sill-5,2*R+87,18,2,28,Pale);
            Cut(X,Sill+7,2*R+72,6,3,12,Bronze,8);
            Cut(X,Spring,2*R,11,7,15,Black,8);
            for(int J=1;J<=3;++J)Cut(X,Sill+H*J/4,2*R,4,9,10,Black,8);
            Ring(X,Spring,R+12.,29.,8.,Pale,15,false);
            Ring(X,Spring,R-3.,7.,5.,Copper,16,false);
            for(int J=1;J<6;++J)
            {
                const double A=J*UE_DOUBLE_PI/6.;
                const double DX=R*FMath::Cos(A),DZ=R*FMath::Sin(A);
                Rail(X+DX*.5,Spring+DZ*.5,DX,DZ,4,11,Black);
            }
            Ring(X,Spring,R*.34,5,6,Bronze,9,false);
            Cut(X,Spring,16,16,4,9,Bronze,8,45);
            if(Fanlight)
            {
                // Worn limestone returns stand proud of the brick, still
                // behind the collision plane. Vary joints across adjacent bays.
                const double ReturnWidth=Pitch*.5-R-61.;
                const int Courses=Wing==2 || Wing==1?7:4;
                const double Rise=(Spring-110.)/Courses;
                for(int Side:{-1,1})
                {
                    const double Face=X+Side*(R+28.+ReturnWidth*.5);
                    for(int Row=0;Row<Courses;++Row)
                    {
                        const int Wear=(Row*3+I*5+Side+Wing+1)%7;
                        const float Grey=.155f+.011f*Wear;
                        Cut(Face,110.+Rise*(Row+.5),ReturnWidth,Rise-1.6,
                            20.+Wear*.52,9,{Grey*.93f,Grey,Grey*1.09f});
                    }
                }
                // A recessed reading lamp at the edge of the west portrait
                // and in the occupied bays. The little hood, bail and grille
                // silhouette against the glass without adding local lights.
                const bool ReadingRoom=Wing==2 && I==1;
                if(ReadingRoom || Warm)
                {
                    const double Hand=ReadingRoom || Pattern%2?1.:-1.;
                    const double Wick=X+Hand*(R-Cell*.5);
                    const double Base=Sill+10.;
                    const FLinearColor Glow(1.f,.482f,.164f,ReadingRoom?.17f:.39f);
                    Cut(Wick,Base+2,31,5,2,14,Black,8);
                    Cut(Wick,Base+18,19,27,6,7,Glow,8,0.,true);
                    Cut(Wick,Base+17,7,18,5,2,{1.f,.716f,.327f,Glow.A*1.54f},8,0.,true);
                    for(int Side:{-1,1})
                    {
                        Cut(Wick+Side*10.,Base+18,2.4,29,3,8,Black,8);
                        Rail(Wick+Side*6.,Base+38,13,-12.*Side,4,3,Black);
                    }
                    Cut(Wick,Base+31,29,3,2,13,Bronze,8);
                    Cut(Wick,Base+45,6,4,3,9,Copper,8);
                    Ring(Wick,Base+51,5,1.8,5,Black,8,true);
                }
            }
            if(CentreBay || Pattern%3==1)
            {
                const double Jewel=Spring+R+62;
                Ring(X,Jewel,22.,6.,13.,Bronze,12,true);
                Cut(X,Jewel,22,22,11,18,Copper,8,45);
            }
            for(int J=0;J<8;++J)
                Cut(X+Pitch*((J+.5)/8.-.5),777,22,28,6,9,Ash);
        }
        if(Fanlight && Wing==2)
        {
            // The two narrow returns either side of the west pier carry a
            // winding wheel and a tailor's rack. All fittings sit in the
            // existing reveal, clear of both the glass and the walk.
            const FLinearColor Oak(.217f,.102f,.052f), Iron(.091f,.096f,.113f);
            const double Pier=-Pitch*.5, Wheel=Pier-74., Rack=Pier+68.;
            Cut(Wheel,176,70,135,16,6,Oak,2);
            for(int Side:{-1,1})
            {
                Cut(Wheel+Side*32.,176,4,135,12,5,Iron,8);
                Rail(Wheel+Side*18.,163,Side*18.,60,2.4,6,Black);
            }
            Ring(Wheel,193,27,4,7,Copper,18,true);
            Ring(Wheel,133,9,3,7,Bronze,10,true);
            for(int Spoke=0;Spoke<3;++Spoke)
                Cut(Wheel,193,53,3,8,4,Iron,8,Spoke*60.+14.);
            Cut(Wheel,193,12,12,4,10,Bronze,8,14);
            Cut(Wheel,133,7,7,4,10,Iron,8,45);
            Rail(Wheel+8,196,16,6,3.5,2,Iron);
            Cut(Wheel+16,199,5,5,.5,6,Bronze,8,20);

            // A hanging square, two brushes and three different spools.
            Cut(Rack,200,65,10,11,10,Oak,2);
            for(double Hook:{-19.,4.,20.})Cut(Rack+Hook,200,4,4,2,14,Bronze,8,45);
            Cut(Rack-19,172,4,56,7,5,Ash,8);
            Cut(Rack-13,146,21,6,6,6,Iron,8);
            for(int Brush=0;Brush<2;++Brush)
            {
                const double Stem=Rack+4.+16*Brush, End=174.-10*Brush;
                Cut(Stem,(200.+End)*.5,4,200.-End,8,5,Oak,2);
                Cut(Stem,End,9,6,7,7,Copper,8);
                Cut(Stem,End-8,9,11,8,5,Pale,2);
            }
            Cut(Rack,112,65,6,2,20,Oak,2);
            const FLinearColor Thread[]={{.28f,.037f,.034f},Pale,Copper};
            for(int Bobbin=0;Bobbin<3;++Bobbin)
            {
                const double Pin=Rack+18.*(Bobbin-1), Length=11.+4*Bobbin;
                Cut(Pin,117.+Length*.5,11,Length,6,12,Thread[Bobbin],6);
                for(double End:{116.,118.+Length})Cut(Pin,End,15,2,4,15,Oak,2);
            }

            // Shallow surface relief between the metre marks, outside the
            // starting lanes. The deck stays continuous under the drain.
            auto Inlay=[&](double Along,double Across,double W,double H,double Top,
                           double Angle,FLinearColor Tint,uint8 Finish=8)
            {
                Yard.Set.Add({TEXT("box"),{Along,Across,Top*.5},{W,H,Top},
                    FRotator(0,Angle,0),Tint,0,Finish});
            };
            for(double Drain:{-550.,-350.})
            {
                Inlay(Drain,-875,79,31,.16,0,Shade,5);
                Inlay(Drain,-875,70,23,.23,0,Black);
                for(int Rib=-4;Rib<=4;++Rib)
                    Inlay(Drain+Rib*7.6,-875,3,23,.32,0,Iron);
                for(int Side:{-1,1})
                    Inlay(Drain,-875+Side*12.,73,2.5,.34,0,Side>0?Copper:Iron);
                Inlay(Drain+24,-859,21,1.7,.19,-4,Ash,5);
            }
            // Dry leaves collected beside the grates, well below boot tread.
            const FLinearColor Ochre(.31f,.146f,.036f), Umber(.139f,.063f,.021f);
            for(FVector Leaf:{FVector(-527,-846,21),FVector(-506,-855,117),
                              FVector(-382,-850,-17),FVector(-378,-862,49)})
            {
                Inlay(Leaf.X,Leaf.Y,11,3,.39,Leaf.Z,Ochre,2);
                Inlay(Leaf.X,Leaf.Y,6,5,.43,Leaf.Z+16,Umber,2);
            }
        }
    }
}
}
