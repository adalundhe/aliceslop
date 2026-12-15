#pragma once
#include "CoreMinimal.h"
#include "Async/ParallelFor.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/MemoryReader.h"
#include <algorithm>
#include <cmath>

// Runtime port of Art/nell_drape.cpp. SI units in reflected game axes inside
// the solver. The public positions and renderer displacements are in cm.
// Simulate each exported chain once, transport all children with its tangent.
struct FOrraNightDrape
{
    struct V {
        double x=0,y=0,z=0;
        static V from(FVector a){return {a.X,a.Y,a.Z};}
        FVector vec()const{return {x,y,z};}
        V operator+(V b)const{return {x+b.x,y+b.y,z+b.z};}
        V operator-(V b)const{return {x-b.x,y-b.y,z-b.z};}
        V operator*(double a)const{return {x*a,y*a,z*a};}
        double dot(V b)const{return x*b.x+y*b.y+z*b.z;}
        double length()const{return std::sqrt(dot(*this));}
        V unit()const{return (*this)*(1/std::max(1.e-12,length()));}
    };
    struct Pose {
        V x,y,z,centre;
        static Pose make(FVector cm,const FQuat& q){
            return {V::from(q.GetAxisX()),V::from(q.GetAxisY()),V::from(q.GetAxisZ()),V::from(cm*.01)};
        }
        V rotate(V a)const{return x*a.x+y*a.y+z*a.z;}
        V world(V a)const{return centre+rotate(a);}
        V local(V a)const{a=a-centre;return {x.dot(a),y.dot(a),z.dot(a)};}
        Pose mix(const Pose& b,double t)const{
            auto lerp=[t](V u,V v){return u+(v-u)*t;};
            return {lerp(x,b.x).unit(),lerp(y,b.y).unit(),lerp(z,b.z).unit(),lerp(centre,b.centre)};
        }
    };
    static double ease(double a){a=std::clamp(a,0.,1.);return a*a*(3-2*a);}
    struct Sample {
        V p,v,old,rest,target,curve,friction,edge,warm,initial;
        double r=0,ds=0,arc=0,mass=0,inv=0,free=0,stiff=0,air=0,alpha=0,rhs=0;
        bool hit=false,handHit=false;
    };
    struct Volume {
        int bone;
        V offset, radii;
        Pose frame,last;
        V extent;
        void fit(const Pose& p){
            last=frame;
            frame=p;frame.centre=p.world(offset);
            auto span = [this](double a,double b,double c){
                a*=radii.x+.012;b*=radii.y+.012;c*=radii.z+.012;
                return std::sqrt(a*a+b*b+c*c);
            };
            extent={span(p.x.x,p.y.x,p.z.x),span(p.x.y,p.y.y,p.z.y),span(p.x.z,p.y.z,p.z.z)};
        }
        void project(Sample &a, double dt)const{
            // World-axis bounds cheaply reject distant stations.
            const V delta=a.p-frame.centre;
            if(std::abs(delta.z)>extent.z||std::abs(delta.y)>extent.y||std::abs(delta.x)>extent.x)return;
            V q=frame.local(a.p);
            V r=radii+V{1,1,1}*std::min(a.r*.64+.0006,.012);
            if(std::abs(q.x)>r.x||std::abs(q.y)>r.y||std::abs(q.z)>r.z)return;
            V grad{q.x/(r.x*r.x),q.y/(r.y*r.y),q.z/(r.z*r.z)};
            double f=q.dot(grad);
            if(f>=1)return;
            // Slide on the deformed volume. Preserve the surface velocity at contact.
            V n=grad.unit();
            double advance=std::min(.006,(1-f)/std::max(1.e-5,2*grad.length()));
            a.p=a.p+frame.rotate(n)*advance;
            a.friction=(frame.world(q)-last.world(q))*(1./dt);
            a.hit=true;
            if(bone==INDEX_NONE)a.handHit=true;
        }
    };
    struct Strand {
        TArray<Sample> pt;
        int32 first=0;
        int32 contacts=0,handContacts=0;
        double stretch=0,speed=0;
        int n,pin,end,kind;
        double span,phase,fluid,soft,curvature;
        void material(double wet,double memory,double thickness,double loading){
            span=0;
            for(int i=0;i<n;i++){
                auto& a=pt[i];
                if(i)a.ds=(a.rest-pt[i-1].rest).length();
                if(i>=pin)span+=a.ds;
                a.arc=span;
            }
            span=std::max(.006,pt[end-1].arc);
            V base=pt[pin-1].rest;
            phase=-base.y*22+base.x*11+base.z*5;
            // A broad bundle is many fibres. Its width sets exposure and clearance,
            // not the elastic modulus of an imaginary centimetre-wide shaft.
            fluid=1+wet*.52;
            soft=.045+span;
            curvature=std::clamp(.82*memory/loading,.2,1.35);
            for(int i=0;i<n;i++){
                auto& a=pt[i];
                double u=std::clamp(a.arc/span,0.,1.);
                double radius=a.r>.00055 ? (.000045+.000012*std::min(1.,a.r/.012)) : std::clamp(a.r,.000018,.000082);
                double gauge=radius*thickness/.000045;
                // Section area sets dry mass. Water adds inertia but no dry rigidity.
                double section=gauge*gauge;
                a.mass=std::max(.0001,a.ds)*section*fluid*loading;
                a.inv=i>=pin&&i<end?1./a.mass:0.;
                a.free=ease(a.arc/std::min(.085,span*.52));
                a.air=(a.r>.00055?1.05:1.65)/std::max(.48,gauge*fluid*loading);
                // Flexural stiffness grows with the fourth power of radius. Above
                // a curl-scale limit, bundle slip dominates further thickening.
                double bend=std::clamp(section*section/(section*fluid*loading),.36,1.85);
                double gain=kind==3?5.4:kind==4?3.4:kind==2?2.2:1.;
                a.stiff=memory*gain*std::clamp(6.5/(soft*soft),19.,640.)*(.62+.38*bend);
                a.stiff*=.36+2.2*(1-u)*(1-u);
                if(i>=pin&&i<end&&i+1<n){
                    double t=a.ds/std::max(1e-9,a.ds+pt[i+1].ds);
                    a.curve=a.rest-(pt[i-1].rest*(1-t)+pt[i+1].rest*t);
                }
            }
        }
        // Solve the full chain tension at once. The Jacobian of segment lengths
        // gives a tridiagonal system. Corrections move both ends by inverse mass.
        void tension(){
            for(int i=pin;i<std::min(n,end+1);i++){
                auto& a=pt[i];auto& b=pt[i-1];
                V diff=a.p-b.p;
                double l=std::max(1.e-10,diff.length());
                a.edge=diff*(1/l);
                double off=-b.inv*a.edge.dot(b.edge);
                double diag=std::max(1e-9,(a.inv+b.inv)*1.000003-off*off*b.alpha);
                a.alpha=1/diag;
                a.rhs=(a.ds-l-off*b.rhs)*a.alpha;
            }
            double lambda=0;
            for(int i=std::min(end,n-1);i>=pin;i--){
                auto &a=pt[i];auto &b=pt[i-1];
                lambda=a.rhs+(i>=end||i+1==n?0:a.inv*a.edge.dot(pt[i+1].edge)*a.alpha*lambda);
                a.p=a.p+a.edge*(lambda*a.inv);
                b.p=b.p-a.edge*(lambda*b.inv);
            }
        }
        void step(const Pose& head,const TArray<Volume>& volumes,V gravity,double dt,
                  double time,V wind,double drag,double load){
            for(int i=0;i<n;i++){
                auto& a=pt[i];a.old=a.p;a.hit=false;
                a.target=head.world(a.rest);
                if(!a.inv)a.p=a.target;
            }
            for(int i=pin;i<end;i++){
                auto& a=pt[i];
                V tangent=(pt[std::min(i+1,n-1)].old-pt[i-1].old).unit();
                double u=a.arc/span;
                // Time-varying draft is optional. Even with zero wind, the
                // air that the filament moves through resists transverse motion.
                double gust=wind.dot(wind)==0?0:.76+.32*std::sin(3.6*time+phase-.9*u)+.17*std::sin(7.1*time+phase-2.8*u);
                V air=wind*gust-a.v;
                V axial=tangent*air.dot(tangent);
                V cross=air-axial;
                V resistance=(cross*(2.2+4.*cross.length())+axial*.64)*(a.air*drag);
                V elastic=(a.target-a.p)*a.stiff;
                // Preserve the local bend through a change of direction. Keep
                // some shape near a pin, release the supported length to gravity.
                if(i+1<n){
                    double t=a.ds/std::max(1e-9,a.ds+pt[i+1].ds);
                    V mid=pt[i-1].old*(1-t)+pt[i+1].old*t;
                    // Use a rest bend with the slow, wind-swept component removed.
                    // It preserves the alternating bends of the original sculpt.
                    double curl=1.+curvature*(kind==0?1.12:kind==1?1.45:kind==6?.72:0.);
                    V localBend=mid+head.rotate(a.curve)*curl-a.p;
                    elastic=elastic+localBend*std::min(7800.*curvature,.42/(dt*dt));
                }
                V acc=gravity*load+resistance+elastic;
                a.v=a.v+acc*dt;
                // Cap only extreme discontinuities (teleports and cuts reset separately).
                if(a.v.dot(a.v)>400.)a.v=a.v.unit()*20.;
                a.p=a.old+a.v*dt;
            }
            for(int rep=0;rep<7;rep++){
                tension();
                if(rep<4)for(int i=pin;i<end;i++){
                    auto &a=pt[i];
                    if(a.free<.02||kind==3)continue;
                    for(const auto& v:volumes)v.project(a,dt);
                }
            }
            // A player can reverse much faster than the filmed turn. If seven
            // passes leave over .05 mm per edge, project the open tail in one
            // sweep. A comb pinned at both ends needs the coupled solve.
            for(int i=pin;i<std::min(n,end+1);++i){
                auto& a=pt[i];
                V delta=a.p-pt[i-1].p;
                if(std::abs(delta.dot(delta)-a.ds*a.ds)<=.0001*a.ds)continue;
                if(end<n){for(int j=0;j<32;++j)tension();break;}
                a.p=pt[i-1].p+delta.unit()*a.ds;
            }
            for(int i=0;i<n;i++){
                auto& a=pt[i];a.v=(a.p-a.old)*(1/dt);
                if(a.hit)a.v=a.v+(a.friction-a.v)*(.16+.08*(fluid-1));
            }
            // Internal viscosity opposes relative velocity, not movement in the world.
            for(int i=pin;i<end;i++){
                auto& a=pt[i];
                V v=(pt[i-1].v+pt[std::min(i+1,n-1)].v)*.5;
                a.v=a.v+(v-a.v)*std::min(.52,dt*(24+8*fluid)*drag);
            }
        }
    };

