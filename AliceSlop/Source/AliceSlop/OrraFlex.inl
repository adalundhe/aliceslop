#include "OrraDrape.h"
#include "OrraSeamPressure.h"
#include "OrraFibres.h"
#include "OrraFace.h"
#include "OrraFaceHistory.h"
#include "OrraTongue.h"
#include "OrraNightSurface.h"
#include "OrraMembrane.h"
#include "OrraLimbResponse.h"
#include "OrraCervical.h"
#include "OrraNightYoke.h"
#include "OrraNightSkirt.h"
#include "OrraDigits.h"
#include "OrraGloveBinding.h"
#include "OrraGloveSurface.h"
#include "OrraLocalStrain.h"
#include "OrraKnuckle.h"
#include "OrraLabialShadow.h"
#include "OrraLidShadow.h"
// Continuous weights in rest space for each chain. The rigid proximal bone
// is the parent component. Differential rotations below it keep each joint
// centred and preserve volume through deep bends.
struct FOrraFlex
{
    FOrraSkinClimate SkinClimate;
    // A restrained inertial response in head space. The animation still
    // owns the eyelid, jaw, teeth and corners. Integrate critical damping
    // analytically for each constant-acceleration interval.
    FVector Cushion=FVector::ZeroVector, CushionRate=FVector::ZeroVector;
    void LoadFace(FVector Acceleration,float Dt,bool Cut)
    {
        if(Cut || Acceleration.ContainsNaN() || !FMath::IsFinite(Dt))
        {
            Cushion=CushionRate=FVector::ZeroVector;
            return;
        }
        if(Dt<=0.f)return;
        const FVector Goal=-Acceleration.GetClampedToMaxSize(3200.)*(.047/3200.);
        constexpr double Omega=39.;
        const FVector Delta=Cushion-Goal, Drift=CushionRate+Omega*Delta;
        const double Attenuation=FMath::Exp(-Omega*Dt);
        Cushion=Goal+(Delta+Drift*Dt)*Attenuation;
        CushionRate=(CushionRate-Omega*Dt*Drift)*Attenuation;
    }
    // Art/nell_tailor.py::arm_landmarks, converted from metres to cm.
    static FVector NellShoulder(double Sign){return {-1,15.75*Sign,135.6};}
    static FVector NellElbow(double Sign){return {-3.88,21.915*Sign,107.7};}
    static FVector NellWrist(double Sign){return {8.015,26.673*Sign,88.668};}
    // High byte of Art/nell_surfaces.py, carried through the mesh in UV1.
    enum EOrraMotion : uint8 { Free, Root, Skirt, Panel, Lining, Ribbon, Chain,
        Bow, Sleeve, Cuff, Digit=10, Lock=15, Wisp=31 };
    struct FBind
    {
        FVector P,N,T;
        int32 Index;
        uint8 Bin, Motion;
        float Detail;
        int32 GloveIndex;
        FOrraDrape::FSample Sample;
        int32 FootId=INDEX_NONE;
        int32 Yoke=INDEX_NONE;
    };
    struct FStrip
    {
        struct FNeck
        {
            FVector P,N,T;
            int32 Index;
            float Weight;
        };
        int32 Slot;
        FOrraSeamPressure Weave;
        FOrraFace Face;
        FOrraFaceHistory Velocity;
        TSharedPtr<FOrraNightSurface> Night;
        TSharedPtr<FOrraMembrane> Membrane;
        TSharedPtr<FOrraLocalStrain> Strain;
        TSharedPtr<FOrraKnuckle> Folds;
        TArray<FNeck> Neck;
        TArray<FBind> Bind;
        TArray<FOrraLimbResponse::FSample> Tissue, Girdle[2];
        TArray<FVector> Points, Normal;
        TArray<FProcMeshTangent> Tangent;
        // Only yard textile sections have a local moisture gradient. Retain
        // their original dye and rest heights across turns and camera cuts.
        TArray<FColor> Dye, DampDye;
        TArray<uint8> Row;
        uint32 LastWet=0;
        void BindDye(const FProcMeshSection& Section)
        {
            for(const auto& V:Section.ProcVertexBuffer)
            {
                Dye.Add(V.Color);
                Row.Add(uint8(FMath::Clamp(FMath::RoundToInt((100.-V.Position.Z)*255./66.),0,255)));
            }
        }
        void SetDye(const FOrraMoisture& Fabric)
        {
            if(Dye.IsEmpty())return;
            auto Byte=[](float T){return uint32(FMath::RoundToInt(T*255.f));};
            const uint32 Key=(Byte(Fabric.Upper)<<24)|(Byte(Fabric.Waist)<<16)|
                (Byte(Fabric.Middle)<<8)|Byte(Fabric.Hem);
            if(Key==LastWet)return;
            LastWet=Key;
            if(Key==0){ DampDye=Dye; return; }
            // The shader already applies the upper garment's water film.
            // Correct only the difference to each material point on the skirt.
            float Gain[256];
            for(int I=0;I<256;++I)Gain[I]=(1-.34f*Fabric.Skirt(I/255.f))/(1-.25f*Fabric.Upper);
            DampDye.SetNumUninitialized(Dye.Num());
            for(int I=0;I<Dye.Num();++I)
            {
                const FColor C=Dye[I];
                const float G=Gain[Row[I]];
                auto Shade=[G](uint8 V){return uint8(FMath::Min(255,int(V*G+.5f)));};
                DampDye[I]=FColor(Shade(C.R),Shade(C.G),Shade(C.B),C.A);
            }
        }
    };
    TArray<FStrip> Strips;
    TUniquePtr<FOrraNightYoke> Yoke;
    TUniquePtr<FOrraTongue> Tongue;
    TUniquePtr<FOrraNightSkirt> NightSkirt;
    FVector Joint{}, Tip{};
    // The two joint rotations on the head are already used by the hair.
    // Keep the collar in head space, including the torso's breathing offset.
    TUniquePtr<FOrraCervical> Cervical;
    TUniquePtr<FOrraDigits> Fingers;
    TUniquePtr<FOrraGloveBinding> Glove;
    TSharedPtr<FOrraGloveSurface> GloveSurface;
    TArray<FVector> SolvedSkin;
    float StudyFrame=0.f;
    const FVector NeckRoot{-2.3,0,142.2};
    static constexpr double SpineHeight=117.;
    const Orra::FYardSpine* Column=nullptr;
    FQuat BeltInChest=FQuat::Identity;
    FQuat CollarRotation=FQuat::Identity;
    FVector CollarOffset=FVector::ZeroVector;
    FQuat LastJoint=FQuat::Identity,LastTip=FQuat::Identity;
    TUniquePtr<FOrraDrape> Drapery;
    TUniquePtr<FOrraFibres> Fibres;
    TUniquePtr<FOrraLabialShadow> LabialShadow;
    TUniquePtr<FOrraLidShadow> LidShadow;
    TUniquePtr<FOrraLimbResponse> LimbResponse;
    FOrraAttention Attention;
    FOrraExpression Expression;
    TArray<FVector> Outsole,LoadedTread;
    TUniquePtr<FOrraFoot> FootRig;
    double Forefoot=0.,LastForefoot=0.;
    void LoadSole()
    {
        Forefoot=0.;
        LoadedTread.Reset();
    }
    void DriveFoot(const FOrraFootControl& Control,double Dt,bool Reset,double Pitch,
                   double Angle,double Pressure,double Propulsion,double Heel,double Ball)
    {
        LoadSole();
        if(!FootRig)return;
        FootRig->Step(Control,Dt,Reset,Pitch,Angle,Pressure,Propulsion,Heel,Ball);
        Forefoot=FMath::DegreesToRadians(FootRig->Toe[0].Angle);
        LoadedTread.Reserve(Outsole.Num());
        for(int32 I=0;I<Outsole.Num();++I)
            LoadedTread.Add(FootRig->Deform(Outsole[I],FootRig->Samples[I]));
    }
    const TArray<FVector>& Tread() const {return LoadedTread.IsEmpty()?Outsole:LoadedTread;}
    double SoleLow(const FQuat& Orientation) const
    {
        const FVector Axis=Orientation.UnrotateVector(FVector::UpVector);
        double Lowest=1.e6;
        for(const FVector& P:Tread())Lowest=FMath::Min(Lowest,P|Axis);
        return Lowest;
    }
    void DriveLimb(const FOrraSim& Sim,float Dt,bool Cut,const FVector& PivotAt,
        const FQuat& Basis,const FVector& Pivot,const FQuat& Bend,const FQuat& Shoe,
        FOrraLimbResponse::FSupport LimbContact)
    {
        const double Ground=Outsole.IsEmpty()?0.:SoleLow(Basis*Bend*Shoe);
        if(FootRig)
        {
            LimbContact.Pad=FootRig->HeelContact;
            for(const auto& Ray:FootRig->Toe)LimbContact.Pad=FMath::Max(LimbContact.Pad,Ray.Contact);
        }
        LimbResponse->Step(Sim,Dt,Cut,PivotAt,Basis,Pivot,Bend,Shoe,Ground,Forefoot,LimbContact);
    }
    bool First=true, Expressive=false, Tailored=false, Corset=false;
    double Side=1;

