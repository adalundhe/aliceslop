#pragma once
#include "CoreMinimal.h"
#include <type_traits>
#include "OrraFabricAir.h"
#include "OrraMoisture.h"
#include "OrraNightDrape.h"

// Coupled local-space displacements over the sculpted folds. Column 0
// and 15 join on skirts. Hair has free edges at either temple.
struct FOrraDrape
{
    static constexpr int Width=16, Depth=6, Count=Width*Depth;
    // The head uses the first two skirt layer slots for stray fibres and
    // the short locks in front of the ears. See Art/nell_surfaces.py.
    enum : uint8 { Main=0, Panel=1, Fringe=1, Lining=2, Temple=2, Ribbon=3, Chain=4, Bow=5, Layers=6 };
    struct FNode { FVector D{0,0,0}, V{0,0,0}; };
    struct FSample
    {
        uint8 Left=0, Right=0, Layer=Main;
        float U=0, V=0, Freedom=1, CheekSide=0;
        uint16 Shaft=0,Satellite=0;
        uint8 Share=0,Release=0;
    };
    FNode Nodes[Count];
    FNode Slip[Layers-1][Count];
    // Six samples at equal distances along each lock, in millimetres
    // relative to the tie. A station stores the fitted cast centre then
    // the same station settled in still air. Art/nell_lock_guides.extract,
    // Night-Turn 129..133, before the turn, converted to game axes. The
    // underlayer and wave share a lane (36:64). Ear, cheek and crossing
    // locks have separate left/right pairs after the sixteen long lanes.
    static constexpr int EarLane=Width, CheekLane=EarLane+2, KnotLane=CheekLane+2, Guides=KnotLane+2;
    static constexpr int HairCount=Guides*Depth;
    static FVector HairRest(int I,bool Settled)
    {
        static constexpr int16 Path[Guides][Depth*6]={
            {70,-102,6,70,-102,6,35,-101,-80,41,-100,-83,-20,-116,-143,13,-99,-177,-51,-83,-214,12,-90,-266,-91,-40,-279,3,-70,-357,-141,7,-337,-20,-42,-440},
            {55,-89,5,55,-89,5,17,-87,-81,33,-92,-88,-36,-105,-153,14,-97,-185,-53,-69,-231,13,-83,-277,-92,-19,-295,3,-57,-368,-140,22,-356,-25,-25,-451},
            {39,-77,2,39,-77,2,5,-64,-84,21,-74,-89,-38,-84,-159,4,-80,-184,-63,-54,-241,1,-72,-275,-94,-1,-310,-6,-48,-363,-128,42,-375,-30,-13,-444},
            {28,-64,0,28,-64,0,-4,-52,-88,17,-65,-95,-45,-67,-169,2,-73,-190,-67,-31,-249,-2,-63,-281,-95,17,-324,-2,-44,-374,-137,66,-386,-15,-13,-460},
            {17,-49,3,17,-49,3,-10,-33,-84,4,-41,-89,-38,-28,-170,-10,-32,-183,-76,11,-243,-20,-19,-275,-106,41,-325,-27,-8,-367,-139,90,-393,-28,11,-457},
            {9,-34,0,9,-34,0,-20,-17,-85,-1,-26,-92,-46,-19,-172,-11,-23,-184,-75,23,-248,-16,-8,-274,-107,66,-324,-19,7,-364,-140,109,-394,-22,27,-452},
            {5,-22,6,5,-22,6,-20,-5,-79,-9,-11,-84,-39,-4,-167,-24,-2,-174,-83,35,-233,-47,11,-262,-116,78,-303,-62,28,-348,-123,126,-372,-58,59,-431},
            {6,-11,8,6,-11,8,-31,7,-79,-4,4,-88,-61,16,-168,-15,20,-185,-77,64,-243,-14,45,-278,-114,104,-318,-19,70,-371,-159,148,-383,-32,97,-460},
            {3,8,4,3,8,4,-34,29,-88,-6,23,-98,-62,52,-183,-13,40,-200,-79,107,-261,-7,69,-297,-116,130,-350,-3,82,-398,-177,177,-406,-7,97,-499},
            {10,20,8,10,20,8,-33,46,-81,1,36,-94,-73,61,-173,-10,54,-197,-74,113,-254,8,81,-293,-113,154,-334,10,103,-392,-175,193,-406,-11,123,-488},
            {10,36,3,10,36,3,-26,70,-85,3,61,-96,-62,84,-177,-4,82,-197,-81,135,-255,4,109,-293,-115,176,-337,3,140,-388,-168,215,-405,-18,165,-479},
            {20,47,6,20,47,6,-12,78,-78,6,67,-87,-46,80,-165,-7,78,-182,-79,122,-231,-20,95,-272,-110,181,-297,-31,123,-359,-130,222,-369,-44,156,-445},
            {27,65,2,27,65,2,-3,97,-76,17,83,-86,-38,103,-155,9,93,-176,-71,148,-222,1,115,-262,-103,202,-286,-5,142,-346,-132,241,-349,-10,159,-434},
            {40,76,5,40,76,5,13,106,-76,27,94,-83,-28,120,-155,11,108,-174,-68,165,-218,-10,131,-260,-107,216,-281,-30,158,-342,-123,253,-358,-37,181,-428},
            {49,86,1,49,86,1,19,116,-77,35,107,-85,-33,132,-142,17,127,-175,-70,181,-203,9,150,-262,-100,232,-269,5,170,-348,-125,269,-340,-6,194,-431},
            {67,102,3,67,102,3,41,135,-75,54,124,-82,-11,157,-135,35,142,-169,-58,200,-191,18,159,-255,-93,240,-259,13,174,-339,-133,285,-314,9,193,-425},
            {110,-89,-1,110,-89,-1,87,-95,-65,79,-96,-61,59,-99,-125,40,-100,-119,10,-108,-172,21,-91,-184,-23,-102,-230,15,-79,-250,-55,-114,-277,16,-68,-318},
            {110,89,-1,110,89,-1,86,109,-64,92,112,-65,54,138,-118,65,140,-125,5,167,-159,45,151,-191,-32,186,-214,37,154,-260,-66,219,-258,36,161,-329},
            {198,-69,26,198,-69,26,191,-75,0,199,-70,-2,188,-78,-27,200,-72,-30,195,-73,-54,204,-72,-59,202,-79,-79,210,-73,-87,185,-84,-99,209,-74,-114},
            {198,69,26,198,69,26,189,78,-4,199,74,-7,188,77,-37,202,76,-40,196,73,-69,209,77,-73,203,77,-102,218,81,-106,187,84,-127,219,86,-138},
            {-45,18,-24,-45,18,-24,-48,25,-38,-45,23,-40,-49,27,-55,-45,28,-57,-46,29,-71,-44,30,-74,-43,28,-87,-42,30,-90,-40,27,-104,-40,30,-107},
            {-41,-14,-22,-41,-14,-22,-47,-15,-38,-43,-13,-40,-47,-13,-56,-44,-13,-59,-45,-8,-72,-43,-10,-76,-42,-2,-89,-41,-5,-93,-39,4,-105,-40,0,-110},
        };
        const int16* P=Path[I%Guides]+6*(I/Guides)+(Settled?3:0);
        return FVector(P[0],P[1],P[2])*.1;
    }
    // Find the station by projecting onto a guide in the actual bind
    // geometry. The short lengths in front of an ear and the loose ends
    // of the knot were authored in the same motion lanes as long locks.
    static void BindHair(FSample& Sample,const FVector& P,int Lane)
    {
        const FVector X=P-FVector(-13.8,0,155.);
        auto Project=[&](int G,uint16& Packed)
        {
            FVector A=HairRest(G,false);
            double Best=1.e10;
            for(int I=G;I+Guides<HairCount;I+=Guides)
            {
                const FVector B=HairRest(I+Guides,false), D=B-A;
                const double T=FMath::Clamp(((X-A)|D)/D.SizeSquared(),0.,1.);
                const double Error=(X-A-D*T).SizeSquared();
                if(Error<Best)
                {
                    Best=Error;
                    Packed=uint16((I<<9)+FMath::RoundToInt(511.*T));
                }
                A=B;
            }
            return FMath::Sqrt(Best);
        };
        const double MainError=Project(Lane,Sample.Shaft);
        if(Lane==0 || Lane==Width-1 || Lane==7 || Lane==8)
        {
            const int Other=Lane==7 || Lane==8 ? KnotLane+Lane-7 :
                (P.X>1.?CheekLane:EarLane)+(Lane==0?0:1);
            const double SideError=Project(Other,Sample.Satellite);
            // Blend smoothly through the small region where the ear
            // layers and long hair touch, including split normal seams.
            const double Ratio=FMath::SmoothStep(-1.5,1.5,MainError-SideError);
            Sample.Share=uint8(FMath::RoundToInt(255.*Ratio));
        }
        // Match the actual vertex bin cut-off in FOrraFlex. Free a lock
        // progressively below its attachment, without pulling on the scalp.
        Sample.Release=uint8(FMath::RoundToInt(255.*FMath::SmoothStep(.9,3.1,157.-P.Z)));
    }
    struct FHairFrame
    {
        FQuat Basis=FQuat::Identity,Chest=FQuat::Identity;
        FVector Root=FVector::ZeroVector,Collar=FVector::ZeroVector;
        FNode World[HairCount],Fly[HairCount];
        FVector Shift[2][HairCount];
        FQuat Turn[2][HairCount];
        FVector Tip=FVector::ZeroVector,Knot=FVector::ZeroVector,TempleTip=FVector::ZeroVector;
        double MaxStretch=0,PeakSpeed=0;
        int32 Contacts=0;
        bool Ready=false;
    };
    template<typename T>
    static T HairSample(const FSample& W,const T* Values,const T& Pin)
    {
        auto Mix=[](const T& A,const T& B,double Alpha)
        {
            if constexpr (std::is_same_v<T,FQuat>)return FQuat::FastLerp(A,B,Alpha);
            else return FMath::Lerp(A,B,Alpha);
        };
        auto Along=[&](uint16 Packed)
        {
            const int I=Packed>>9;
            return Mix(Values[I],Values[I+Guides],(Packed&511)/511.);
        };
        T Value=Along(W.Shaft);
        if(W.Share)Value=Mix(Value,Along(W.Satellite),W.Share/255.);
        return W.Release==255?Value:Mix(Pin,Value,W.Release/255.);
    }
    TUniquePtr<FHairFrame> HairFrame;
    TUniquePtr<FOrraNightDrape> Night;
    bool InitNight()
    {
        if(Night)return true;
        auto Runtime=MakeUnique<FOrraNightDrape>();
        if(!Runtime->Load())
        {
            UE_LOG(LogTemp,Warning,TEXT("Missing or invalid Orra/nell_drape.orra; using fallback groom."));
            return false;
        }
        Night=MoveTemp(Runtime);
        return true;
    }
    mutable uint8 ActiveLayers=0;
    bool Locks=false;
    double Scale=1;
    void Reset()
    {
        // A camera cut invalidates velocity, not the existing bind table.
        for(auto& J:Nodes)J=FNode{};
        for(auto& Bank:Slip)for(auto& J:Bank)J=FNode{};
        HairFrame.Reset();
        if(Night)Night->Ready=false;
    }
    FSample Bind(const FVector& P,uint8 Motion=0) const
    {
        if(Motion==1)return {}; // scalp and comb
        // Rest coordinates keep adjacent material seams on the same guides.
        double DepthAlong=Locks?(154-P.Z)/39.:(1.-P.Z/(100*Scale))/.66;
        double Across;
        uint8 Layer=Main;
        float Freedom=1, CheekSide=0;
        if(Locks)
        {
            // Blender's rightmost lane is 0. Export reflects Y, so this
            // lane belongs to column 15 in the character's local frame.
            if(Motion>=15 && Motion<=46)
            {
                if(Motion>=31)Layer=Fringe;
                Across=Width-1-(Motion-15)%Width;
                DepthAlong=(155.-P.Z)/45.;
                // The short waves forward of the ear pivot on the other
                // side of the skull axis from the long hair at the nape.
                const double Cheek=FMath::SmoothStep(-.6,3.3,P.X);
                DepthAlong=FMath::Lerp(DepthAlong,(159.-P.Z)/15.,Cheek);
                CheekSide=float(P.Y<0?-Cheek:Cheek);
                if(Cheek>0)ActiveLayers|=uint8(1u<<Temple);
            }
            else Across=FMath::Clamp((P.Y+15.+.15*(149.-P.Z))/32.,0.,1.)*(Width-1);
        }
        else
        {
            const double Angle=FMath::Atan2(P.Y,P.X+7*Scale);
            Across=(.5+Angle/UE_TWO_PI)*Width;
            if(Motion>=3 && Motion<=7)Layer=Motion-2;
            if(Layer==Chain)
            {
                // The hip chain has two mounts. The unsupported middle
                // should swing farther than the links next to either stud.
                // Stud centres at .64 and 1.54 radians in the skirt frame.
                Freedom=float(FMath::SmoothStep(.73,1.05,Angle)*(1-FMath::SmoothStep(1.20,1.47,Angle)));
            }
            else if(Layer==Bow)
            {
                // Measure out from the fixed knot rather than down the skirt.
                DepthAlong=FMath::SmoothStep(3.,16.,FMath::Abs(P.Y));
            }
        }
        if(Layer!=Main)ActiveLayers|=uint8(1u<<Layer);
        const double V=FMath::Clamp(DepthAlong,0.,.99999)*(Depth-1);
        const int X=int(Across)%Width, Row=int(V)*Width;
        const int Next=Locks?FMath::Min(X+1,Width-1):(X+1)%Width;
        FSample Sample{uint8(Row+X),uint8(Row+Next),Layer,float(FMath::Frac(Across)),float(FMath::Frac(V)),Freedom,CheekSide};
        if(Locks && Motion>=15 && Motion<=46)BindHair(Sample,P,X);
        return Sample;
    }
    FVector Offset(const FSample& W,const FNode* LegPressure=nullptr) const
    {
        if(Locks && Night && Night->Ready)return FVector::ZeroVector;
        if(Locks && HairFrame)return HairSample(W,HairFrame->Shift[W.Layer==Fringe?1:0],FVector::ZeroVector);
        auto Sample=[&](const FNode* Bank)
        {
            if(W.U==0)return FMath::Lerp(Bank[W.Left].D,Bank[W.Left+Width].D,W.V);
            const FVector A=FMath::Lerp(Bank[W.Left].D,Bank[W.Right].D,W.U);
            const FVector B=FMath::Lerp(Bank[W.Left+Width].D,Bank[W.Right+Width].D,W.U);
            return FMath::Lerp(A,B,W.V);
        };
        if(W.Layer==Bow)return Sample(Slip[Bow-1]);
        FVector Base=Sample(Nodes);
        if(LegPressure)Base+=Sample(LegPressure);
        if(W.Layer==Chain)
            return Base+Sample(Slip[Panel-1])+Sample(Slip[Chain-1])*W.Freedom;
        const FVector Extra=W.Layer!=Main?Sample(Slip[W.Layer-1]):FVector::ZeroVector;
        Base+=Extra;
        if(W.CheekSide==0)return Base;
        // Keep the lock skimming along the cheek plane when it swings
        // inward. Only the tips have room to arc out past the earring.
        const FVector Out(.6,W.CheekSide<0?-.8:.8,0);
        FVector Curl=Sample(Slip[Temple-1])+.42*Extra;
        Curl-=Out*FMath::Min(0.,(Curl|Out)+.085);
        return FMath::Lerp(Base,Curl.GetClampedToMaxSize(2.6),FMath::Abs(W.CheekSide));
    }
    FQuat HairTurn(const FSample& W) const
    {
        if(Night && Night->Ready)return FQuat::Identity;
        return HairSample(W,HairFrame->Turn[W.Layer==Fringe?1:0],FQuat::Identity).GetNormalized();
    }
    void StepHair(float Dt,const FQuat& Basis,FVector Root,FVector InitialVelocity,FVector Wind,
                  FVector Collar,const FQuat& Chest,float Water)
    {
        if(Dt<=0)return;
        if(!HairFrame)HairFrame=MakeUnique<FHairFrame>();
        auto& Last=*HairFrame;
        if(Night)
        {
            Night->Step(Last,Dt,Basis,Root,InitialVelocity,Wind,Collar,Chest,Water);
            return;
        }
        const double Delta=FMath::Clamp(double(Dt),.001,.1);
        const int Steps=FMath::CeilToInt(Delta*144.);
        const double H=Delta/Steps;
        const double Wet=FMath::Clamp(double(Water),0.,1.);
        const double Load=1.+.52*Wet;
        const bool Restart=!Last.Ready || Dt>.15f || (Root-Last.Root).SizeSquared()>150.*150. ||
            FMath::Abs(Last.Basis|Basis)<.50;
        FVector Rest[HairCount],Target[HairCount],Anchor[HairCount],Before[HairCount],Surface[HairCount];
        double Length[HairCount]{};
        bool Hit[HairCount]{};
        if(Restart)
        {
            Last.Root=Root-InitialVelocity*Delta;
            Last.Basis=Basis; Last.Collar=Collar; Last.Chest=Chest;
        }
        Last.Contacts=0;
        Last.MaxStretch=Last.PeakSpeed=0;
        Last.Tip=Last.Knot=Last.TempleTip=FVector::ZeroVector;
        for(int I=0;I<HairCount;++I)
        {
            Rest[I]=HairRest(I,true);
            if(I>=Guides)Length[I]=(Rest[I]-Rest[I-Guides]).Size();
            Target[I]=Last.Root+Last.Basis.RotateVector(Rest[I]);
            if(Restart)
            {
                Last.World[I]={Target[I],InitialVelocity};
                Last.Fly[I]=FNode{};
            }
        }
        // Integrate positions in world space. The interpolated skull moves
        // the attachment by its real arc through each step. Never compute
        // angular acceleration by differencing two short noisy frame deltas.
        FQuat Body=Last.Basis*Last.Chest;
        FVector Centre=Last.Root+Last.Basis.RotateVector(Last.Collar);
        for(int StepId=1;StepId<=Steps;++StepId)
        {
            const double T=double(StepId)/Steps;
            const FQuat Head=FQuat::Slerp(Last.Basis,Basis,T);
            const FVector Base=FMath::Lerp(Last.Root,Root,T);
            const FQuat OldBody=Body;
            const FVector OldCentre=Centre;
            Body=Head*FQuat::Slerp(Last.Chest,Chest,T);
            Centre=Base+Head.RotateVector(FMath::Lerp(Last.Collar,Collar,T));
            // At neutral, the measured reference already hangs under its
            // own dry weight. A change of orientation changes the load.
            const FVector Gravity=FVector(0,0,-981.)-Head.RotateVector(FVector(0,0,-981./(1.+.16*Wet)));
            for(int I=0;I<HairCount;++I)
            {
                Before[I]=Last.World[I].D;
                const FVector P=Base+Head.RotateVector(Rest[I]);
                Anchor[I]=(P-Target[I])/H;
                Target[I]=P;
                Hit[I]=false;
                if(I<Guides)Last.World[I]={P,Anchor[I]};
            }
            for(int I=Guides;I<HairCount;++I)
            {
                const int X=I%Guides;
                const bool Twist=X>=KnotLane,Short=X>=CheekLane;
                const double Free=double(I/Guides)/(Depth-1);
                const int Up=I-Guides,Down=I+Guides<HairCount?I+Guides:I;
                auto& J=Last.World[I];
                const FVector Axis=(Before[Down]-Before[Up]).GetSafeNormal();
                const FVector Air=(Wind-J.V).GetClampedToMaxSize(870.);
                const FVector Axial=Axis*(Air|Axis), Cross=Air-Axial;
                const double Area=(Twist?.12:Short?.35:X>=EarLane?.88:.58+.31*Free)*(1.-.26*Wet)/Load;
                const FVector Drag=(Cross*((1.6+.025*Cross.Size())/(1.+.000048*Cross.SizeSquared()))+Axial*.38)*Area;
                const double Gain=Twist?21.:Short?3.3:X>=EarLane?.55:.21;
                const double Spring=Gain*(32.+159.*FMath::Square(1.-Free))/Load;
                const double Viscosity=(Twist?34.:Short?7.:1.8+1.6*(1.-Free))+3.8*Wet;
                const FVector Error=Before[I]-Target[I];
                FVector Elastic=-Error*Spring;
                if(Down!=I)
                {
                    const double Alpha=Length[I]/(Length[I]+Length[Down]);
                    const FVector Bend=FMath::Lerp(Before[Up]-Target[Up],Before[Down]-Target[Down],Alpha)-Error;
                    Elastic+=Bend*(Short?620.:389.)/Load;
                }
                if(X<Width)
                {
                    // Let neighbouring wet clumps pull together without
                    // sewing the outermost lanes into a closed cylinder.
                    for(int Neighbour:{I-1,I+1})
                    {
                        if(Neighbour<I-X || Neighbour>=I-X+Width)continue;
                        const FVector Gap=Before[Neighbour]-Before[I];
                        const FVector Spacing=Target[Neighbour]-Target[I];
                        const double Bridge=1.-FMath::SmoothStep(3.,8.,Gap.Size());
                        Elastic+=(Gap-Spacing*(1.-.08*Wet*Bridge))*(12.+48.*Wet*Bridge);
                    }
                }
                // Account for increased tension as the shafts stream
                // into the wake. Use attachment speed for this term to
                // avoid feeding fast individual wisps back into the flow.
                const FVector Support=(Target[Up]-Target[Down]).GetSafeNormal();
                const double Flow=FMath::SmoothStep(90.,360.,Anchor[I].Size());
                const FVector Lift=(Support+Axis)*((Short?80.:72.)+Flow*(680.+430.*Wet));
                const double DragRate=Viscosity+Flow*(Short?36.:6.+10.*Wet);
                J.V=(J.V+H*(Gravity+Elastic+Drag-Lift+Anchor[I]*DragRate))/(1.+H*DragRate);
                J.D=Before[I]+J.V*H;
                // The loose family lags its own guide, with less freedom
                // inside the wet bundle and at the pinched nape.
                auto& F=Last.Fly[I];
                F.V+=H*((Drag*.38+(Anchor[I]-J.V)*2.6)*Free*(Twist?.06:Short?.27:1.)/Load
                    -F.D*(Short?280.:132.)-F.V*(11.+10.*Wet));
                const FVector Parent=Last.Fly[Up].D;
                const FVector Next=Parent+(F.D+H*F.V-Parent).GetClampedToMaxSize(
                    Length[I]*(Twist?.012:.064)/Load);
                F.V=(Next-F.D)/H;
                F.D=Next;
            }
            // Share tension across both ends of a segment, then project
            // onto the moving collar and sleeve envelope in its own frame.
            for(int Pass=0;Pass<5;++Pass)
            {
                for(int K=Guides;K<HairCount;++K)
                {
                    const int I=(Pass&1)?HairCount-1-(K-Guides):K;
                    auto& A=Last.World[I-Guides].D;
                    auto& B=Last.World[I].D;
                    const FVector Edge=B-A;
                    const FVector Correction=Edge-Edge.GetSafeNormal()*Length[I];
                    const double Share=I<2*Guides?0.:.5;
                    A+=Correction*Share;
                    B-=Correction*(1.-Share);
                }
                for(int I=Guides;I<HairCount;++I)
                {
                    const int X=I%Guides;
                    auto& Point=Last.World[I].D;
                    if(X>=KnotLane)continue;
                    if(X>=CheekLane)
                    {
                        const FVector Normal=Head.RotateVector(FVector(.6,X==CheekLane?-.8:.8,0.));
                        const double Inward=((Point-Target[I])|Normal)+.13;
                        if(Inward<0.)
                        {
                            Point-=Normal*Inward;
                            Hit[I]=true;
                            Surface[I]=Anchor[I];
                        }
                        continue;
                    }
                    const FVector Local=Body.UnrotateVector(Point-Centre);
                    const double Side=FMath::Abs(Local.Y);
                    // The high collar gives way to the broader back below
                    // the shoulders. The raised sleeves round off laterally.
                    const double Broad=FMath::SmoothStep(-5.,15.,-Local.Z);
                    const double Rim=FMath::SmoothStep(7.,19.,Side);
                    const double Back=-7.4-4.9*Broad+4.1*Rim;
                    const double Sleeve=-9.2+FMath::Min(5.,.048*FMath::Square(Side-17.))+
                        FMath::Min(5.,.024*FMath::Square(Local.Z+10.));
                    const double Limit=FMath::Max(FMath::Min(Back,Sleeve),Rest[I].X-11.5+.12);
                    const double Press=Local.X-Limit;
                    if(Press<=0. || Side>=25. || Local.Z>10.)continue;
                    const double Release=(1.-FMath::SmoothStep(20.,25.,Side))*
                        (1.-FMath::SmoothStep(3.,10.,Local.Z));
                    Point-=Body.RotateVector(FVector(FMath::Min(Press*Release,.45),0.,0.));
                    Hit[I]=true;
                    Surface[I]=(Centre-OldCentre+Body.RotateVector(Local)-OldBody.RotateVector(Local))/H;
                }
            }
            // Final exact lengths. A rotating lock may slide over the
            // sleeve. Dampen its velocity relative to the moving contact.
            for(int I=Guides;I<HairCount;++I)
            {
                auto& J=Last.World[I];
                const FVector Parent=Last.World[I-Guides].D;
                const FVector Edge=Target[I]-Target[I-Guides];
                const double Bend=I%Guides>=KnotLane?.10:I%Guides>=CheekLane?.19:.62;
                const FVector Change=(J.D-Parent-Edge).GetClampedToMaxSize(Length[I]*Bend);
                J.D=Parent+(Edge+Change).GetSafeNormal()*Length[I];
                J.V=(J.D-Before[I])/H;
                if(Hit[I])
                {
                    J.V=FMath::Lerp(J.V,Surface[I],FMath::Min(1.,H*(22.+10.*Wet)));
                    if(StepId==Steps)++Last.Contacts;
                }
                J.V=Anchor[I]+(J.V-Anchor[I]).GetClampedToMaxSize(560.);
            }
        }
        for(int I=0;I<HairCount;++I)
        {
            const int X=I%Guides, Row=I/Guides;
            const FVector Settled=Basis.UnrotateVector(Last.World[I].D-Root);
            const FVector DeltaP=Settled-Rest[I];
            const FVector D=Settled-HairRest(I,false);
            const FVector Loose=Basis.UnrotateVector(Last.Fly[I].D);
            const FVector Travel=Restart?FVector::ZeroVector:(D-Last.Shift[0][I])/Delta;
            Last.PeakSpeed=FMath::Max(Last.PeakSpeed,Travel.Size());
            Last.Shift[0][I]=D;
            Last.Shift[1][I]=D+Loose;
            if(X<Width)
            {
                Nodes[Row*Width+X]={D,Travel};
                Slip[Fringe-1][Row*Width+X].D=Loose;
            }
            if(Row>0)Last.MaxStretch=FMath::Max(Last.MaxStretch,
                FMath::Abs((Last.World[I].D-Last.World[I-Guides].D).Size()-Length[I]));
            if(Row==Depth-1)
            {
                if(X<Width)Last.Tip+=DeltaP/double(Width);
                if(X==CheekLane+1)Last.TempleTip=DeltaP;
                if(X==KnotLane+1)Last.Knot=DeltaP;
            }
        }
        for(int I=0;I<HairCount;++I)
        {
            const int A=I>=Guides?I-Guides:I, B=I+Guides<HairCount?I+Guides:I;
            const FVector Link=HairRest(B,false)-HairRest(A,false);
            for(int L=0;L<2;++L)
                Last.Turn[L][I]=I<Guides?FQuat::Identity:FQuat::FindBetweenVectors(
                    Link,Link+Last.Shift[L][B]-Last.Shift[L][A]);
        }
        Last.Root=Root;
        Last.Basis=Basis;
        Last.Collar=Collar;
        Last.Chest=Chest;
        Last.Ready=true;
    }
    void Step(float Dt,float Time,const FVector& Accel,float Turn,float Pace,float StepCycle,float Water,bool Immersed,
              FVector LocalWind=FVector::ZeroVector,const FOrraFabricAir* ClothAir=nullptr,
              const FOrraMoisture* Fabric=nullptr)
    {
        if(Dt<=0)return;
        if(Locks && HairFrame)Reset();
        // The legacy uniform film still drives hair and non-yard costumes.
        // A measured zone replaces it completely on the yard skirt.
        const bool Zoned=Fabric && !Locks && !Immersed;
        if(Zoned)Water=0;
        double Retained[Depth], AirResponse[Depth];
        for(int Y=0;Y<Depth;++Y)
        {
            const float Drop=float(Y)/(Depth-1);
            Retained[Y]=Zoned?Fabric->Skirt(Drop):0.;
            AirResponse[Y]=Zoned?Fabric->AirScale(Drop):1.;
        }
        const double Span=Locks?1.:Scale, Load=1.+.56*Water;
        const double Delta=FMath::Min(Dt,.066f);
        const int Sub=FMath::CeilToInt(Delta*140.);
        const double H=Delta/Sub;
        const auto Inertia=Accel.GetClampedToMaxSize(3540.)*(-.33/Load);
        const FVector Flow=Immersed?FVector::ZeroVector:LocalWind.GetClampedToMaxSize(310.)/190.;
        const FVector Across(-Flow.Y,Flow.X,0);
        const double Exposure=Flow.Size2D();
        const double Spin=FMath::Clamp(Turn/280.,-1.,1.);
        const bool Aero=ClothAir && !Locks && !Immersed;
        FVector Drive[Count], Normals[Width], Ripple[Count], Rest[Count], Pressure[Count];
        const auto Point=[&](int I){return Rest[I]+Nodes[I].D;};
        double Stiffness[Width];
        for(int X=0;X<Width;X++)
        {
            const double A=UE_TWO_PI*X/Width-UE_PI;
            const FVector Normal=Locks?FVector(-1,(X-7.5)*.088,0):FVector(FMath::Cos(A),FMath::Sin(A),0);
            const FVector Twist(-Normal.Y,Normal.X,0);
            const double Lift=Locks?.0:FMath::Max(0.,Normal.X)*FMath::Max(0.,Normal.Y*StepCycle)*Pace;
            const double Edge=(X-7.5)/7.5;
            Stiffness[X]=Locks?142.+41.*Edge*Edge+11.*FMath::Sin(X*2.43):134.;
            Normals[X]=Normal;
            if(Aero)for(int Y=0;Y<Depth;++Y)
            {
                const double T=double(Y)/(Depth-1);
                Rest[Y*Width+X]=FVector((11.+21.*T)*Normal.X-7.*T,(14.+22.*T)*Normal.Y,100.-66.*T);
            }
            // One pressure envelope crosses the whole silhouette. Delay its
            // arrival down each fold. Use a periodic phase at the skirt seam.
            const double Lane=Locks?Edge:Normal.Y;
            for(int Y=1;Y<Depth;Y++)
            {
                const int I=Y*Width+X;
                const double Free=double(Y)/(Depth-1);
                const double T=Time-(Locks?.36:.49)*Free-.13*Lane;
                const double Gust=.64+.41*FMath::Sin(1.92*T-.66)+.25*FMath::Sin(3.17*T+.83);
                const double Sweep=FMath::Sin(2.67*T+.34)+.39*FMath::Sin(4.14*T-1.14*Lane);
                const double Wake=FMath::Sin(5.14*T-1.84*Lane)+.42*FMath::Sin(7.61*T+2.6*Lane);
                const double Air=.09+Pace+.84*Exposure;
                const FVector Wind=Flow*(235*Gust)+Across*(286*Sweep)+Normal*(94*Wake*Air);
                Drive[I]=Inertia+Span*((Wind+FVector(-338*Pace,0,98*Sweep*Air))/Load+
                    Normal*(Lift*1300.+Spin*Spin*345)+Twist*(-Spin*(Locks?720:910))+
                    FVector(0,Immersed?278*Sweep:0.,Immersed?930.:Lift*1150));
                if(Aero)
                {
                    // Legs lift the front through contact, including reverse running.
                    // A fixed backward force here would double-count the airflow.
                    Drive[I]=Inertia+Normal*(Spin*Spin*345.)-Twist*(Spin*910.);
                }
                if(ActiveLayers)
                    Ripple[I]=(Twist*(148*Wake)+Normal*(106*Sweep)+FVector(0,0,96*Wake))*(Aero?Exposure:Air)/Load;
            }
        }
        // A stretched strand can keep travelling along the constraint.
        // Remove only velocity directed into the limit.
        auto Constrain=[](FNode& J,const FVector& Limit)
        {
            const FVector Excess=J.D-Limit;
            const double D2=Excess.SizeSquared();
            if(D2>1.e-8)J.V-=Excess*(FMath::Max(0.,J.V|Excess)/D2);
            J.D=Limit;
        };
        for(int S=0;S<Sub;S++)
        {
            // Neighbours integrate on the same time slice. The first row
            // is pinned, while the last can overshoot and settle.
            for(int Y=1;Y<Depth;Y++)for(int X=0;X<Width;X++)
            {
                const int I=Y*Width+X;
                auto& J=Nodes[I];
                const double Free=double(Y)/(Depth-1);
                const FVector Up=Nodes[I-Width].D;
                const FVector Down=Y+1<Depth?Nodes[I+Width].D:J.D;
                const FVector Left=Nodes[X?I-1:Locks?I:I+Width-1].D;
                const FVector Right=Nodes[X+1<Width?I+1:Locks?I:I-Width+1].D;
                const double Return=Stiffness[X]*(1.62-.88*Free)/Load;
                const double Drag=(Immersed?25.:9.2+Water*3.8)+(1-Free)*4+6.8*Retained[Y];
                if(Aero)
                {
                    const int L=Y*Width+(X+Width-1)%Width, R=Y*Width+(X+1)%Width;
                    const int Top=I-Width, Low=Y+1<Depth?I+Width:I;
                    const FVector Area=(Point(Low)-Point(Top))^(Point(R)-Point(L));
                    const double Ref=((Rest[Low]-Rest[Top])^(Rest[R]-Rest[L])).Size();
                    const double Ratio=FMath::Clamp(Area.Size()/Ref,.28,1.25);
                    // Divide the air impulse by the wet patch mass once.
                    // Preserve the restoring force, even on saturated folds.
                    Pressure[I]=ClothAir->Acceleration(Point(I),Area.GetSafeNormal(),J.V,Ratio)*(AirResponse[Y]/Load);
                }
                // The authored rest surface already carries dry weight.
                // Extra weight draws the loaded pleats down and together.
                const FVector Sag=(FVector(0,0,-315.)-Normals[X]*175.)*(Retained[Y]*Span);
                const FVector Acc=((Aero?Drive[I]+Pressure[I]:Drive[I])+Sag)*(Free*(.52+.48*Free))-J.D*Return-J.V*Drag
                    +(Up+Down-J.D*2)*(Locks?238.:420.)/Load
                    +(Left+Right-J.D*2)*(Locks?48.:276.)/Load;
                J.V+=H*Acc;
            }
            for(int I=Width;I<Count;I++)
            {
                auto& J=Nodes[I];
                J.D+=H*J.V;
                const auto& Parent=Nodes[I-Width];
                FVector Clipped=Parent.D+(J.D-Parent.D).GetClampedToMaxSize(Span*(Locks?2.12:2.25));
                if(Locks)Clipped.X=FMath::Min(Clipped.X,.38*(I/Width));
                Constrain(J,Clipped);
            }
            // Each layer stores relative travel against the common folds.
            // A separate velocity lets a loose fibre overshoot while its
            // heavier wet lock is already settling. Untagged rigs skip this.
            for(int L=1;L<Layers;++L)if(ActiveLayers&(1u<<L))
            {
                struct FResponse
                {
                    double Spring,Drag,Force,Flutter,Lag,Cross,Limit;
                };
                static constexpr FResponse Cloth[Layers-1]={
                    {193,12,.34,.79,2.6,112,.66}, // gathered panels
                    {318,20,-.15,.13,.8,183,.26}, // tucked lining
                    {104,8.4,.65,1.51,3.8,34,1.49}, // loose ribbon ends
                    {96,6.2,.79,.03,4.5,76,1.04},  // metal chain
                    {218,14,.29,.61,0,95,.35}     // stiff bow loops
                };
                static constexpr FResponse Flyaway{134,8.1,.38,1.35,2.4,11,.97};
                static constexpr FResponse SideLock{192,12,.64,.57,0,14,.61};
                const bool Cheek=Locks && L==Temple;
                const FResponse& R=Locks?(Cheek?SideLock:Flyaway):Cloth[L-1];
                FNode* Bank=Slip[L-1];
                // Metal moves with the wet panel but does not absorb water.
                auto Damp=[&](int Y){return L==Chain?0.:Retained[L==Bow?0:Y];};
                for(int Y=1;Y<Depth;++Y)for(int X=0;X<Width;++X)
                {
                    const int I=Y*Width+X;
                    FNode& J=Bank[I];
                    const double Free=double(Y)/(Depth-1);
                    const FVector Up=Bank[I-Width].D;
                    const FVector Down=Y+1<Depth?Bank[I+Width].D:J.D;
                    const FVector Left=Bank[X?I-1:Locks?I:I+Width-1].D;
                    const FVector Right=Bank[X+1<Width?I+1:Locks?I:I-Width+1].D;
                    const double Pull=L==Chain?Free*(2.-Free):Free*(.47+.53*Free);
                    const double Damping=R.Drag+Water*(L==Chain?1.8:4.4)+(Immersed?11.:0.)+7.*Damp(Y);
                    FVector Force=(Drive[I]*R.Force+Ripple[I]*(R.Flutter*(1.-.6*Damp(Y))))*Pull-Nodes[I].V*R.Lag;
                    if(Aero)
                    {
                        // Loose ribbons run ahead of the main shell. The lining
                        // and chain have much less area exposed per unit mass.
                        const double Gain[]={0.,.21,-.12,.68,-.13,.08};
                        Force+=Pressure[I]*(Pull*Gain[L]);
                    }
                    // The shorter front locks turn in opposition to the
                    // trailing hair. The knot stays still as the loops tip.
                    if(Cheek)Force.Y-=Spin*822*Pull;
                    if(L==Bow)Force.Z+=Normals[X].Y*Spin*285*Pull;
                    if(L==Chain)Force+=Normals[X]*(Pull*(115*FMath::Abs(Spin)+74*Pace));
                    const FVector Acc=Force-J.V*Damping+
                        ((Up+Down-J.D*2)*196.+(Left+Right-J.D*2)*R.Cross-J.D*R.Spring)/Load;
                    J.V+=H*Acc;
                }
                for(int I=Width;I<Count;++I)
                {
                    auto& J=Bank[I];
                    J.D+=H*J.V;
                    const FVector Anchor=Bank[I-Width].D;
                    const double Radius=R.Limit*Span/(1+.44*Water+.52*Damp(I/Width));
                    FVector Limited=Anchor+(J.D-Anchor).GetClampedToMaxSize(Radius);
                    if(Locks && !Cheek)Limited.X=FMath::Min(Limited.X,.44*(I/Width)-Nodes[I].D.X);
                    else if(L==Panel || L==Ribbon || L==Chain)
                    {
                        // The underlying wool limits inward travel.
                        const FVector& Out=Normals[I%Width];
                        Limited-=Out*FMath::Min(0.,(Limited|Out)+.11*(I/Width));
                    }
                    Constrain(J,Limited);
                }
            }
        }
    }
};
