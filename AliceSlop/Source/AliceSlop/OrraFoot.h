#pragma once
#include "CoreMinimal.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/MemoryReader.h"

// Contact controls are persistent rig inputs. The transient pose and observed
// contacts belong to the particular boot instance. Angles are in degrees.
struct FOrraFootControl
{
    double Inversion=0.,ArchLift=0.,Plantar=0.,Dorsal=0.;
    double Extend[5]{},Curl[5]{},Fan[5]{};
};

// Blender rest points are ankle-relative, cm in UE axes. Toe zero is medial.
// The leg's ankle orientation supplies the rigid parent of this entire chain.
struct FOrraFoot
{
    struct FVertex
    {
        FVector Rest;
        float Heel,Arch,Plantar,Extensor,Ray[5];
    };
    struct FToe
    {
        FVector Ball,Proximal,Distal,End;
        FQuat Lift=FQuat::Identity,Fold=FQuat::Identity,Tip=FQuat::Identity;
        double Contact=0.,Angle=0.,Flex=0.;
    };
    FVector Heel,Subtalar,Arch,Achilles,Tibialis;
    FToe Toe[5];
    float Drive[5][4]{};
    TMap<FIntVector,int32> IDs;
    TArray<FVertex> Skin;
    TArray<int32> Samples;
    struct FDrive { double Calf=0.,Shin=0.; };
    FDrive Motor,Reflex;
    double Side=1.,HeelContact=0.,Calf=0.,Shin=0.,Intrinsic=0.,Fascia=0.,ArchHeight=0.,Tilt=0.;
    double HeelPad=0.,BallPad=0.;
    FQuat Rear=FQuat::Identity;
    FVector Grade=FVector::UpVector;