    // Use the same solid sides and deck heights as the yard's capsule.
    // Cache candidates once per component. Most poses need only a dot
    // product against the paving, even on dense hair and skirt strips.
    struct FDrapeContact
    {
        FVector Origin{}, Anchor{}, Up{};
        FQuat Basis=FQuat::Identity;
        TArray<FBox,TInlineAllocator<4>> Nearby;
        double Base=0, Fold=0, Open=0, Strain=0, Twist=0, Lift=0;
        FOrraMoisture Fabric;
        struct FLeg
        {
            FVector Knee{},Boot{};
            bool Ready=false;
        } Legs[2];
        // Friction history exists only on the 16 x 6 yard skirt lattice.
        // World-space corrections keep a still hem on the paving while
        // a leg contact rides the same material point of the calf.
        struct FTouch
        {
            FVector FreePoint{}, Tangent{}, Normal{};
            int Surface=-1;
            double CalfT=0;
        };
        double Seconds=0;
        TArray<FTouch> History;
        FLeg PriorLegs[2];
        TArray<FOrraDrape::FNode> Pressure;
        TArray<FQuat> FoldRotation;
        bool Enabled=false;

        // Displacement form of the Coulomb bound in Bridson, Fedkiw &
        // Anderson (2002), sec. 7.3. The normal reaction proxy combines
        // closing travel with time under compression. Never reverse slip.
        FVector Friction(int Id,const FVector& FreePoint,const FVector& Normal,
            int Surface,double Depth,double CalfT)
        {
            FTouch& Last=History[Id];
            if(Seconds<=0)return Basis.UnrotateVector(Last.Tangent);
            const bool Same=Surface>=0 && Surface==Last.Surface &&
                FVector::DotProduct(Normal,Last.Normal)>.72;
            FVector Delta=FreePoint-Last.FreePoint;
            if(Same && Surface<2)
            {
                const FLeg& A=Legs[Surface];
                const FLeg& B=PriorLegs[Surface];
                Delta-=FMath::Lerp(A.Boot-B.Boot,A.Knee-B.Knee,Last.CalfT);
            }
            const double Drop=double(Id/FOrraDrape::Width)/(FOrraDrape::Depth-1);
            const double Wet=Fabric.Skirt(float(Drop));
            const double Release=FMath::Exp(-(Same?9./(1.+.42*Wet):25.)*Seconds);
            FVector Correction=Last.Tangent*Release;
            if(Same && Delta.SizeSquared()<45.*45.)
            {
                const double Approach=-FVector::DotProduct(Delta,Normal);
                const double Reaction=FMath::Max(0.,Approach)+FMath::Min(5.,Depth)*12.*(1.-Release)/9.;
                const FVector Relative=Delta+Correction-Last.Tangent;
                const FVector Sliding=Relative-Normal*FVector::DotProduct(Relative,Normal);
                const double Grip=Fabric.Friction(float(Drop),Surface<2);
                Correction-=Sliding.GetClampedToMaxSize(Grip*Reaction);
            }
            Correction-=Normal*FVector::DotProduct(Correction,Normal);
            Correction=Correction.GetClampedToMaxSize(3.2);
            Last={FreePoint,Correction,Normal,Surface,CalfT};
            return Basis.UnrotateVector(Correction);
        }

