#pragma once
#include "OrraResponse.h"
#include "OrraSim.h"
#include "OrraMuscleData.h"
#include "OrraMotor.h"
#include "OrraSpine.h"

// Nell's garment correctives in the fitted bind frame. As in
// Art/nell_load.py::supports, each muscle shortens towards its origin and
// grows radially. Distances are in centimetres. No bone length changes.
struct FOrraLimbResponse
{
    static constexpr int ArmGroups=OrraMuscle::SCM-OrraMuscle::Biceps;
    static constexpr int LegGroups=OrraMuscle::Biceps-OrraMuscle::GluteMax;
    static constexpr int MaxGroups=ArmGroups>LegGroups?ArmGroups:LegGroups;
    enum EChannel { Gather, Shear, Cap, FirstMuscle, Count=FirstMuscle+MaxGroups };
    enum class EFrame { Waist, Lumbar03, Thoracic09, Thoracic04, Cervical03, Collar, Upper, Lower, Tip };
    // Bone heads in the exported lumbar-to-sternum chain. The latissimus
    // starts on the first lumbar link, at the same joint as the pelvis.
    static constexpr int LinkIndex(EFrame Frame)
    {
        return Frame==EFrame::Lumbar03?2:Frame==EFrame::Thoracic09?8:Frame==EFrame::Thoracic04?13:Frame==EFrame::Cervical03?17:0;
    }
    struct FRegion
    {
        FVector Centre, Wide, Deep, Along;
        double Flesh;
        double Influence(const FVector& P) const
        {
            const FVector V=P-Centre;
            const double X=V|Wide,Y=V|Deep,Z=V|Along;
            const double D=X*X+Y*Y+Z*Z;
            return D<9.?Flesh*(FMath::Exp(-D)-.000123409804):0.;
        }
    };
    struct FPath
    {
        FVector A,B;
        EFrame From,To;
        double Rest,Ratio=1.;
        TArray<FRegion> Regions;
        double Weight(const FVector& P) const
        {
            double Sum=0.;
            for(const auto& Region:Regions)Sum+=Region.Influence(P);
            return Sum/(1.+Sum);
        }
    };
    struct FSupport
    {
        FQuat Body=FQuat::Identity, Collar=FQuat::Identity;
        double Pad=0.;
        FTransform Waist=FTransform::Identity, Lumbar03=FTransform::Identity, Thoracic09=FTransform::Identity, Thoracic04=FTransform::Identity;
        FTransform Cervical03=FTransform::Identity;

        const FTransform& Anchor(EFrame Frame) const
        {
            if(Frame==EFrame::Cervical03)return Cervical03;
            return Frame==EFrame::Lumbar03?Lumbar03:Frame==EFrame::Thoracic09?Thoracic09:Frame==EFrame::Thoracic04?Thoracic04:Waist;
        }
        void SetColumn(const Orra::FYardSpine& Column,const FQuat& Frame,const FVector& Pivot)
        {
            // Use the same centreline as YARD_AXIS, even when the limb
            // draws before the bodice. The correction belongs to the bone
            // centre, not to the displaced surface of the garment.
            const FVector Base(0,0,Orra::FYardSpine::Base);
            const FQuat Chest=Frame*Column.Sternum;
            auto Bone=[&](EFrame Site)
            {
                const FVector Bind=Base+Orra::FYardSpine::RestAt(LinkIndex(Site));
                FVector Axis=Bind;
                FQuat Skin;
                Column.Skin(Bind.Z,Axis,Skin);
                const FVector At=Pivot+Chest.RotateVector(Axis-Base);
                const FQuat Q=(Chest*Skin).GetNormalized();
                return FTransform(Q,At-Q.RotateVector(Bind));
            };
            Waist=Bone(EFrame::Waist);
            Lumbar03=Bone(EFrame::Lumbar03);
            Thoracic09=Bone(EFrame::Thoracic09);
            Thoracic04=Bone(EFrame::Thoracic04);
            const FTransform C7=Bone(EFrame::Cervical03);
            const FVector Bind=Base+Orra::FYardSpine::RestAt(17);
            const FQuat Q=(C7.GetRotation()*Column.Cervical03.GetRotation()).GetNormalized();
            const FVector At=C7.TransformPosition(Bind+Column.Cervical03.GetTranslation());
            Cervical03=FTransform(Q,At-Q.RotateVector(Bind));
        }
    };
    struct FSample
    {
        int32 Index;
        FVector3f Delta[Count], Spin[Count];
    };
    struct FField
    {
        FVector D[Count];
        FField(){for(auto& V:D)V=FVector::ZeroVector;}
    };
    bool Arm, Ready=false;
    int32 Side, FirstGroup, Groups;
    FPath Path[MaxGroups];
    FVector Root, Hinge, End;
    FQuat PreviousBasis=FQuat::Identity, PreviousTip=FQuat::Identity;
    FVector PreviousEnd=FVector::ZeroVector;
    double PreviousFlex=0.;
    Orra::FResponse Drive[Count];
    Orra::FMotorUnit Motor[MaxGroups];