    struct FBinding
    {
        int32 Station=INDEX_NONE;
        FVector3f Radial=FVector3f::ZeroVector;
    };
    struct FBridge
    {
        int32 Other;
        float Fraction,Weight,Width;
        double Adhesion=0;
    };
    struct FFamily
    {
        double Arc=0;
        FBridge Neighbour[5];
    };
    static constexpr int32 BoneCount=5, FreeCount=762, FreeWidth=28;
    TArray<Strand> Chains;
    TArray<Volume> Contacts;
    TArray<FBinding> Map[3];
    TArray<FVector> Shift;
    TArray<FQuat> Rotation;
    TArray<V> Solved,Render;
    TArray<FFamily> Family;
    Pose Pending[BoneCount], Previous[BoneCount];
    FVector BoneOrigin[BoneCount];
    V Gravity;
    double AirSpeed=0,Drag=1,Memory=.84,Thickness=1,Loading=1,GravityScale=1;
    double LastWet=-1,Elapsed=0;
    int32 FirstFree=0;
    uint8 Supplied=0;
    bool Ready=false;

    // One gesture hand, in world centimetres like SetBody. Three positions do
    // not determine palm roll, so use overlapping spheres through the glove
    // and a narrower line through the leading pair of fingers.
    struct FHandSweep
    {
        V Wrist,Palm,Fingers;
        void Append(TArray<Volume>& Out,const FHandSweep& Prev,double T0,double T1)const
        {
            auto Sphere=[&](V From,V To,double Radius)
            {
                Volume C{};
                C.bone=INDEX_NONE;
                C.radii={Radius,Radius,Radius};
                C.extent=C.radii+V{.012,.012,.012};
                C.frame={{1,0,0},{0,1,0},{0,0,1},From+(To-From)*T1};
                C.last=C.frame;
                // project() uses these two poses to calculate the local
                // surface velocity. Preserve tangential drag on withdrawal.
                C.last.centre=From+(To-From)*T0;
                Out.Add(C);
            };
            Sphere(Prev.Wrist,Wrist,.020);
            Sphere((Prev.Wrist+Prev.Palm)*.5,(Wrist+Palm)*.5,.022);
            Sphere(Prev.Palm,Palm,.023);
            for(int32 I=1;I<=5;++I)
            {
                const double U=.2*I;
                Sphere(Prev.Palm+(Prev.Fingers-Prev.Palm)*U,
                       Palm+(Fingers-Palm)*U,.021-.011*U);
            }
        }
    };
    FHandSweep GroomHand,LastGroomHand;
    bool HandSupplied=false,HadHand=false;
    int32 GroomHandContacts=0; // unique free stations touched in the latest Step
    void SetGroomHand(FVector Wrist,FVector Palm,FVector Fingers)
    {
        HandSupplied=!Wrist.ContainsNaN() && !Palm.ContainsNaN() && !Fingers.ContainsNaN();
        if(HandSupplied)GroomHand={V::from(Wrist*.01),V::from(Palm*.01),V::from(Fingers*.01)};
    }