        // Sample both solved legs in the skirt frame. Work once per guide
        // so dense pleats, embroidery, lining and chains follow together.
        void LayOverLegs(const FOrraDrape& Cloth,const FQuat* Orient,const FVector* Bias)
        {
            if(!Enabled || Cloth.Locks){Pressure.Reset();return;}
            constexpr int W=FOrraDrape::Width, H=FOrraDrape::Depth;
            Pressure.SetNum(FOrraDrape::Count);
            History.SetNum(FOrraDrape::Count);
            FoldRotation.SetNum(FOrraDrape::Count);
            FLeg Local[2];
            for(int I=0;I<2;++I)if(Legs[I].Ready)
            {
                Local[I]={Basis.UnrotateVector(Legs[I].Knee-Origin),
                    Basis.UnrotateVector(Legs[I].Boot-Origin),true};
            }
            FVector Guide[FOrraDrape::Count], Reference[FOrraDrape::Count];
            for(int Row=0;Row<H;++Row)
            {
                const double Drop=double(Row)/(H-1), Z=100.-66.*Drop;
                const double Free=FMath::SmoothStep(0.,1.,Drop);
                const double Depth=1.-Z/93.;
                const int Bin=FMath::RoundToInt(96.*(FMath::SmoothStep(.02,.42,Depth)+FMath::SmoothStep(.42,.85,Depth)));
                const FQuat Turn(FVector::UpVector,Twist*.32*Free);
                for(int Lane=0;Lane<W;++Lane)
                {
                    const int Id=Row*W+Lane;
                    const double A=UE_TWO_PI*Lane/W-UE_PI;
                    const FVector N(FMath::Cos(A),FMath::Sin(A),0);
                    const FVector Out=Turn.RotateVector(N);
                    const double Front=FMath::SmoothStep(-.16,.82,N.X);
                    // Mean profile of Art/nell_atelier.py. Resolve pressure
                    // after hem swing and wind so reversal doesn't pull a
                    // fold straight through the knee.
                    const FVector Rest((11.+21.*Drop)*N.X-7.*Drop,(14.+22.*Drop)*N.Y,Z);
                    Reference[Id]=Orient[Bin].RotateVector(Rest)+Bias[Bin];
                    if(!Row)
                    {
                        // The first moving row samples this pinned edge.
                        Guide[Id]=FVector::ZeroVector;
                        FoldRotation[Id]=FQuat::Identity;
                        continue;
                    }
                    const FVector P=Reference[Id]+Cloth.Nodes[Id].D;
                    FVector D=Turn.RotateVector(P)-P;
                    D+=Out*Free*(Open*(3.+2.*N.X*N.X)+1.6*Strain-6.*Fold);
                    D.Y+=Twist*Free*3.;
                    D.Z+=Free*(3.*Open+4.*Strain+Lift*(14.+7.*Front)+Fold*11.);
                    D.X+=Fold*Free*12.;
                    double Push=0, Over=0, CalfT=0;
                    int Surface=-1;
                    for(int SideId=0;SideId<2;++SideId)if(Local[SideId].Ready)
                    {
                        const FLeg& Leg=Local[SideId];
                        const double Height=Leg.Knee.Z-Leg.Boot.Z;
                        const double U=FMath::Clamp((P.Z+D.Z-Leg.Boot.Z)/FMath::Max(3.,Height),0.,1.);
                        const FVector Centre=FMath::Lerp(Leg.Boot,Leg.Knee,U);
                        const double Load=FMath::SmoothStep(0.,.31,Drop)*
                            (1.-FMath::SmoothStep(4.,34.,P.Z+D.Z-Leg.Knee.Z));
                        const double Overlap=Load*(10.-FVector::DotProduct(P+D-Centre,Out));
                        if(Overlap>Push){Push=Overlap;Surface=SideId;CalfT=U;}
                        // As the knee passes above the hips, carry the front
                        // over the lap while the back still trails the belt.
                        const double High=FMath::SmoothStep(61.,97.,Leg.Knee.Z);
                        const double Near=FMath::SmoothStep(-22.,5.,N.Y*Leg.Knee.Y);
                        Over=FMath::Max(Over,High*Near*Front);
                    }
                    D.Z+=Over*FMath::SmoothStep(0.,.4,Drop)*(27.-17.*Free);
                    FVector FreePoint=Origin+Basis.RotateVector(P+D);
                    FVector Normal=Surface>=0?Basis.RotateVector(Out):FVector::ZeroVector;
                    D+=Out*FMath::Min(30.,Push);
                    FVector Resolved=P+D, StaticNormal=FVector::ZeroVector;
                    Resolve(Resolved,&StaticNormal);
                    if(!StaticNormal.IsZero())
                    {
                        Surface=2;
                        Normal=StaticNormal;
                        FreePoint=Origin+Basis.RotateVector(P+D);
                        Push=FMath::Max(0.,FVector::DotProduct(Basis.RotateVector(Resolved-P-D),Normal));
                    }
                    Guide[Id]=D+Friction(Id,FreePoint,Normal,Surface,Push,CalfT);
                }
            }
            // Bias bending across compressed valleys. Preserve the crests
            // draped over moving knees. Read a snapshot across the seam.
            for(int Row=1;Row<H;++Row)for(int Lane=0;Lane<W;++Lane)
            {
                const int Id=Row*W+Lane;
                const FVector Mean=.5*(Guide[Row*W+(Lane+1)%W]+Guide[Row*W+(Lane+W-1)%W]);
                const double A=UE_TWO_PI*Lane/W-UE_PI;
                const FVector N(FMath::Cos(A),FMath::Sin(A),0);
                const FVector Bend=Mean-Guide[Id];
                const double Valley=FMath::SmoothStep(-1.,1.,FVector::DotProduct(Bend,N));
                // Spread pressure along the panel and release it progressively
                // once the knee has passed. Preserve room on a closing contact.
                const FVector AlongDrop=(Guide[Id-W]+Guide[Row+1<H?Id+W:Id])*.5-Guide[Id];
                const FVector Want=Guide[Id]+Bend*(.13+.19*Valley+.13*Strain)+.14*AlongDrop;
                const double Rate=((Want-Pressure[Id].D)|N)>0?29.:14.;
                const double Gain=1.-FMath::Exp(-Rate*Seconds/(1.+.38*Fabric.Skirt(double(Row)/(H-1))));
                FVector NewD=Fresh?Want:FMath::Lerp(Pressure[Id].D,Want,Gain);
                NewD+=N*FMath::Max(0.,((Want-NewD)|N)-1.6);
                Pressure[Id].D=NewD;
            }
            // Rotate the authored fine normals and tangents by the change
            // of the coarse surface. Include wind, contact and twist once.
            // Ease back toward the reference as a cell folds over to avoid flashes.
            for(int I=0;I<FOrraDrape::Count;++I)
            {
                Guide[I]=Reference[I]+Cloth.Nodes[I].D+Pressure[I].D;
                Resolve(Guide[I]);
            }
            for(int Row=1;Row<H;++Row)for(int Lane=0;Lane<W;++Lane)
            {
                const int Id=Row*W+Lane;
                const int Prev=Row*W+(Lane+W-1)%W, Next=Row*W+(Lane+1)%W;
                const int Lower=Row==H-1?Id:Id+W;
                auto NormalAt=[&](const FVector* Points)
                {
                    return FVector::CrossProduct(Points[Next]-Points[Prev],
                        Points[Id-W]-Points[Lower]).GetSafeNormal();
                };
                const FVector Before=NormalAt(Reference), After=NormalAt(Guide);
                const double Alignment=FVector::DotProduct(Before,After);
                const FVector Aim=FMath::Lerp(Before,After,.85*FMath::SmoothStep(-.36,.19,Alignment))
                    .GetSafeNormal(1.e-6,Before);
                const FQuat Bend=FQuat::FindBetweenNormals(Before,Aim);
                FoldRotation[Id]=Fresh?Bend:FQuat::FastLerp(FoldRotation[Id],Bend,
                    1.-FMath::Exp(-46.*Seconds)).GetNormalized();
            }
            for(int I=0;I<2;++I)
            {
                if(Seconds>0)PriorLegs[I]=Legs[I];
                Legs[I].Ready=false;
            }
        }
        bool Fresh=true;
        FQuat NormalTurn(const FOrraDrape::FSample& W) const
        {
            return FQuat::FastBilerp(FoldRotation[W.Left],FoldRotation[W.Right],
                FoldRotation[W.Left+FOrraDrape::Width],FoldRotation[W.Right+FOrraDrape::Width],
                W.U,W.V).GetNormalized();
        }
        void Resolve(FVector& P,FVector* Normal=nullptr) const
        {
            if(!Enabled)return;
            const double Gap=FVector::DotProduct(Up,P)+Origin.Z-Base;
            if(Gap<0)
            {
                P-=Gap*Up;
                if(Normal)*Normal=FVector::UpVector;
            }
            if(Nearby.IsEmpty())return;
            const FVector World=Origin+Basis.RotateVector(P);
            double Travel=1.;
            for(const FBox& B:Nearby)
            {
                if(!B.IsInside(World))continue;
                // From the waist or nape to the simulated point, retain
                // the part before the first face intersection. A hem can
                // hang over a lip without being snapped up to its height.
                double Enter=0.;
                int FaceAxis=0;
                for(int Axis=0;Axis<3;++Axis)
                {
                    const double Edge=FMath::Clamp(Anchor[Axis],B.Min[Axis],B.Max[Axis]);
                    if(Edge==Anchor[Axis])continue;
                    const double Along=(Edge-Anchor[Axis])/(World[Axis]-Anchor[Axis]);
                    if(Along>Enter){Enter=Along;FaceAxis=Axis;}
                }
                if(Enter>0. && Enter<Travel)
                {
                    Travel=Enter;
                    if(Normal)
                    {
                        *Normal=FVector::ZeroVector;
                        (*Normal)[FaceAxis]=Anchor[FaceAxis]<B.Min[FaceAxis]?-1.:1.;
                    }
                }
            }
            if(Travel<1.)P+=Basis.UnrotateVector((1.-Travel)*(Anchor-World));
        }
    } Contact;