    FOrraLimbResponse(bool IsArm,FVector A,FVector B,FVector C)
        : Arm(IsArm),Side(A.Y<0.?0:1),FirstGroup(IsArm?OrraMuscle::Biceps:OrraMuscle::GluteMax),
          Groups(IsArm?ArmGroups:LegGroups),Root(A),Hinge(B),End(C)
    {
        // Night has asymmetric bent limbs. Register each attachment in
        // its own segment, preserving radial distances in centimetres.
        const FVector* J=OrraMuscle::Joint[Side]+(Arm?0:3);
        const FQuat Proximal=FQuat::FindBetweenVectors(J[1]-J[0],Hinge-Root);
        const FQuat Distal=FQuat::FindBetweenVectors(J[2]-J[1],End-Hinge);
        auto Fit=[&](const FVector& P,EFrame Frame)
        {
            if(Frame==EFrame::Upper)return Root+Proximal.RotateVector(P-J[0]);
            if(Frame==EFrame::Lower)return Hinge+Distal.RotateVector(P-J[1]);
            if(Frame==EFrame::Tip)
            {
                const FVector Offset=P-J[2];
                if(Arm)return End+Distal.RotateVector(Offset);
                const auto* Axes=OrraMuscle::Sole[Side];
                return End+FVector(Offset|Axes[0],Offset|Axes[1],Offset|Axes[2]);
            }
            if(Frame==EFrame::Collar)return Root+P-J[0];
            const int Index=LinkIndex(Frame);
            if(Frame==EFrame::Cervical03)
            {
                const auto* Neck=OrraAxial::Neck;
                const FVector Fitted=Neck[4]+(FVector(2.5,0,10.9)-Neck[8])*(Neck[4].Z/Neck[8].Z);
                return FVector(0,0,Orra::FYardSpine::Top)+Fitted+P-OrraAxial::Spine[17]-Neck[4];
            }
            return FVector(0,0,Orra::FYardSpine::Base)+Orra::FYardSpine::RestAt(Index)+
                (P-OrraAxial::Spine[Index]);
        };
        for(int I=0;I<Groups;++I)
        {
            const int G=FirstGroup+I;
            FPath& L=Path[I];
            L.From=EFrame::Waist;
            L.To=EFrame::Upper;
            switch(G)
            {
            case OrraMuscle::Iliopsoas: L.From=EFrame::Lumbar03; break;
            case OrraMuscle::Latissimus: L.From=EFrame::Waist; break;
            case OrraMuscle::Vastus: L.From=EFrame::Upper; L.To=EFrame::Lower; break;
            case OrraMuscle::Gracilis:
            case OrraMuscle::Sartorius:
            case OrraMuscle::TFL:
            case OrraMuscle::Hamstring: L.To=EFrame::Lower; break;
            case OrraMuscle::Calf:
            case OrraMuscle::Forearm: L.From=EFrame::Upper; L.To=EFrame::Tip; break;
            case OrraMuscle::Brachialis: L.From=EFrame::Upper; L.To=EFrame::Lower; break;
            case OrraMuscle::Levator: L.From=EFrame::Cervical03; L.To=EFrame::Collar; break;
            case OrraMuscle::Rhomboid: L.From=EFrame::Thoracic04; L.To=EFrame::Collar; break;
            case OrraMuscle::Infraspinatus:
            case OrraMuscle::Supraspinatus:
            case OrraMuscle::Subscapularis:
            case OrraMuscle::Coracobrachialis: L.From=EFrame::Collar; break;
            case OrraMuscle::Biceps:
            case OrraMuscle::Triceps: L.From=EFrame::Collar; L.To=EFrame::Lower; break;
            case OrraMuscle::Deltoid: L.From=EFrame::Collar; break;
            case OrraMuscle::RectusFemoris: L.To=EFrame::Lower; break;
            case OrraMuscle::TibPosterior:
            case OrraMuscle::Fibularis:
            case OrraMuscle::Tibialis: L.From=EFrame::Lower; L.To=EFrame::Tip; break;
            case OrraMuscle::Pectoral: L.From=EFrame::Thoracic09; break;
            case OrraMuscle::Trapezius:
            case OrraMuscle::PecMinor:
            case OrraMuscle::Serratus: L.From=EFrame::Thoracic09; L.To=EFrame::Collar; break;
            }
            const auto& Span=OrraMuscle::Limb[G][Side];
            L.A=Fit(Span.A,L.From);
            L.B=Fit(Span.B,L.To);
            L.Rest=(L.B-L.A).Size();
            const auto Range=OrraMuscle::Slices[UE_ARRAY_COUNT(OrraMuscle::Axial)+2*G+Side];
            const FQuat Turn=FQuat::FindBetweenVectors(Span.B-Span.A,L.B-L.A);
            for(int K=Range.First;K<Range.Stop;K++)
            {
                // Fit the centres and local principal axes together. A
                // padded falloff lets muscle displacement reach the cloth.
                const auto& S=OrraMuscle::Sections[K];
                const FVector Offset=S.Centre-Span.A;
                const double U=(Offset|(Span.B-Span.A))/(Span.Rest*Span.Rest);
                const FVector Centre=L.A+Turn.RotateVector(Offset-U*(Span.B-Span.A))+U*(L.B-L.A);
                auto Axis=[&](FVector V,double Padding)
                {
                    return Turn.RotateVector(V.GetSafeNormal())/(V.Size()+Padding);
                };
                const FVector Normal=(S.Wide^S.Deep).GetSafeNormal();
                const double Amplitude=FMath::Clamp(S.Deep.Size()/1.4,.18,1.6);
                L.Regions.Add(FRegion{Centre,Axis(S.Wide,2.7),Axis(S.Deep,3.2),
                    Axis(Normal*FMath::Max(.15,FMath::Abs(S.Along|Normal)),2.1),S.Flesh*Amplitude});
            }
            if(!(L.Rest>1. && !L.Regions.IsEmpty() && FMath::Abs((Span.B-Span.A).Size()-Span.Rest)<.001))
                UE_LOG(LogTemp,Fatal,TEXT("Invalid Night muscle path %d for side %d"),G,Side);
        }
    }