    FVector BodyRest(int32 Bone) const {return BoneOrigin[Bone];}
    void SetBody(int32 Bone,FVector Location,const FQuat& Orientation)
    {
        if(Bone>0 && Bone<BoneCount && !Location.ContainsNaN() && Orientation.IsNormalized())
        {
            Pending[Bone]=Pose::make(Location,Orientation);
            Supplied|=uint8(1u<<Bone);
        }
    }
    bool Moving(int32 Layer,int32 Vertex) const
    {
        return uint32(Layer)<3u && Map[Layer].IsValidIndex(Vertex) && Map[Layer][Vertex].Station!=INDEX_NONE;
    }
    FVector Offset(int32 Layer,int32 Vertex) const
    {
        if(!Ready || !Moving(Layer,Vertex))return FVector::ZeroVector;
        const FBinding& B=Map[Layer][Vertex];
        const FVector R(B.Radial);
        return Shift[B.Station]+(Rotation[B.Station].RotateVector(R)-R);
    }
    FQuat Turn(int32 Layer,int32 Vertex) const
    {
        return Ready && Moving(Layer,Vertex) ? Rotation[Map[Layer][Vertex].Station] : FQuat::Identity;
    }

    bool Load()
    {
        TArray<uint8> Bytes;
        if(!FFileHelper::LoadFileToArray(Bytes,*(FPaths::ProjectContentDir()/TEXT("Orra/nell_drape.orra"))) ||
           Bytes.Num()<20 || FMemory::Memcmp(Bytes.GetData(),"ND01",4)!=0)return false;
        FMemoryReader In(Bytes);
        In.Seek(4);
        int32 Count=0,Points=0,Bones=0,Volumes=0;
        In<<Count<<Points<<Bones<<Volumes;
        if(In.IsError() || Count!=1103 || Points!=31640 || Bones!=BoneCount || Volumes!=15)return false;
        bool Valid=true;
        auto Number=[&](){
            float X=0;In<<X;
            Valid=Valid && std::isfinite(X) && std::abs(X)<100.;
            return double(X);
        };
        auto Triple=[&](){return V{Number(),Number(),Number()};};
        AirSpeed=Number();Drag=Number();Memory=Number();Thickness=Number();Loading=Number();GravityScale=Number();
        Gravity=Triple();
        if(Thickness<=0 || Loading<=0 || Memory<=0 || Drag<=0 || GravityScale<0)return false;
        for(auto& P:BoneOrigin)P=Triple().vec()*100.+FVector(0,0,151.8);
        Contacts.SetNum(Volumes);
        for(auto& C:Contacts)
        {
            In<<C.bone;
            C.offset=Triple();C.radii=Triple();
            if(!Valid || In.IsError() || C.bone<0 || C.bone>=BoneCount ||
               C.radii.x<=0 || C.radii.y<=0 || C.radii.z<=0)return false;
        }
        Chains.SetNum(Count);
        FirstFree=Count-FreeCount;
        int32 Start=0;
        for(int32 K=0;K<Count;++K)
        {
            auto& G=Chains[K];
            int32 PinnedTip=0;
            In<<G.n<<G.pin<<PinnedTip<<G.kind;
            if(In.IsError() || G.n<4 || G.n>128 || G.pin<2 || G.pin>=G.n ||
               PinnedTip<0 || PinnedTip>=G.n-G.pin || Start+G.n>Points ||
               G.kind<0 || G.kind>6 || (K>=FirstFree && (G.kind!=6 || G.n!=FreeWidth)))return false;
            G.end=G.n-PinnedTip;G.first=Start;
            G.pt.SetNum(G.n);Start+=G.n;
            for(auto& P:G.pt)
            {
                P.rest=Triple();P.r=Number();P.warm=Triple();P.initial=Triple();
                if(!Valid || In.IsError() || P.r<0 || P.rest.length()>1.5 || P.warm.length()>1.5)return false;
            }
            G.material(0,Memory,Thickness,Loading);
        }
        if(Start!=Points)return false;
        constexpr int32 Sizes[3]={180487,416322,21336};
        for(int32 L=0;L<3;++L)
        {
            int32 Size=0,N=0;
            In<<Size<<N;
            if(In.IsError() || Size!=Sizes[L] || N<=0 || N>Size || In.TotalSize()-In.Tell()<20LL*N)return false;
            Map[L].SetNum(Size);
            TArray<int32> IDs;
            IDs.SetNumUninitialized(N);
            for(auto& ID:IDs)
            {
                int32 Station=INDEX_NONE;
                In<<ID<<Station;
                if(uint32(ID)>=uint32(Size) || uint32(Station)>=uint32(Points) || Moving(L,ID))return false;
                Map[L][ID].Station=Station;
            }
            for(int32 ID:IDs)Map[L][ID].Radial=FVector3f(Triple().vec());
        }
        if(!Valid || In.IsError() || In.Tell()!=In.TotalSize())return false;
        Shift.Init(FVector::ZeroVector,Points);
        Rotation.Init(FQuat::Identity,Points);
        Solved.SetNum(Points);
        Render.SetNum(Points);
        BindFamilies();
        return true;
    }