    void SetClothContact(const FOrraSim& Sim,const FVector& Origin,const FQuat& Basis,float Fold,float Dt,bool Cut)
    {
        Contact.Enabled=Sim.Yard;
        if(!Sim.Yard)return;
        Contact.Origin=Origin;
        Contact.Basis=Basis;
        Contact.Seconds=FMath::Clamp(Dt,0.f,.1f);
        if(Cut || Dt>.1f)Contact.History.Reset();
        Contact.Fresh=Contact.History.IsEmpty();
        Contact.Up=Basis.UnrotateVector(FVector::UpVector);
        Contact.Fold=Fold;
        Contact.Fabric=Sim.Fabric;
        Contact.Open=Sim.HemOpen;
        Contact.Strain=Sim.HemTension;
        Contact.Twist=Sim.HemTwist;
        Contact.Lift=FMath::Max(Fold,Sim.HemGather);
        Contact.Anchor=Origin+Basis.RotateVector(Joint);
        Contact.Base=Sim.Decks.IsEmpty()?.75:Sim.Decks[0].Center.Z+.75;
        Contact.Nearby.Reset();
        auto AddSurface=[&](const FBox& Surface)
        {
            if(Surface.ComputeSquaredDistanceToPoint(Contact.Anchor)<=130.*130.)
                Contact.Nearby.Add(Surface.ExpandBy(1.));
        };
        for(const auto& W:Sim.Walls)AddSurface(W.Bounds);
        for(const auto& Ladder:Sim.Ladders)
        {
            // The rail frame is inset from the face. Give its rungs a
            // smooth envelope so a hanging edge cannot snag between steps.
            const FVector Upright(0,0,Ladder.Height*.5);
            const FVector Centre=Ladder.Bottom-6.*Ladder.Inward+Upright;
            const FVector Span=Upright+Ladder.Inward.GetAbs()*6.+
                FVector::CrossProduct(Ladder.Inward,FVector::UpVector).GetAbs()*34.;
            AddSurface(FBox(Centre-Span,Centre+Span));
        }
    }
    static TSharedPtr<FOrraFlex> BindLimb(const FString& Name,const FOrraLimb& Limb)
    {
        const FString& Key=Limb.Key;
        const bool Hero=Name==TEXT("nell"), Master=Name==TEXT("vesper");
        const bool Doll=Name==TEXT("paper"), Vale=Name==TEXT("vale");
        bool Arm=Key.StartsWith(TEXT("arm")), Leg=Key.StartsWith(TEXT("leg"));
        bool Hem=Key==TEXT("skirt") && (Hero||Vale||Doll||Name==TEXT("caller")||Name==TEXT("knell"));
        bool Hair=Hero && Key==TEXT("head");
        bool Biped=Hero||Master||Doll||Name==TEXT("watch")||Name==TEXT("caller")||Name==TEXT("usher")||Name==TEXT("knell");
        const bool Face=(Hero||Master) && Key==TEXT("head");
        const bool Bodice=Hero && Key==TEXT("body");
        if(!(Bodice||Face||Hair||Hem||(Arm&&(Biped||Vale))||(Leg&&Biped)))return nullptr;
        auto Flex=MakeShared<FOrraFlex>();
        Flex->Expressive=Face;
        Flex->Corset=Bodice;
        Flex->Tailored=Hero && (Arm||Bodice);
        if(Hair || Hem)
        {
            Flex->Drapery=MakeUnique<FOrraDrape>();
            Flex->Drapery->Locks=Hair;
            Flex->Drapery->Scale=Vale?3.1:1.;
        }
        const double Sign=Key.EndsWith(TEXT("L"))?-1.:1.;
        Flex->Side=Sign;
        if(Hero && Arm)
        {
            auto Fit=MakeUnique<FOrraGloveBinding>();
            if(Fit->Load(Sign>0?1:0))
            {
                // NH01 replaces all three surfaces together. A different
                // hand mesh must keep its own wrist and palette throughout.
                TBitArray<> Seen(false,Fit->Points.Num());
                int32 Matched=0;
                bool Compatible=true;
                for(int32 SectionId=0;SectionId<Limb.Mesh->GetNumSections() && Compatible;++SectionId)
                {
                    const auto* Section=Limb.Mesh->GetProcMeshSection(SectionId);
                    if(!Section)continue;
                    for(const auto& V:Section->ProcVertexBuffer)
                    {
                        const uint8 Motion=uint8(V.UV1.X);
                        if(Motion==Sleeve || Motion==Cuff)continue;
                        const int32 Id=Fit->Find(V.Position);
                        if(Id==INDEX_NONE){Compatible=false;break;}
                        if(!Seen[Id]){Seen[Id]=true;++Matched;}
                    }
                }
                if(Compatible && Matched==Fit->Points.Num())
                {
                    UE_LOG(LogTemp,Display,TEXT("ORRA GLOVE: %s matched %d Night vertices"),*Key,Matched);
                    Flex->GloveSurface=FOrraGloveSurface::Attach(*Fit,Sign>0?1:0);
                    if(!Flex->GloveSurface)
                        UE_LOG(LogTemp,Warning,TEXT("ORRA GLOVE SURFACE: %s missing or unmatched, retained digit rig"),*Key);
                    Flex->Glove=MoveTemp(Fit);
                }
            }
        }
        if(Hair){Flex->Joint={-7,0,151-FOrraFace::HeadDrop};Flex->Tip={-12,0,134-FOrraFace::HeadDrop};}
        else if(Hem)
        {
            Flex->Joint=Vale?FVector(0,0,290):FVector(0,0,93);
            Flex->Tip=Flex->Joint*.64;
        }
        else if(Leg){Flex->Joint={1.2,Sign*8.8,49.3};Flex->Tip={-.8,Sign*8.8,10};}
        else if(Hero && Arm){Flex->Joint=NellElbow(Sign);Flex->Tip=NellWrist(Sign);}
        else if(Vale){Flex->Joint={-12,160*Sign,351}; Flex->Tip={154,202*Sign,283};}
        else if(Master){Flex->Joint={-4.7,26.9*Sign,107.3}; Flex->Tip={21.2,34*Sign,Sign<0?128.8:108.2};}
        else if(Name==TEXT("usher")){Flex->Joint={-14,48*Sign,128};Flex->Tip={23,47*Sign,82};}
        else if(Name==TEXT("knell") || Name==TEXT("caller"))
        {Flex->Joint={1,32*Sign,123};Flex->Tip={17,34*Sign,99};}
        else {Flex->Joint={-4.2,22.6*Sign,104.6};Flex->Tip={8.8,27.8*Sign,83.8};}
        const FVector A=Flex->Joint,B=Flex->Tip;
        if(Hero && Leg)
        {
            auto FootData=MakeUnique<FOrraFoot>();
            if(FootData->Read(Sign))Flex->FootRig=MoveTemp(FootData);
            else UE_LOG(LogTemp,Error,TEXT("ORRA FOOT: missing or incompatible NV01 for %s"),*Key);
        }
        if(Hero && (Arm || Leg))
            Flex->LimbResponse=MakeUnique<FOrraLimbResponse>(Arm,
                Arm?NellShoulder(Sign):FVector(0.,8.8*Sign,86.),A,B);
        TUniquePtr<FOrraLimbResponse> Fan[2];
        if(Bodice)for(int I=0;I<2;I++)
        {
            const double Sgn=I?1.:-1.;
            Fan[I]=MakeUnique<FOrraLimbResponse>(true,NellShoulder(Sgn),NellElbow(Sgn),NellWrist(Sgn));
        }
        auto Weight=[&](const FVector& P,uint8 Motion)->double
        {
            if(Bodice || Motion==Root || Motion==FOrraFace::EyeMotion)return 0;
            if(Hair)
            {
                const double Height=P.Z+FOrraFace::HeadDrop;
                if(Motion>=Lock)
                    return FMath::SmoothStep(0.,22.,157-Height)+FMath::SmoothStep(0.,24.,135-Height);
                double Free=FMath::Max(FMath::SmoothStep(2.,10.,-P.X),
                    FMath::SmoothStep(6.9,8.6,FMath::Abs(P.Y))*.65);
                return Free*(FMath::SmoothStep(0.,20.,153-Height)+FMath::SmoothStep(0.,23.,134-Height));
            }
            if(Hem)
            {
                const double H=1-P.Z/A.Z;
                return FMath::SmoothStep(.02,.42,H)+FMath::SmoothStep(.42,.85,H);
            }
            if(Face)return 0;
            if(Leg)
                return FMath::SmoothStep(-6.5,5.,A.Z-P.Z)+FMath::SmoothStep(-7.,3.,B.Z-P.Z);
            if(Hero && Motion==Cuff)return 1.;
            if(Master)
            {
                return FMath::SmoothStep(-1.,11.,P.X-A.X-(P.Z-A.Z)*.56)
                    +FMath::SmoothStep(-4.,4.,P.X-B.X);
            }
            if(Vale)
                return FMath::SmoothStep(-34.,39.,.51*(P.X-A.X)+A.Z-P.Z)+FMath::SmoothStep(-25.,26.,P.X-B.X);
            return FMath::SmoothStep(-5.,5.,A.Z-P.Z)+FMath::SmoothStep(-4.,4.,B.Z-P.Z);
        };
        // Split normals duplicate tread positions. Contact weighting must
        // not depend on how many triangles happen to meet at each seam.
        TSet<FVector> TreadSamples;
        for(int Slot=0;Slot<Limb.Mesh->GetNumSections();++Slot)
        {
            auto* Section=Limb.Mesh->GetProcMeshSection(Slot);
            if(!Section)continue;
            FStrip Strip; Strip.Slot=Slot;
            const auto& Rest=Section->ProcVertexBuffer;
            for(int i=0;i<Rest.Num();i++)
            {
                const auto& V=Rest[i];
                const uint8 Motion=Hero?uint8(V.UV1.X):0;
                if(Hero && Leg && V.Position.Z<6.8)
                    TreadSamples.Add(V.Position-Flex->Tip);
                if(Hair && Motion==Free)
                {
                    // The mandibular edge rises from the chin toward the
                    // ear. Let the nape twist over a longer span.
                    const double Jaw=FMath::Clamp(152.-.5*V.Position.X,148.,154.)-FOrraFace::HeadDrop;
                    const float W=float(1.-FMath::SmoothStep(142.2,Jaw,V.Position.Z));
                    if(W>0)Strip.Neck.Add({V.Position,V.Normal,V.Tangent.TangentX,i,W});
                    continue;
                }
                const int32 GloveIndex=Flex->Glove && Motion!=Sleeve && Motion!=Cuff?
                    Flex->Glove->Find(V.Position):INDEX_NONE;
                const uint8 Bin=GloveIndex!=INDEX_NONE?Flex->Glove->WristBin(GloveIndex):
                    uint8(FMath::RoundToInt(FMath::Clamp(Weight(V.Position,Motion),0.,2.)*96.));
                float Detail=0;
                const bool MovingFabric=Flex->LimbResponse &&
                    (Arm?Motion==Sleeve:Motion==Free && V.Position.Z>11.);
                if(MovingFabric)
                    Flex->LimbResponse->Bind(Strip.Tissue,i,V.Position,V.Normal,V.Tangent.TangentX);
                if(Bodice && V.Position.Z>104. && V.Position.Z<141.)
                    for(int K=0;K<2;K++)
                        Fan[K]->Bind(Strip.Girdle[K],i,V.Position,V.Normal,V.Tangent.TangentX,true);
                if(Bodice && Motion==Chain)
                    Detail=float(FMath::Sin(UE_PI*FMath::Clamp((FMath::Abs(V.Position.Y)-1.5)/11.5,0.,1.)));
                if(Bin || Detail || MovingFabric || (Hem && Motion>Root) || Bodice)
                {
                    auto& Bound=Strip.Bind.Add_GetRef(FBind{V.Position,V.Normal,V.Tangent.TangentX,i,Bin,Motion,Detail,GloveIndex,
                        Flex->Drapery?Flex->Drapery->Bind(V.Position+FVector(0,0,Hair?FOrraFace::HeadDrop:0),Motion):FOrraDrape::FSample{}});
                    if(Flex->FootRig && V.Position.Z<13.)
                        Bound.FootId=Flex->FootRig->Find(V.Position-Flex->Tip);
                    if(GloveIndex!=INDEX_NONE && Flex->GloveSurface)
                        Flex->GloveSurface->Evaluate(Sign>0?1:0,GloveIndex,0,0.,Bound.P,Bound.N,Bound.T);
                }
            }
            if(Face)Strip.Face.Bind(Name,Slot,Rest,Section->ProcIndexBuffer);
            if(Strip.Bind.IsEmpty() && Strip.Face.IsEmpty() && Strip.Neck.IsEmpty())continue;
            Strip.Points.Reserve(Rest.Num());Strip.Normal.Reserve(Rest.Num());Strip.Tangent.Reserve(Rest.Num());
            for(const auto& V:Rest){Strip.Points.Add(V.Position);Strip.Normal.Add(V.Normal);Strip.Tangent.Add(V.Tangent);}
            if(Hero && (Arm || Face) && FOrraLocalStrain::Supports(Limb.Mesh->GetMaterial(Slot)))
            {
                Strip.Strain=MakeShared<FOrraLocalStrain>();
                // The neutral hand can differ from the original cast mesh.
                if(Arm && Flex->GloveSurface)
                    for(const auto& V:Strip.Bind)Strip.Points[V.Index]=V.P;
            }
            Flex->Strips.Add(MoveTemp(Strip));
        }
        if(Flex->Glove)Flex->Glove->ReleaseLookup();
        Flex->Outsole=TreadSamples.Array();
        if(Flex->FootRig)
        {
            int32 Missing=0;
            for(const auto& Strip:Flex->Strips)for(const auto& Bound:Strip.Bind)
                if(Bound.P.Z<13. && Bound.FootId==INDEX_NONE)++Missing;
            for(const auto& V:Flex->Outsole)
            {
                const int32 Id=Flex->FootRig->Find(V);
                if(Id==INDEX_NONE)++Missing;
                Flex->FootRig->Samples.Add(Id);
            }
            if(Missing || Flex->Outsole.IsEmpty())
            {
                UE_LOG(LogTemp,Error,TEXT("ORRA FOOT: %s %d unbound boot samples"),*Key,Missing);
                Flex->FootRig.Reset();
            }
            else
            {
                Flex->FootRig->IDs.Empty();
                UE_LOG(LogTemp,Display,TEXT("ORRA FOOT: %s NV01 %d points, %d tread samples"),
                    *Key,Flex->FootRig->Skin.Num(),Flex->Outsole.Num());
            }
        }
        return Flex;
    }
    void Pose(UProceduralMeshComponent* Mesh,FQuat LocalJoint,FQuat LocalTip,float Time,float Effort,float Pain,float Gaze,float Breath,float Winded,bool ResetHistory,
              const FOrraLimbResponse* const* Arms=nullptr)
    {
        if(!First && FMath::Abs(Forefoot-LastForefoot)<.0001 && !Tailored && !LimbResponse && !Drapery && !Expressive && LocalJoint.Equals(LastJoint,.00024) && LocalTip.Equals(LastTip,.00024))return;
        LastJoint=LocalJoint; LastTip=LocalTip; LastForefoot=Forefoot; First=false;
        // Cache rotational blends once per weight, shared by positions, split
        // normals and tangents. The ankle follows the end of the calf.
        FQuat Orient[193];
        FVector Bias[193];
        FVector End=Joint+LocalJoint.RotateVector(Tip-Joint);
        for(int k=0;k<=96;k++)
        {
            const double Alpha=k/96.;
            Orient[k]=FQuat::Slerp(FQuat::Identity,LocalJoint,Alpha);
            Bias[k]=Joint-Orient[k].RotateVector(Joint);
            if(k)
            {
                Orient[96+k]=LocalJoint*FQuat::Slerp(FQuat::Identity,LocalTip,Alpha);
                Bias[96+k]=End-Orient[96+k].RotateVector(Tip);
            }
        }
        if(Drapery)Contact.LayOverLegs(*Drapery,Orient,Bias);
        if(Glove && Fingers)Glove->Prepare(*Fingers);
        const double SampleTime=GloveSurface && FMath::IsFinite(StudyFrame) && StudyFrame>0.f ?
            FMath::Clamp(double(StudyFrame),1.,double(FOrraGloveSurface::Frames-1)):0.;
        const int32 SampleFrame=int32(SampleTime);
        const double SampleAlpha=SampleTime-SampleFrame;
        const FVector Sway(.09+.15*Effort,.21*Gaze,-.072*FMath::Sin(3.28f*Time)-.11*Breath);
        const float Expansion=Breath*(1+.47f*Winded);
        FStrip* Mouth=nullptr;
        FStrip* Arch=nullptr;
        FStrip* Lids=nullptr;
        FStrip* Eyes=nullptr;
        FStrip* Skin=nullptr;
        FStrip* Lip=nullptr;
        // All live tissues must be solved without recorded controls before
        // the single vertex blend. Otherwise the take retains 1-(1-w)^2.
        const auto LiveAttention=Attention.LivePose();
        const float QuietWeight=Attention.Live?FMath::Clamp(Expression.Idle*(1-Pain),0.f,1.f):0.f;
        SolvedSkin.Reset();
        if(Expressive)for(auto& S:Strips)if(S.Night)
        {
            if(S.Night->Count==180487)Lids=&S;
            if(S.Night->Count==23647)Eyes=&S;
            if(S.Night->Count==95735)Skin=&S;
            if(S.Night->Count==68793)Lip=&S;
            if((&S==Skin || &S==Lip) && !S.Membrane)
            {
                S.Membrane=MakeShared<FOrraMembrane>();
                if(!S.Membrane->Bind(*S.Night))
                {
                    UE_LOG(LogTemp,Error,TEXT("ORRA MEMBRANE bind failed for %d"),S.Night->Count);
                    FPlatformMisc::RequestExitWithStatus(false,1);
                    return;
                }
                UE_LOG(LogTemp,Display,TEXT("ORRA MEMBRANE bound %d points of %d"),S.Membrane->Points.Num(),S.Night->Count);
            }
        }
        if((Skin!=nullptr)!=(Lip!=nullptr))
        {
            UE_LOG(LogTemp,Error,TEXT("ORRA MEMBRANE incomplete complexion / lip pair"));
            FPlatformMisc::RequestExitWithStatus(false,1);
            return;
        }
        // Pose lids before eyes and cheek before the lip seam, independently
        // of material order. Keep the mesh slots and publish each once.
        const bool Reverse=Lids && Eyes && Eyes<Lids;
        const bool ReverseLip=Skin && Lip && Lip<Skin;
        for(auto& Item:Strips)
        {
            FStrip& Strip=Reverse && &Item==Eyes?*Lids:Reverse && &Item==Lids?*Eyes:
                ReverseLip && &Item==Lip?*Skin:ReverseLip && &Item==Skin?*Lip:Item;
            // Night attaches after BindLimb and installs the neutral head.
            if(Strip.Strain && Strip.Strain->UV.IsEmpty())
            {
                const auto& Section=*Mesh->GetProcMeshSection(Strip.Slot);
                Strip.Strain->Bind(Section,Strip.Points,&Strip==Skin || &Strip==Lip);
                if(&Strip==Skin && Mesh->GetMaterial(Strip.Slot)->GetBaseMaterial()->GetFName()==TEXT("M_NellFace"))
                    Strip.Strain->BindOrbit(Section,Strip.Points);
                if(GloveSurface && Mesh->GetMaterial(Strip.Slot)->GetBaseMaterial()->GetFName()==TEXT("M_HandSkin"))
                {
                    Strip.Folds=MakeShared<FOrraKnuckle>();
                    if(!Strip.Folds->Bind(Mesh,Strip.Slot,Strip.Bind,Side>0))
                    {
                        UE_LOG(LogTemp,Error,TEXT("ORRA HINGE incompatible digit data"));
                        FPlatformMisc::RequestExitWithStatus(false,1);
                        return;
                    }
                }
            }
            int32 NextTissue=0,NextFan[2]{};
            for(const auto& V:Strip.Bind)
            {
                FQuat Q=Orient[V.Bin];
                FVector P=V.P;
                if(Strip.Tissue.IsValidIndex(NextTissue) && Strip.Tissue[NextTissue].Index==V.Index)
                    LimbResponse->Apply(Strip.Tissue[NextTissue++],P,Q);
                FVector SurfaceNormal=V.N,SurfaceTangent=V.T;
                if(!LoadedTread.IsEmpty() && FootRig && V.FootId!=INDEX_NONE)
                    P=Tip+FootRig->Deform(P-Tip,V.FootId,&SurfaceNormal,&SurfaceTangent);
                if(Corset)
                {
                    // Stays constrain the lower abdomen. Ease out toward
                    // the lower ribs and up under the clavicles, carrying
                    // the placket, lapels, brooch and chains with the cloth.
                    const double Rise=Expansion*FMath::SmoothStep(106.,128.,P.Z)*
                        (Column?Column->BreathAt(V.P.Z):1.);
                    const double Rib=Expansion*FMath::SmoothStep(106.,119.,P.Z)*
                        (1-FMath::SmoothStep(128.,142.,P.Z));
                    P.X+=Rib*(.11+.034*P.X);
                    P.Y+=Rib*.021*P.Y;
                    P.Z+=.51*Rise;
                }
                if(V.GloveIndex!=INDEX_NONE && Fingers)
                {
                    if(SampleFrame)
                    {
                        // Only the tangent needs the procedural finger turn.
                        // NP01 already contains the deformed hand and the
                        // palm-to-sleeve normal transfer. Apply wrist once.
                        FQuat FingerTurn=FQuat::Identity;
                        Glove->Apply(V.GloveIndex,*Fingers,P,FingerTurn);
                        SurfaceTangent=FingerTurn.RotateVector(SurfaceTangent);
                        GloveSurface->Evaluate(Side>0?1:0,V.GloveIndex,SampleFrame,SampleAlpha,
                            P,SurfaceNormal,SurfaceTangent);
                        if(Strip.Folds)P+=Strip.Folds->RecoverCore(V.Index,
                            GloveSurface->Direction[Side>0?1:0],SampleFrame,SampleAlpha);
                    }
                    else Glove->Apply(V.GloveIndex,*Fingers,P,Q);
                }
                else if(!Drapery && V.Motion==Chain)P+=Sway*V.Detail;
                if(Corset && Column)
                {
                    FQuat FanQ=FQuat::Identity;
                    if(Arms)for(int K=0;K<2;K++)
                    {
                        const auto& Samples=Strip.Girdle[K];
                        if(Samples.IsValidIndex(NextFan[K]) && Samples[NextFan[K]].Index==V.Index)
                            Arms[K]->Apply(Samples[NextFan[K]++],P,FanQ);
                    }
                    Column->Skin(V.P.Z,P,Q);
                    Q=Q*FanQ;
                    if(Yoke)P=Yoke->Deform(P,V.P,V.Yoke);
                }
                else if(Corset && V.P.Z<129.)
                {
                    // Change basis continuously from hip to rib cage. The
                    // lower edge follows the skirt even as the sternum turns.
                    const FVector Centre(0,0,SpineHeight);
                    const double W=1.-FMath::SmoothStep(107.,129.,V.P.Z);
                    Q=FQuat::FastLerp(FQuat::Identity,BeltInChest,W).GetNormalized();
                    P=Centre+Q.RotateVector(P-Centre);
                }
                Strip.Points[V.Index]=Orient[V.Bin].RotateVector(P)+Bias[V.Bin];
                if(Drapery)
                {
                    Strip.Points[V.Index]+=Drapery->Offset(V.Sample,
                        Contact.Pressure.IsEmpty()?nullptr:Contact.Pressure.GetData());
                    Contact.Resolve(Strip.Points[V.Index]);
                    if(!Contact.Pressure.IsEmpty() && V.Sample.Layer!=FOrraDrape::Bow)
                        Q=Contact.NormalTurn(V.Sample)*Q;
                    else if(Drapery->HairFrame)Q=Drapery->HairTurn(V.Sample)*Q;
                }
                Strip.Normal[V.Index]=Q.RotateVector(SurfaceNormal);
                Strip.Tangent[V.Index].TangentX=Q.RotateVector(SurfaceTangent);
            }
            if(!Strip.Weave.Edges.IsEmpty())Strip.Weave.Apply(Strip.Points,Strip.Normal,Strip.Tangent);
            // A rigid Night carrier has no pose data after the moving hairs
            // have been extracted. Its static triangles are already resident.
            if(Fibres && Strip.Points.Num()==416322 && Strip.Bind.IsEmpty() &&
                Strip.Neck.IsEmpty() && !Strip.Night && !Strip.Strain)continue;
            for(const auto& V:Strip.Neck)Strip.Points[V.Index]=V.P;
            const float Recorded=Strip.Night?FMath::Clamp(Attention.FaceTrack,0.f,1.f):0.f;
            if(Strip.Night)Strip.Night->ResetPoints(Strip.Points);
            if(Expressive && Recorded<1.f)Strip.Face.Pose(Strip.Slot,Strip.Points,Strip.Normal,Strip.Tangent,Time,Effort,Pain,Gaze,Breath,Strip.Night?LiveAttention:Attention,Expression);
            if(Strip.Membrane && Recorded<1.f)
            {
                // NP01 already includes this response. Apply it only to
                // live expressions, before mixing in the evaluated take.
                if(&Strip==Skin)
                {
                    Strip.Membrane->Pose(Strip.Points);
                    // Gather the seam before the neck and recorded pose
                    // change it. The lip consumes these rows in bind order.
                    const auto& Rows=Lip->Membrane->BorderRows;
                    SolvedSkin.SetNumUninitialized(Rows.Num());
                    for(int32 J=0;J<Rows.Num();++J)SolvedSkin[J]=Strip.Points[Rows[J]];
                }
                else
                {
                    check(!SolvedSkin.IsEmpty());
                    Strip.Membrane->Pose(Strip.Points,&SolvedSkin);
                }
            }
            if(Strip.Night)
            {
                if(Attention.Live && Recorded<1.f)
                    Strip.Face.Listen(*Strip.Night,Strip.Points,LiveAttention,QuietWeight,Expression);
                Strip.Night->Pose(Attention.Frame,Recorded,Strip.Points,Strip.Normal,Strip.Tangent,
                    (&Strip==Skin || &Strip==Lip)?Cushion:FVector::ZeroVector);
            }
            for(const auto& V:Strip.Neck)
            {
                // Blend around the neck axis instead of shrinking the
                // throat by interpolating two rotated positions.
                FQuat Q=FQuat::FastLerp(FQuat::Identity,CollarRotation,V.Weight).GetNormalized();
                FVector& Point=Strip.Points[V.Index];
                if(Cervical && Strip.Night && Strip.Night->HasNeck())
                    Strip.Night->WarpNeck(*Cervical,V.Index,NeckRoot,CollarOffset,Point,Q);
                else if(Cervical)Cervical->Warp(V.Weight,NeckRoot,CollarOffset,Point,Q);
                else Point=NeckRoot+CollarOffset*V.Weight+Q.RotateVector(Point-NeckRoot);
                Strip.Normal[V.Index]=Q.RotateVector(Strip.Night?Strip.Normal[V.Index]:V.N);
                Strip.Tangent[V.Index].TangentX=Q.RotateVector(Strip.Night?Strip.Tangent[V.Index].TangentX:V.T);
            }
            if(Strip.Night)Strip.Velocity.Capture(Mesh,Strip.Slot,Strip.Points,ResetHistory,Strip.Night->Count==180487);
            if(Strip.Night && Strip.Night->Count==68793)Mouth=&Strip;
            if(Strip.Night && Strip.Night->Count==4242){Arch=&Strip;continue;}
            if(Yoke && Column)Yoke->Apply(Mesh,Strip);
            if(NightSkirt)NightSkirt->Apply(Strip);
            if(Contact.Enabled)Strip.SetDye(Contact.Fabric);
            if(&Strip==Eyes && Lids)
            {
                if(!LidShadow)
                {
                    LidShadow=MakeUnique<FOrraLidShadow>();
                    if(!LidShadow->Bind(*Lids->Night,*Mesh->GetProcMeshSection(Strip.Slot)))
                    {
                        UE_LOG(LogTemp,Error,TEXT("ORRA LIDS incompatible wet margins"));
                        FPlatformMisc::RequestExitWithStatus(false,1);
                        return;
                    }
                    else UE_LOG(LogTemp,Display,TEXT("ORRA LIDS 4 x 41 moving stations, %d ocular samples"),LidShadow->UV.Num());
                }
                LidShadow->Pose(Lids->Points,Strip.Points,Strip.Normal,Strip.Tangent,Mesh->GetMaterial(Strip.Slot),Time,ResetHistory);
                // Keep the original UV0 registration. UV1.x describes pupil
                // size, independently of UV1.y occlusion and UV2 lid margins.
                for(FVector2D& Pair:LidShadow->UV)Pair.X=Attention.PupilRadius;
                Mesh->UpdateMeshSection(Strip.Slot,Strip.Points,Strip.Normal,{},LidShadow->UV,
                    LidShadow->MarginGaps,Strip.Velocity.Packed,Strip.DampDye,Strip.Tangent);
                if(FParse::Param(FCommandLine::Get(),TEXT("YardFilm")))
                {
                    const auto& EyeRows=Mesh->GetProcMeshSection(Strip.Slot)->ProcVertexBuffer;
                    const auto& A=EyeRows[LidShadow->Pupil[0]];
                    const auto& B=EyeRows[LidShadow->Pupil[1]];
                    UE_LOG(LogTemp,Display,TEXT("YARD_PUPIL %.5f %.5f %.5f %.5f"),
                        Attention.RetinalLight,Attention.PupilRadius,A.UV1.X,B.UV1.X);
                }
            }
            else if(Strip.Strain)
            {
                Strip.Strain->Pose(Strip.Points);
                if(!Strip.Strain->OrbitUV.IsEmpty())
                {
                    Strip.Strain->PoseOrbit(Strip.Points,Strip.Normal);
                    Strip.Strain->Perfuse(Time,ResetHistory,SkinClimate);
                    // YardFinish has set the rain, airborne dust and override
                    // channels for this draw. Replace only the exertion drive.
                    if(SkinClimate.LastTime>=0.f)
                        if(auto* FaceMaterial=Cast<UMaterialInstanceDynamic>(Mesh->GetMaterial(Strip.Slot)))
                        {
                            static const FName ExposureName(TEXT("YardExposure"));
                            FLinearColor Exposure=FaceMaterial->K2_GetVectorParameterValue(ExposureName);
                            Exposure.G=SkinClimate.Film();
                            FaceMaterial->SetVectorParameterValue(ExposureName,Exposure);
                        }
                }
                if(Strip.Folds)
                    Strip.Folds->Pose(Mesh,Strip.Slot,Strip.Points,Strip.Normal,Strip.Tangent,Strip.Strain->UV,SampleTime,Time);
                else Mesh->UpdateMeshSection(Strip.Slot,Strip.Points,Strip.Normal,{},Strip.Strain->UV,
                    Strip.Strain->OrbitUV,Strip.Velocity.Packed,Strip.DampDye,Strip.Tangent);
                if(&Strip==Skin && FParse::Param(FCommandLine::Get(),TEXT("YardFilm")))
                {
                    const auto& Rows=Mesh->GetProcMeshSection(Strip.Slot)->ProcVertexBuffer;
                    double MinFlow=1., MaxFlow=-1., ErrorUV=0.;
                    for(int32 I=0;I<Strip.Strain->OrbitUV.Num();I+=37)
                    {
                        const double Flow=Rows[I].UV2.X;
                        MinFlow=FMath::Min(MinFlow,Flow);
                        MaxFlow=FMath::Max(MaxFlow,Flow);
                        ErrorUV=FMath::Max(ErrorUV,FMath::Abs(Flow-Strip.Strain->OrbitUV[I].X));
                    }
                    UE_LOG(LogTemp,Display,TEXT("YARD_PERFUSION %.6f %.6f %.8f"),MinFlow,MaxFlow,ErrorUV);
                    UE_LOG(LogTemp,Display,TEXT("YARD_SWEAT %.6f %.6f %.6f %.6f %.6f %.6f"),
                        Time,SkinClimate.Forehead,SkinClimate.Nose,SkinClimate.Cheek,SkinClimate.Chin,SkinClimate.Film());
                }
            }
            else Mesh->UpdateMeshSection(Strip.Slot,Strip.Points,Strip.Normal,
                {},{},{},Strip.Velocity.Packed,Strip.DampDye,Strip.Tangent);
            if(Recorded>=.99999f && FParse::Param(FCommandLine::Get(),TEXT("YardFilm")))
            {
                const int Count=Strip.Night->Count;
                const int V=Count==95735?70683:Count==68793?34000:Count==180487?20672:Count==23647?18320:-1;
                const FProcMeshSection* Published=Mesh->GetProcMeshSection(Strip.Slot);
                if(Published && &Strip==Skin && Strip.Strain)
                {
                    int Active=0;
                    double Weight=0., Drift=0.;
                    for(const auto& Corner:Strip.Strain->SocketCorners)
                    {
                        const auto& Out=Published->ProcVertexBuffer[Corner.X];
                        const double Fold=Out.UV2.Y;
                        Active+=Fold>.05;
                        Weight+=Fold;
                        Drift=FMath::Max(Drift,FMath::Abs(Fold-Strip.Strain->OrbitUV[Corner.X].Y));
                        Drift=FMath::Max(Drift,FMath::Abs(double(Out.UV1.Y)-Strip.Strain->UV[Corner.X].Y));
                    }
                    UE_LOG(LogTemp,Display,TEXT("YARD_ORBIT %.5f %d %d %.6f %.8f"),
                        Attention.Frame,Strip.Strain->SocketCorners.Num(),Active,Weight,Drift);
                }
                if(Published && Published->ProcVertexBuffer.IsValidIndex(V))
                {
                    const auto& P=Published->ProcVertexBuffer[V].Position;
                    UE_LOG(LogTemp,Display,TEXT("YARD_FINAL %.5f %d %d %.5f %.5f %.5f"),Attention.Frame,Count,V,P.X,P.Y,P.Z);
                }
            }
            if(!Strip.LastWet)Strip.DampDye.Reset();
        }
        if(Arch)
        {
            if(Mouth)
            {
                if(!LabialShadow)LabialShadow=MakeUnique<FOrraLabialShadow>();
                LabialShadow->Apply(Mouth->Points,*Mesh->GetProcMeshSection(Arch->Slot),Arch->Points);
            }
            Mesh->UpdateMeshSection(Arch->Slot,Arch->Points,Arch->Normal,{},{},{},Arch->Velocity.Packed,
                LabialShadow?LabialShadow->Shade:Arch->DampDye,Arch->Tangent);
        }
        if(Tongue)
        {
            auto Oral=Attention;
            if(Attention.Live)
            {
                Oral.Part=Expression.Mouth(Attention.Part);
                Oral.FaceTrack=FMath::Lerp(QuietWeight*(1-Expression.SealLips),1.f,Attention.FaceTrack);
            }
            const float TipBefore=Tongue->Tip;
            if(Attention.Live)Tongue->Tip+=Expression.TongueLift*(1-Attention.FaceTrack);
            Tongue->Pose(Mesh,Oral,ResetHistory);
            Tongue->Tip=TipBefore;
        }
        if(Fibres && Drapery && Drapery->Night)Fibres->Pose(Mesh,*Drapery->Night,ResetHistory);
        CollarRotation=FQuat::Identity;
        CollarOffset=FVector::ZeroVector;
        BeltInChest=FQuat::Identity;
        Column=nullptr;
    }
};