    FField Field(const FVector& P,bool Body=false) const
    {
        FField Out;
        if(Body)
        {
            const double Height=FMath::SmoothStep(104.,118.,P.Z)*(1.-FMath::SmoothStep(135.,141.,P.Z));
            const double Mask=Height*FMath::SmoothStep(-2.,2.,Side?P.Y:-P.Y);
            if(Mask<=0.)return Out;
            const FVector Normal=FVector(P.X+1.,P.Y*.63,0.).GetSafeNormal();
            for(int G=OrraMuscle::Latissimus;G<=OrraMuscle::Trapezius;G++)
            {
                const int I=G-FirstGroup;
                const auto& MusclePath=Path[I];
                const FVector Pull=(MusclePath.A-MusclePath.B)/MusclePath.Rest;
                Out.D[FirstMuscle+I]=(.18*Normal+.075*Pull)*(Mask*MusclePath.Weight(P));
            }
            return Out;
        }
        auto Bell=[](double X){return FMath::Exp(-X*X);};
        auto Ramp=[](double A,double B,double X){return FMath::SmoothStep(A,B,X);};
        // Project onto each fitted bone rather than using vertical rings.
        // Fitted elbow, wrist, knee and ankle masks meet at their seams.
        for(int Bone=0;Bone<2;Bone++)
        {
            const FVector A=Bone?Hinge:Root, V=Bone?End-Hinge:Hinge-Root;
            const double U=((P-A)|V)/V.SizeSquared();
            if(U<=0. || U>=1.)continue;
            const FVector Axis=V.GetSafeNormal();
            const FVector Radius=P-A-V*U;
            const double R=Radius.Size();
            const FVector Radial=Radius/FMath::Max(R,.1);
            const double Envelope=Bell((U-(Bone?.32:.61))/.27)*Ramp(0.,.2,U)*
                (1.-Ramp(.79,1.,U))*(1.-Ramp(5.,Arm?8.2:10.5,R));
            const double Fold=Arm?.047*FMath::Sin(52.*U+.47*P.X):0.;
            // Partition Blender's cloth envelope between nearby muscle
            // spans. Bound the total even when opposing muscles co-contract.
            const double Free=Bone?(Arm?Ramp(100.,105.,P.Z):Ramp(26.,33.,P.Z)):1.;
            const double Shoulder=Arm && !Bone?Bell((U-.23)/.14)*Ramp(0.,.12,U)*
                (1.-Ramp(.30,.42,U))*Ramp(2.5,5.,R):0.;
            if(Shoulder>0.)Out.D[Cap]=FVector(-.32,0.,-.09)*Shoulder;
            const int Distal=(Arm?OrraMuscle::Forearm:OrraMuscle::Fibularis)-FirstGroup;
            const int Start=Bone?Distal:0, Stop=Bone?Groups:Distal;
            double Sum=0.;
            for(int I=Start;I<Stop;++I)
            {
                const FPath& L=Path[I];
                const FVector Line=(L.B-L.A)/L.Rest;
                const double W=L.Weight(P);
                Sum+=W;
                const bool Girdle=Arm && I>=OrraMuscle::Deltoid-FirstGroup && I<=OrraMuscle::Trapezius-FirstGroup && !Bone;
                const double Mask=Girdle?FMath::Max(Envelope,.7*Shoulder):Envelope;
                Out.D[FirstMuscle+I]=(Radial*(.21+Fold)-(.7*Axis+.3*Line)*.165)*(W*Free*Mask);
            }
            for(int I=Start;I<Stop;++I)Out.D[FirstMuscle+I]/=FMath::Max(Sum,.28);
        }
        // Short folds collect in the crook. The opposing side draws taut.
        // The two phases shift the valley along the sleeve as it unloads.
        const double Z=P.Z-Hinge.Z;
        const FVector Radial=FVector(P.X-Hinge.X,P.Y-Hinge.Y,0.).GetSafeNormal();
        const double Inner=(Arm?1.:-1.)*Radial.X;
        const double Band=Bell(Z/(Arm?5.5:6.))*Ramp(Arm?99.:35.,Arm?104.:42.,P.Z);
        const double Phase=(Arm?1.62:1.02)*Z+.33*P.X+.27*(P.Y-Hinge.Y);
        const double Pleat=Band*(.35+.65*Ramp(-.35,.85,Inner))*(Arm?.235:.14);
        Out.D[Gather]=Radial*(Pleat*FMath::Sin(Phase)-Band*.075*Inner)
            -FVector::UpVector*(Band*Inner*Z*.065);
        Out.D[Shear]=Radial*(.72*Pleat*FMath::Cos(Phase));
        if(!Arm && P.Z<25.)
        {
            // Buckle the heel-side leather above the ankle. Keep the
            // lacing, toe hinge and collision samples on their exact last.
            const double Shaft=Ramp(11.,14.,P.Z)*(1.-Ramp(19.,24.,P.Z))*(1.-Ramp(-1.,3.,P.X));
            Out.D[Cap]=Radial*(.12*Shaft*FMath::Sin(1.95*P.Z+.43*P.Y));
        }
        return Out;
    }