    // Same five arclength-matched neighbours as nell_rain_hair.family_contacts.
    // This is a render correction only. Never feed it into next frame's inertia.
    void BindFamilies()
    {
        Family.SetNum(FreeCount*FreeWidth);
        for(int32 I=0;I<FreeCount;++I)
        {
            const auto& G=Chains[FirstFree+I];
            double Arc=0;
            for(int32 J=0;J<FreeWidth;++J)
            {
                Arc+=G.pt[J].ds;
                Family[I*FreeWidth+J].Arc=Arc;
            }
        }
        for(int32 I=0;I<FreeCount;++I)
        for(int32 J=0;J<FreeWidth;++J)
        {
            auto& F=Family[I*FreeWidth+J];
            for(int32 K=0;K<5;++K)
            {
                int32 Peer=(I+(K+1)*127)%FreeCount;
                const auto& G=Chains[FirstFree+Peer];
                int32 M=1;
                const FFamily* Row=Family.GetData()+Peer*FreeWidth;
                while(M<FreeWidth-1 && Row[M].Arc<F.Arc)++M;
                FBridge& B=F.Neighbour[K];
                B.Other=G.first+M-1;
                B.Fraction=float(std::clamp((F.Arc-Row[M-1].Arc)/std::max(1.e-12,G.pt[M].ds),0.,1.));
                B.Weight=float(std::clamp(1.-(F.Arc-Row[FreeWidth-1].Arc)/.003,0.,1.));
                B.Width=float(Chains[FirstFree+I].pt[J].r+G.pt[M-1].r);
            }
        }
    }
    void Clump(Strand& G,double Wet,double Amount,bool Restart)
    {
        for(int32 J=G.pin;J<G.end;++J)
        {
            int32 ID=G.first+J;
            FFamily& F=Family[ID-Chains[FirstFree].first];
            const double Water=Wet*std::min(1.,.5+.5*F.Arc/.14);
            const double Reach=.0007+.00115*Water;
            const V Axis=(Solved[std::min(ID+1,G.first+G.n-1)]-Solved[ID-1]).unit();
            V Sum;
            double Strength=0;
            for(auto& B:F.Neighbour)
            {
                V D=Solved[B.Other]*(1.-B.Fraction)+Solved[B.Other+1]*B.Fraction-Solved[ID];
                D=D-Axis*Axis.dot(D);
                const double Radius=std::max(1.e-11,D.length());
                const double Target=Radius<.008 ? B.Weight*std::exp(-Radius*Radius/(Reach*Reach)) : 0.;
                if(Restart)B.Adhesion=0.;
                B.Adhesion+=(Target-B.Adhesion)*Amount;
                const double W=B.Adhesion*std::max(0.,1.-Radius/.005);
                Strength+=W;
                Sum=Sum+D*std::max(-3.,(1.-B.Width/Radius)*W);
            }
            const double Release=std::min(1.,(J-G.pin+1)/5.);
            V Trial=Solved[ID]+Sum*(.47*Release*Water/std::max(.85,Strength));
            Render[ID]=Render[ID-1]+(Trial-Render[ID-1]).unit()*G.pt[J].ds;
        }
    }