    static FIntVector Key(const FVector& V)
    {
        return {FMath::RoundToInt(V.X*1000.),FMath::RoundToInt(V.Y*1000.),FMath::RoundToInt(V.Z*1000.)};
    }
    bool Read(double Sign)
    {
        Side=Sign;
        TArray<uint8> Bytes;
        const FString Path=FPaths::ProjectContentDir()/TEXT("Orra/nell_foot.orra");
        if(!FFileHelper::LoadFileToArray(Bytes,*Path)||Bytes.Num()<4)return false;
        FMemoryReader In(Bytes);
        uint32 Magic=0;
        In<<Magic;
        if(Magic!=0x3130564e)return false; // NV01
        for(int32 S=0;S<2;++S)
        {
            if(In.TotalSize()-In.Tell()<304)return false;
            FVector Joint[25];
            for(auto& V:Joint)
            {
                float X,Y,Z;
                In<<X<<Y<<Z;
                V=FVector(X,Y,Z);
                if(V.ContainsNaN()||V.SizeSquared()>6400.)return false;
            }
            uint32 N=0;
            In<<N;
            if(!N||N>300000||48LL*N>In.TotalSize()-In.Tell())return false;
            if((S==1)!=(Sign>0.)){In.Seek(In.Tell()+48LL*N);continue;}
            Heel=Joint[0];Subtalar=Joint[1];Arch=Joint[2];Achilles=Joint[3];Tibialis=Joint[4];
            for(int I=0;I<5;++I)
            {
                FToe& T=Toe[I];
                T.Ball=Joint[5+4*I]; T.Proximal=Joint[6+4*I];
                T.Distal=Joint[7+4*I]; T.End=Joint[8+4*I];
                if(T.End.X<=T.Ball.X)return false;
            }
            Skin.Reserve(N);IDs.Reserve(N);
            for(uint32 K=0;K<N;++K)
            {
                float V[12];In.Serialize(V,sizeof(V));
                for(float Value:V)if(!FMath::IsFinite(Value)||FMath::Abs(Value)>120.f)return false;
                for(int I=3;I<12;++I)if(V[I]<0.f||V[I]>1.f)return false;
                if(FMath::Abs(V[7]+V[8]+V[9]+V[10]+V[11]-1.f)>.001f)return false;
                FVertex W;
                W.Rest=FVector(V[0],V[1],V[2]);
                W.Heel=V[3];W.Arch=V[4];W.Plantar=V[5];W.Extensor=V[6];
                for(int I=0;I<5;++I)W.Ray[I]=V[7+I];
                IDs.Add(Key(W.Rest),Skin.Add(W));
            }
        }
        if(In.TotalSize()-In.Tell()!=int64(sizeof(Drive)))return false;
        In.Serialize(Drive,sizeof(Drive));
        for(auto& Row:Drive)for(float V:Row)if(!FMath::IsFinite(V)||FMath::Abs(V)>50.f)return false;
        return !In.IsError();
    }
    int32 Find(const FVector& V) const
    {
        const FIntVector K=Key(V);
        int32 Nearest=INDEX_NONE;
        double Best=1.e-8;
        auto Check=[&](const FIntVector& Q){
            if(const int32* I=IDs.Find(Q))
            {
                const double D=(V-Skin[*I].Rest).SizeSquared();
                if(D<Best){Nearest=*I;Best=D;}
            }
        };
        Check(K);
        if(Nearest!=INDEX_NONE)return Nearest;
        for(int X=-1;X<=1;++X)for(int Y=-1;Y<=1;++Y)for(int Z=-1;Z<=1;++Z)
            Check(K+FIntVector(X,Y,Z));
        return Nearest;
    }
    // Feed the next step the actual posed outsole clearances. Sampling
    // after the leg solve avoids manufacturing a contact from phase alone.
    void Observe(const TArray<FVector>& Points,const FVector& Up,double Height)
    {
        HeelContact=0.;
        for(auto& T:Toe)T.Contact=0.;
        for(int I=0;I<Points.Num();++I)
        {
            const double Touch=1.-FMath::SmoothStep(.11,.65,Height+(Points[I]|Up));
            if(Touch<=0.)continue;
            const FVector& P=Skin[Samples[I]].Rest;
            if(P.X<Heel.X+4.)HeelContact=FMath::Max(HeelContact,Touch);
            for(auto& T:Toe)if(P.X>T.Ball.X-2.)
            {
                const double Span=1.-FMath::SmoothStep(.45,2.,FMath::Abs(P.Y-T.Ball.Y));
                T.Contact=FMath::Max(T.Contact,Touch*Span);
            }
        }
    }
    void Step(const FOrraFootControl& C,double Dt,bool Cut,double Pitch,double Request,
              double Load,double Push,double HeelSink,double BallSink)
    {
        if(Cut){Motor={};HeelContact=0.;for(auto& T:Toe)T.Contact=0.;}
        auto Recruit=[&](double& V,double Goal,double Rate){
            const double Unit=FMath::Clamp(Goal,0.,1.);
            V=Cut?Unit:FMath::Lerp(V,Unit,1.-FMath::Exp(-Dt*(Unit>V?Rate:.63*Rate)));
        };
        double Ball=0.;
        for(const auto& T:Toe)Ball=FMath::Max(Ball,T.Contact);
        const double Pressure=FMath::Clamp(Load,0.,1.);
        const double Plant=Ball*Pressure;
        const double Transfer=Plant*(1.-.82*HeelContact);
        Recruit(Reflex.Calf,Transfer*(.32+.68*Push)+C.Plantar,28.);
        Recruit(Reflex.Shin,FMath::SmoothStep(0.,10.,Pitch)*(.62+.38*HeelContact)+C.Dorsal,36.);
        // Tendon tension is already delayed and filtered. Local contact
        // and rig inputs recruit only the remaining excursion.
        Calf=FMath::Lerp(Motor.Calf,1.,Reflex.Calf);
        Shin=FMath::Lerp(Motor.Shin,1.,Reflex.Shin);
        Recruit(Intrinsic,Plant*(.35+.65*Push)+.25*Calf,33.);
        HeelPad=HeelSink; BallPad=BallSink;
        Tilt=FMath::Clamp(C.Inversion+.68*Pressure*(HeelContact-Ball)+
            .32*(Toe[4].Contact-Toe[0].Contact)*Pressure,-3.,3.);
        Rear=FQuat(FVector::ForwardVector,FMath::DegreesToRadians(Tilt*Side));
        for(int I=0;I<5;++I)
        {
            FToe& T=Toe[I];
            const double Hold=Pressure*T.Contact;
            const double Flexor=(I==0?.65:.43)*Calf+Intrinsic*.35;
            T.Angle=FMath::Clamp(FMath::RadiansToDegrees(Request)*Drive[I][0]+
                C.Extend[I]+.85*Shin-.65*Flexor*(1.-Hold),-5.,22.);
            T.Flex=FMath::Clamp(C.Curl[I]+Drive[I][1]*Flexor*(1.-.66*Hold),-4.,12.);
            const double Abduction=Side*(C.Fan[I]+Drive[I][3]*Hold*(1.-.5*Intrinsic));
            T.Lift=FQuat(FVector::UpVector,FMath::DegreesToRadians(Abduction))*
                FQuat(FVector::RightVector,-FMath::DegreesToRadians(T.Angle));
            T.Fold=FQuat(FVector::RightVector,FMath::DegreesToRadians(T.Flex));
            T.Tip=FQuat(FVector::RightVector,FMath::DegreesToRadians(I==0?0.:
                Drive[I][2]*Flexor*(1.-.75*Hold)+C.Curl[I]*.45));
        }
        // Passive wrapping of plantar fascia and active stiffening of the
        // forefoot are independent. Raise the arch late, after loading.
        Recruit(Fascia,FMath::SmoothStep(1.,12.,Toe[0].Angle)*(.35+.65*Ball),32.);
        ArchHeight=FMath::Clamp(C.ArchLift+.26*Fascia+.13*Intrinsic-
            .37*Pressure*HeelContact*Ball/(1.+.7*Intrinsic),-.5,.6);
    }
    // Hierarchical IP and MTP rotations under each metatarsal. The boot
    // shell spreads skinning influence across adjacent rays and resists
    // sharp individual curls at the toe cap.
    FVector Deform(const FVector& P,int32 Id,FVector* N=nullptr,FVector* Tangent=nullptr) const
    {
        const FVertex& W=Skin[Id];
        const double Shell=1.-FMath::SmoothStep(-4.,2.,P.Z);
        const double Pad=1.-FMath::SmoothStep(-9.6,-5.,P.Z);
        const double Back=1.-FMath::SmoothStep(1.,9.,P.X);
        const double Hind=Back*(1.-FMath::SmoothStep(-2.,3.,P.Z));
        FVector V=P+Hind*(Rear.RotateVector(P-Subtalar)-(P-Subtalar));
        V.Z+=Pad*(Back*HeelPad*(.8+.2*W.Heel)+(1.-Back)*BallPad*(.8+.2*W.Plantar));
        V.Z+=ArchHeight*W.Arch*(.72+.28*FMath::Exp(-.18*(P-Arch).SizeSquared()))*(1.-Pad)+.065*Shin*W.Extensor;
        V.X-=.08*Calf*FMath::Exp(-.18*(P-Achilles).SizeSquared());
        V.Z+=.08*Shin*FMath::Exp(-.16*(P-Tibialis).SizeSquared());
        FVector Delta=FVector::ZeroVector,NormalDelta=Delta,TangentDelta=Delta;
        auto Orient=[&](const FQuat& Q,double Weight){
            if(!N||!Tangent)return;
            NormalDelta+=Weight*(Q.RotateVector(*N)-*N);
            TangentDelta+=Weight*(Q.RotateVector(*Tangent)-*Tangent);
        };
        Orient(Rear,Hind);
        if(P.X>6.)for(int I=0;I<5;++I)
        {
            const FToe& T=Toe[I];
            const double M=Shell*W.Ray[I]*FMath::SmoothStep(T.Ball.X-3.,T.Ball.X+3.,P.X);
            if(M<=1.e-6)continue;
            const double A=.65*FMath::SmoothStep(T.Proximal.X-1.6,T.Proximal.X+1.6,P.X);
            const double B=I==0?0.:.53*FMath::SmoothStep(T.Distal.X-1.,T.Distal.X+1.,P.X);
            FVector Q=V+B*(T.Tip.RotateVector(V-T.Distal)-(V-T.Distal));
            Q+=A*(T.Fold.RotateVector(Q-T.Proximal)-(Q-T.Proximal));
            Delta+=M*(T.Ball+T.Lift.RotateVector(Q-T.Ball)-V);
            Orient(T.Lift,M*(1.-A));
            Orient(T.Lift*T.Fold,M*A*(1.-B));
            if(B>0.)Orient(T.Lift*T.Fold*T.Tip,M*A*B);
        }
        if(N && Tangent)
        {
            *N=(*N+NormalDelta).GetSafeNormal(1.e-10,*N);
            *Tangent=(*Tangent+TangentDelta).GetSafeNormal(1.e-10,*Tangent);
        }
        return V+Delta;
    }
};