    // Different triangles can split a seam into several normals. Bake the
    // same positional offset for each split, but turn each tangent frame
    // using its own directional derivatives. No per-frame mesh adjacency.
    void Bind(TArray<FSample>& Samples,int32 Index,const FVector& P,const FVector& N,const FVector& T,bool Body=false) const
    {
        const FField Basis=Field(P,Body);
        double Peak=0.;
        for(const auto& D:Basis.D)Peak=FMath::Max(Peak,D.SizeSquared());
        if(Peak<1.e-8)return;
        const FVector B=(N^T).GetSafeNormal();
        constexpr double H=.04;
        const FField TN=Field(P-T*H,Body),TP=Field(P+T*H,Body),BN=Field(P-B*H,Body),BP=Field(P+B*H,Body);
        FSample& S=Samples.AddDefaulted_GetRef();
        S.Index=Index;
        for(int K=0;K<Count;++K)
        {
            const FVector DT=(TP.D[K]-TN.D[K])/(2.*H);
            const FVector DB=(BP.D[K]-BN.D[K])/(2.*H);
            S.Delta[K]=FVector3f(Basis.D[K]);
            S.Spin[K]=FVector3f(T*(N|DB)-B*(N|DT)+N*(B|DT));
        }
    }

    static float Load(int Group,double Tension)
    {
        // Fixed, rounded nominal loads in N from the bilateral reference
        // fit. Re-exporting bigger bellies must not divide out their force.
        static constexpr double NominalN[]={1560.,840.,1080.,650.,3550.,1460.,490.,512.,95.,74.,251.,63.,241.,190.,220.,2560.,
            200.,620.,620.,280.,360.,360.,61.,247.,309.,352.,182.,65.,290.,275.,45.,1180.};
        static_assert(UE_ARRAY_COUNT(NominalN)==OrraMuscle::SCM);
        return float(FMath::Clamp(Tension/NominalN[Group],0.,1.));
    }