    struct FSubstep
    {
        Pose Head;
        TArray<Volume> Shapes;
    };

    template<typename TFrame>
    void Step(TFrame& Last,float Dt,const FQuat& Basis,FVector Root,FVector Velocity,FVector Wind,
              FVector Collar,const FQuat& Chest,float Water)
    {
        const double Delta=std::clamp(double(Dt),.001,.1);
        const double Wet=std::clamp(double(Water),0.,1.);
        const bool Restart=!Ready || Dt>.15f || (Root-Last.Root).SizeSquared()>150.*150. ||
            std::abs(Last.Basis|Basis)<.50;
        const int32 Steps=FMath::Max(1,FMath::CeilToInt(Delta*120.-1.e-5));
        const double H=Delta/Steps;
        const V StartVelocity=V::from(Velocity*.01);
        const V Air=V::from(Wind*.01)+V{-.64,-.76,.10}*AirSpeed;
        Pending[0]=Pose::make(Root+Basis.RotateVector(FVector(13.8,0,0)),Basis);
        const FQuat Torso=Basis*Chest;
        for(int32 B=1;B<BoneCount;++B)
        {
            if((Supplied&(1u<<B))!=0)continue;
            const FVector Relative=BoneOrigin[B]-FVector(-2.3,0,142.2);
            Pending[B]=Pose::make(Root+Basis.RotateVector(Collar)+Torso.RotateVector(Relative),Torso);
        }
        Supplied=0;
        if(Restart)
        {
            Elapsed=0;
            for(int32 B=0;B<BoneCount;++B)
            {
                Previous[B]=Pending[B];
                Previous[B].centre=Pending[B].centre-StartVelocity*Delta;
            }
            for(auto& C:Contacts)C.fit(Previous[C.bone]);
        }
        // A skipped frame releases contact. Never sweep a new gesture from
        // an old location after a cut, a skipped sample or a discontinuity.
        if(HandSupplied && (Restart || !HadHand ||
            (GroomHand.Wrist-LastGroomHand.Wrist).length()>.30 ||
            (GroomHand.Palm-LastGroomHand.Palm).length()>.30 ||
            (GroomHand.Fingers-LastGroomHand.Fingers).length()>.30))
            LastGroomHand=GroomHand;
        // Every worker uses the same swept set of kinematic colliders.
        FSubstep Frames[12];
        for(int32 J=0;J<Steps;++J)
        {
            const double T=double(J+1)/Steps;
            Pose Body[BoneCount];
            for(int32 B=0;B<BoneCount;++B)
                Body[B]=Previous[B].mix(Pending[B],T);
            for(auto& C:Contacts)C.fit(Body[C.bone]);
            Frames[J].Head=Body[0];
            auto& Shapes=Frames[J].Shapes;
            if(HandSupplied)
            {
                // Solve skull and garment last so a hand cannot push a
                // loose temple strand into the face. Pins remain kinematic.
                Shapes.Reserve(Contacts.Num()+8);
                GroomHand.Append(Shapes,LastGroomHand,double(J)/Steps,T);
            }
            Shapes.Append(Contacts);
        }
        HadHand=HandSupplied;
        if(HadHand)LastGroomHand=GroomHand;
        HandSupplied=false;
        const bool Reweight=Restart || std::abs(Wet-LastWet)>.0001;
        ParallelFor(Chains.Num(),[&](int32 I)
        {
            Strand& G=Chains[I];
            if(Reweight)G.material(Wet,Memory,Thickness,Loading);
            if(Restart)
            {
                for(auto& A:G.pt)
                {
                    A.p=Previous[0].world(A.warm);
                    A.v=StartVelocity+Previous[0].rotate(A.initial);
                }
            }
            for(int32 J=0;J<Steps;++J)
            {
                const FSubstep& Frame=Frames[J];
                G.step(Frame.Head,Frame.Shapes,Gravity,H,Elapsed+(J+1)*H,Air,Drag,GravityScale);
            }
            G.contacts=0;G.handContacts=0;G.stretch=0;
            for(int32 J=0;J<G.n;++J)
            {
                Sample& A=G.pt[J];
                if(A.handHit){++G.handContacts;A.handHit=false;}
                V Local=Pending[0].local(A.p);
                if(!std::isfinite(Local.dot(Local)) || Local.dot(Local)>2.25)
                {
                    for(int32 M=0;M<G.n;++M)
                    {
                        Sample& P=G.pt[M];
                        P.p=Pending[0].world(P.warm);P.v=StartVelocity;P.handHit=false;
                        Render[G.first+M]=Solved[G.first+M]=P.warm;
                    }
                    break;
                }
                Render[G.first+J]=Solved[G.first+J]=Local;
                G.contacts+=A.hit?1:0;
                if(J)G.stretch=std::max(G.stretch,100.*std::abs((A.p-G.pt[J-1].p).length()-A.ds));
            }
        });
        const double Amount=1.-std::exp(-(Restart?1.:Delta)/.065);
        ParallelFor(Chains.Num(),[&](int32 I)
        {
            Strand& G=Chains[I];
            if(I>=FirstFree)Clump(G,Wet,Amount,Restart);
            G.speed=0;
            for(int32 J=G.pin;J<G.end;++J)
            {
                const int32 A=J-1,B=std::min(J+1,G.n-1),ID=G.first+J;
                V Rest=G.pt[B].rest-G.pt[A].rest;
                V Current=Render[G.first+B]-Render[G.first+A];
                // Unit tangents avoid UE's small-vector threshold on tiny tips.
                Rotation[ID]=(Rest.dot(Rest)>1.e-20 && Current.dot(Current)>1.e-20) ?
                    FQuat::FindBetweenNormals(Rest.unit().vec(),Current.unit().vec()) : FQuat::Identity;
                const FVector D=(Render[ID]-G.pt[J].rest).vec()*100.;
                if(!Restart)G.speed=std::max(G.speed,(D-Shift[ID]).Size()/Delta);
                Shift[ID]=D;
            }
        });
        if(Reweight)LastWet=Wet;
        Elapsed+=Delta;
        for(int32 B=0;B<BoneCount;++B)Previous[B]=Pending[B];
        Last.Root=Root;Last.Basis=Basis;Last.Collar=Collar;Last.Chest=Chest;
        Last.Contacts=0;Last.MaxStretch=Last.PeakSpeed=0;
        GroomHandContacts=0;
        Last.Tip=Last.Knot=Last.TempleTip=FVector::ZeroVector;
        int32 Back=0,Knot=0,Temple=0;
        for(const auto& G:Chains)
        {
            Last.Contacts+=G.contacts;
            GroomHandContacts+=G.handContacts;
            Last.MaxStretch=std::max(Last.MaxStretch,G.stretch);
            Last.PeakSpeed=std::max(Last.PeakSpeed,G.speed);
            FVector D=(Render[G.first+G.end-1]-G.pt[G.end-1].warm).vec()*100.;
            if(G.kind==0){Last.Tip+=D;++Back;}
            if(G.kind==4){Last.Knot+=D;++Knot;}
            if(G.kind==2){Last.TempleTip+=D;++Temple;}
        }
        Last.Tip/=double(std::max(1,Back));
        Last.Knot/=double(std::max(1,Knot));
        Last.TempleTip/=double(std::max(1,Temple));
        Last.Ready=Ready=true;
    }
};