    void Step(const FOrraSim& Sim,float Dt,bool Cut,const FVector& PivotAt,
        const FQuat& Basis,const FVector& Pivot,const FQuat& Bend,const FQuat& Tip,
        double Sole,double Toe,const FSupport& Contact)
    {
        if(Dt<=0 && !Cut && Ready)return;
        const FVector Upper=(Hinge-Root).GetSafeNormal();
        const FVector Lower=Bend.RotateVector(End-Hinge);
        const FVector At=PivotAt+Basis.RotateVector(Hinge-Pivot+Lower);
        const double Angle=FMath::Acos(FMath::Clamp(Upper|Lower.GetSafeNormal(),-1.,1.));
        const bool Reset=!Ready || Cut || Dt<=0 || (At-PreviousEnd).SizeSquared()>110.*110.;
        const double Hz=Reset?0.:1./Dt;
        const double Rate=(Angle-PreviousFlex)*Hz;
        const FVector Speed=(At-PreviousEnd)*Hz;
        const FQuat Local=Contact.Body.Inverse()*Basis;
        const double Sweep=PreviousBasis.AngularDistance(Local)*Hz;
        const double Turn=PreviousTip.AngularDistance(Tip)*Hz;
        PreviousBasis=Local; PreviousTip=Tip; PreviousEnd=At; PreviousFlex=Angle; Ready=true;
        auto Unit=[](double U){return FMath::Clamp(U,0.,1.);};
        auto Near=[](double X,double A,double B){return 1.-FMath::SmoothStep(A,B,FMath::Abs(X));};
        const double Flex=Unit((Angle-.2)/1.95);
        const double Closing=Unit(Rate/6.), Opening=Unit(-Rate/6.);
        const double Quiet=Near(Speed.Size(),65.,290.);
        const double Wet=Arm?Sim.Fabric.Upper:Sim.Fabric.Hem;
        double Support=0.;
        const bool Vault=Sim.Traverse==FOrraSim::ETraverse::Vault;
        if(Vault && Arm)
        {
            // A nearby free wrist must never receive the planted palm's load.
            Support=Sim.PalmLoad(Side==0)*Near((At-Sim.VaultWristWorld(Side==0)).Size(),5.,20.);
        }
        else if(Arm && Sim.DashRollTime>=0.f)
            Support=Sim.PalmLoad(Side==0)*Near(At.Z-Sim.Nell.Pos.Z-4.7,3.,11.);
        else if(Sim.Attached() && !Vault)
        {
            if(Sim.Ladders.IsValidIndex(Sim.RailIndex))
            {
                const double Height=At.Z-Sim.Ladders[Sim.RailIndex].Bottom.Z-(Arm?146.:0.);
                Support=Quiet*Near(Height-30.*FMath::RoundToInt(Height/30.),3.,13.);
            }
            else if(Arm)
            {
                const FVector D=At-Sim.Grip;
                Support=Quiet*Near(D.Z,8.,21.)*Near(D|Sim.Inward,21.,44.);
            }
            else
            {
                const FVector Front=At+(Basis*Bend*Tip).RotateVector(FVector(17,0,-8));
                Support=Quiet*Near((Front-Sim.Grip)|Sim.Inward,4.,14.);
            }
        }
        else if(!Arm && Sim.Nell.Grounded && !Sim.Nell.Swimming)
        {
            Support=Sim.Yard?Contact.Pad:
                Near(At.Z+Sole-Sim.Nell.Pos.Z,1.2,5.5)*Near(Speed.Size2D(),90.,370.);
        }
        const double Arrest=Unit(Sim.BindForce);
        const double Push=Unit(Toe/.235)*Support;
        const double DriveOff=Arm?Arrest:Push;
        const double Force=Unit(Support*(1.+.12*Sim.Fabric.Load())+.45*DriveOff);
        const double Wind=Basis.UnrotateVector(Speed-Sim.Breeze(At)).X;
        auto Set=[&](int Channel,double Value,float Frequency)
        {
            const float Goal=float(FMath::Clamp(Value,-1.,1.));
            if(Reset)Drive[Channel].Reset(Goal);
            else Drive[Channel].Step(Goal,Frequency,Dt);
        };
        // Measure spans in the solved chain. Common world translation and
        // the later floor lift cancel. Length can change in either direction
        // under load, and a suspended hand can work at constant length.
        const FVector JointAt=PivotAt+Basis.RotateVector(Hinge-Pivot);
        const FVector RootAt=PivotAt+Basis.RotateVector(Root-Pivot);
        const FQuat LowerQ=Basis*Bend;
        auto Posed=[&](const FVector& P,EFrame Frame)
        {
            if(Frame==EFrame::Upper)return RootAt+Basis.RotateVector(P-Root);
            if(Frame==EFrame::Lower)return JointAt+LowerQ.RotateVector(P-Hinge);
            if(Frame==EFrame::Tip)return At+(LowerQ*Tip).RotateVector(P-End);
            if(Frame==EFrame::Collar)return RootAt+Contact.Collar.RotateVector(P-Root);
            return Contact.Anchor(Frame).TransformPosition(P);
        };
        auto Recruit=[&](int Group,double Effort)
        {
            const int I=Group-FirstGroup;
            FPath& L=Path[I];
            const double Ratio=(Posed(L.B,L.To)-Posed(L.A,L.From)).Size()/L.Rest;
            const double Shorten=Unit((L.Ratio-Ratio)*Hz/1.5);
            L.Ratio=Ratio;
            // Limit the radius response of straight attachment chords in
            // deep folds. Mechanical demand persists during active yielding.
            const double Volume=FMath::Clamp(1./FMath::Sqrt(FMath::Max(Ratio,.5)),.8,1.2);
            const int K=FirstMuscle+I;
            const double Demand=Unit((Effort+.18*Shorten)*Volume);
            const auto& U=OrraTissue::Limb[Group][Side];
            const double Tension=Motor[I].Advance(U,Demand,Ratio,Dt,Reset,Sim.PathCapacity(2*Group+Side));
            Drive[K].Value=Load(Group,Tension);
        };
        const double Swing=Unit(Sweep/8.);
        if(Arm)
        {
            const double Grip=Vault?0.:Support;
            const double Press=Vault?Support:Support*Opening;
            const double Lift=Unit(.5+.5*Local.RotateVector(Upper).Z);
            Recruit(OrraMuscle::Biceps,.27*Flex+.32*Closing+.46*Grip+.15*Force);
            Recruit(OrraMuscle::Brachialis,.28*Flex+.39*Closing+.31*Grip+.18*Force);
            Recruit(OrraMuscle::Coracobrachialis,.22*Lift+.18*Swing+.28*Grip+.14*Force);
            Recruit(OrraMuscle::Triceps,.04+.31*Opening+.51*Press+.21*Force);
            Recruit(OrraMuscle::Deltoid,.31*Lift+.23*Swing+.36*Force);
            Recruit(OrraMuscle::Latissimus,.44*Grip+.24*Force+.16*Swing);
            Recruit(OrraMuscle::Serratus,.32*Lift+.32*Press+.3*Force);
            Recruit(OrraMuscle::Pectoral,.52*Press+.21*Grip+.16*Swing+.11*Force);
            Recruit(OrraMuscle::PecMinor,.28*Press+.24*Force+.16*Lift);
            // Stabilisation under support plus opposed lengthening responses
            // from the solved shoulder, independent of the elbow bend.
            const double Cuff=.09*Lift+.15*Swing+.29*Force;
            Recruit(OrraMuscle::Subscapularis,Cuff+.28*Press+.09*Grip);
            Recruit(OrraMuscle::Infraspinatus,Cuff+.19*Grip+.08*Press);
            Recruit(OrraMuscle::Supraspinatus,.34*Lift+.16*Swing+.26*Force);
            Recruit(OrraMuscle::Rhomboid,.25*Grip+.18*Lift+.16*Force+.11*Swing);
            Recruit(OrraMuscle::Levator,.18*Lift+.26*Grip+.13*Force+.05*Swing);
            Recruit(OrraMuscle::Trapezius,.29*Lift+.41*Grip+.22*Force+.08*Swing);
            Recruit(OrraMuscle::Forearm,.19*Unit(Turn/6.)+.38*Grip+.39*Force+.32*Arrest+.07*Flex);
        }
        else
        {
            const double Lead=(Side==0?1.:-1.)*Sim.LandingBoot;
            const double Prepare=!Sim.Nell.Grounded && !Sim.Attached() && Sim.Nell.Vel.Z<0.?
                Near(Sim.LandingIn,.015,.16)*Unit(-Sim.Nell.Vel.Z/410.)*(Lead<0.?.45:1.):0.;
            const double Receive=Support*Unit(Sim.LandingSpeed/540.)*
                FMath::SmoothStep(.20,.40,double(Sim.Landing));
            const double Brace=Unit(.46*Prepare+.64*Receive+.22*Support);
            const double Lateral=Unit(FMath::Abs(Contact.Body.UnrotateVector(Sim.GroundDrive).Y)/1100.);
            const double SweepUp=Unit(Local.RotateVector(Upper).X);
            Recruit(OrraMuscle::GluteMax,.18*Force+.36*Support*Flex+.35*Brace+.24*Push);
            Recruit(OrraMuscle::GluteMed,Support*(.23+.41*Lateral)+.26*Brace+.09*Swing);
            Recruit(OrraMuscle::GluteMin,.36*Support*Lateral+.15*Support+.22*Brace+.13*Swing);
            Recruit(OrraMuscle::TFL,.31*Lateral+.2*Force+.21*SweepUp+.13*Swing);
            Recruit(OrraMuscle::Sartorius,.23*SweepUp+.22*Closing+.19*Lateral+.06*Brace);
            const double Across=FMath::Clamp((Side?1.:-1.)*Contact.Body.UnrotateVector(Sim.GroundDrive).Y/1100.,-1.,1.);
            Recruit(OrraMuscle::Brevis,.21*Force+.19*Brace+.17*Lateral*Support+.14*SweepUp);
            Recruit(OrraMuscle::Gracilis,.15*Force+.21*Closing+.16*Lateral*Support+.12*Swing);
            Recruit(OrraMuscle::Fibularis,.18*Force+.17*Push+.31*Support*Unit(Across)+.24*Brace);
            Recruit(OrraMuscle::TibPosterior,.21*Force+.25*Push+.28*Support*Unit(-Across)+.23*Brace);
            Recruit(OrraMuscle::Adductor,.15*Force+.24*Brace+.21*Lateral*Support+.12*Swing);
            Recruit(OrraMuscle::Iliopsoas,.24*SweepUp+.19*Swing+.13*Closing);
            Recruit(OrraMuscle::Vastus,.27*Opening+Force*(.19+.41*Flex)+.53*Brace);
            Recruit(OrraMuscle::Hamstring,.21*Flex+.30*Closing+.19*Force+.25*Brace);
            Recruit(OrraMuscle::RectusFemoris,.27*Opening+.22*SweepUp+.27*Force+.24*Brace);
            Recruit(OrraMuscle::Tibialis,.36*Closing+.28*Support*Flex+.25*Swing+.11*Brace);
            Recruit(OrraMuscle::Calf,.2*Unit(Turn/6.)+.27*Force+.37*Push+.32*Brace);
        }
        Set(Gather,(Flex+.21*Closing+.09*Force)*(1.-.21*Wet),float(34.-10.*Wet));
        Set(Shear,(Closing-Opening)*(.36+.64*Flex),float(23.-7.*Wet));
        Set(Cap,Arm?FMath::Clamp(Wind/650.,-1.,1.)/(1.+Wet):
            Unit(Tip.AngularDistance(FQuat::Identity)/.84)*(.59+.41*Force),float(22.-6.*Wet));
    }

    void Apply(const FSample& S,FVector& P,FQuat& Q) const
    {
        FVector3f Offset=FVector3f::ZeroVector,Spin=FVector3f::ZeroVector;
        for(int K=0;K<Count;K++)
        {
            Offset+=S.Delta[K]*Drive[K].Value;
            Spin+=S.Spin[K]*Drive[K].Value;
        }
        P+=FVector(Offset);
        Q=Q*FQuat(.5*Spin.X,.5*Spin.Y,.5*Spin.Z,1.).GetNormalized();
    }
};
