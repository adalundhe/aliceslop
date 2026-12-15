// Included once, by OrraAI.cpp. All timings are seconds and distances are cm.
namespace OrraAI
{
enum ETechnique : int32
{
    Toll, Lantern, Cuff, Rush, Bite, Leap, Swoop, Chill, Undertow, Breach,
    Measure, Stitch, Shears, Train, Bloom, Root, Pollen, Charge, Rattle, Debris,
    Imitate, Reprise, Crossing, Downbeat, Refrain, Silence,
    Alarm, Handbell, Lid, Hinge, ShieldBash, ShieldSweep,
    FirstVoice, Answer, StiltStride, StiltSweep,
    CableDrop, BrushArc, CinderShower, BridalRise, LacePulse, Tentacle,
    LongExposure, BellowsSnap, Tripod,
    Writ, Maw, Skin, Mourning, Eel, Dirge, Tongue, Brace, Discord, Stomp,
    Wick, Snuff, Sear, Tollpath, Keys, Crypt, Spout, Spasm, Drain, TechniqueCount
};

struct FTechnique
{
    const TCHAR* Label;
    EShape Shape;
    float Wind, Swing, Recovery, Damage, Guard, Reach, Width;
    bool Parry;
};

// Telegraph, contact and recovery are separate. Instantly parrying any active
// hit can replace Swing with Stun, including on the final frame of a charge.
static constexpr FTechnique Moves[] = {
    {TEXT("Bell stroke"),   EShape::Arc,  .68f,.19f,.91f,13,22, 190, 60,true},
    {TEXT("Lantern fall"),  EShape::Disc,1.10f,.18f,1.3f,14,24, 157,  0,true},
    {TEXT("Backhand"),      EShape::Arc,  .53f,.20f,.71f,11,16, 195, 88,true},
    {TEXT("Aisle rush"),    EShape::Line, .88f,.43f,1.1f,16,28, 520, 91,true},
    {TEXT("Snap"),          EShape::Arc,  .52f,.17f,.89f,10,16, 158, 72,true},
    {TEXT("Pounce"),        EShape::Disc, .55f,.48f,1.1f,13,26, 139,  0,true},
    {TEXT("Swoop"),         EShape::Line, .94f,.58f,1.1f,15,21, 760, 95,true},
    {TEXT("Cold spot"),     EShape::Disc,1.13f,.22f,1.2f,13,21, 169,  0,true},
    {TEXT("Undertow"),      EShape::Arc,  .62f,.24f,1.0f,13,22, 227, 94,true},
    {TEXT("Breach"),        EShape::Disc, .91f,.21f,1.3f,15,28, 170,  0,false},

    {TEXT("Measure"),       EShape::Arc,  .78f,.18f,.36f,13,23, 285, 62,true},
    {TEXT("Return stitch"), EShape::Arc,  .59f,.22f,1.4f,18,32, 316,103,true},
    {TEXT("Hem sweep"),     EShape::Ring,1.16f,.28f,1.2f,21,40, 313,160,false},
    {TEXT("Bridal train"),  EShape::Line, .93f,.53f,1.3f,19,32, 850,143,true},
    {TEXT("Blossom"),       EShape::Arc,  .68f,.27f,1.2f,16,25, 286,100,true},
    {TEXT("Root spring"),   EShape::Disc, .72f,.47f,1.6f,20,35, 196,  0,true},
    {TEXT("Pollen fall"),   EShape::Disc,1.19f,.36f,1.1f,18,26, 223,  0,false},
    {TEXT("Last carriage"), EShape::Line,1.23f,.82f,2.2f,25,53,1620,209,false},
    {TEXT("Rail shock"),    EShape::Ring,1.14f,.24f,1.8f,20,40, 270,244,false},
    {TEXT("Falling irons"), EShape::Disc,1.38f,.29f,1.7f,19,29, 194,  0,false},

    {TEXT("Copy / quick"),  EShape::Arc,  .56f,.18f,.88f,11,19, 230, 67,true},
    {TEXT("Copy / heavy"),  EShape::Arc,  .91f,.24f,1.2f,18,32, 289,106,true},
    {TEXT("Copy / reel"),   EShape::Line, .77f,.45f,1.0f,14,24, 630,106,true},
    {TEXT("Downbeat"),      EShape::Line,1.05f,.16f,1.4f,19,32,1830, 89,true},
    {TEXT("Refrain"),       EShape::Disc,1.22f,.25f,1.5f,17,28, 196,  0,false},
    {TEXT("Silence"),       EShape::Arc,  .69f,.21f,1.1f,14,28, 257,123,true},

    {TEXT("Raise the alarm"),EShape::Disc,1.32f,.18f,1.1f,10,15,315,  0,true},
    {TEXT("Bell clapper"),  EShape::Arc,  .65f,.18f,.93f,11,18, 178, 63,true},
    {TEXT("Coffin spring"), EShape::Line, .81f,.33f,1.5f,19,34, 463,117,true},
    {TEXT("Snapping lid"),  EShape::Arc,  .93f,.25f,1.2f,17,34, 223, 99,false},
    {TEXT("Shield bash"),   EShape::Arc,  .85f,.26f,1.3f,15,39, 212, 56,true},
    {TEXT("Iron sweep"),    EShape::Arc, 1.07f,.26f,1.5f,17,36, 279,104,false},
    {TEXT("First voice"),   EShape::Disc,1.10f,.22f,.27f,12,19, 196,  0,false},
    {TEXT("Answering hymn"),EShape::Ring, .86f,.26f,1.5f,16,27, 316,115,false},
    {TEXT("Stilt lunge"),   EShape::Line, .82f,.21f,1.3f,19,29, 580, 77,true},
    {TEXT("Scissor step"),  EShape::Arc,  .79f,.21f,1.0f,14,26, 261, 79,true},
    {TEXT("Sootfall"),      EShape::Disc, .73f,.43f,.68f,17,27, 162,  0,true},
    {TEXT("Brush sweep"),   EShape::Arc,  .65f,.20f,1.3f,13,20, 269,122,true},
    {TEXT("Cinder shower"), EShape::Ring,1.09f,.43f,.91f,12,17, 276,117,false},
    {TEXT("Rising veil"),   EShape::Disc,1.17f,.28f,1.6f,14,25, 242,  0,false},
    {TEXT("Lace pulse"),    EShape::Ring,1.05f,.32f,1.7f,16,28, 227,107,false},
    {TEXT("Tendril lash"),  EShape::Arc,  .66f,.15f,1.2f,11,17, 183, 75,true},
    {TEXT("Long exposure"), EShape::Arc, 1.56f,.10f,1.8f,21,29,1740, 20,true},
    {TEXT("Bellows snap"),  EShape::Arc,  .61f,.17f,1.1f,11,17, 205, 62,true},
    {TEXT("Tripod thrust"), EShape::Line, .86f,.17f,1.2f,15,24, 418, 74,true},
    {TEXT("Writ of arrest"),EShape::Line,.86f,.22f,1.4f,14,31,596,75,true},
    {TEXT("Swallow"),       EShape::Arc,1.04f,.27f,1.6f,20,30,266,108,false},
    {TEXT("Shed skin"),     EShape::Ring,.78f,.24f,1.0f,13,16,201,105,false},
    {TEXT("Mourning line"), EShape::Line,.91f,.21f,1.1f,14,24,940,80,true},
    {TEXT("Eel rush"),      EShape::Line,.66f,.48f,1.2f,16,21,652,95,true},
    {TEXT("Death peal"),    EShape::Ring,.93f,.29f,1.1f,12,30,457,165,false},
    {TEXT("Grave tongue"),  EShape::Line,.83f,.21f,1.1f,14,32,641,70,true},
    {TEXT("Bearing down"),  EShape::Line,.96f,.49f,1.8f,19,49,644,101,true},
    {TEXT("Broken octave"), EShape::Line,1.32f,.33f,1.0f,16,28,1550,144,true},
    {TEXT("Stilt burial"),  EShape::Disc,.93f,.48f,1.2f,17,28,161,0,false},
    {TEXT("Pin the shade"), EShape::Disc,1.31f,.28f,1.3f,15,25,172,0,false},
    {TEXT("Snuff"),         EShape::Arc,.63f,.17f,1.1f,12,19,229,113,true},
    {TEXT("Burnt offering"),EShape::Line,.95f,.61f,1.4f,16,28,832,115,true},
    {TEXT("Dead man's walk"),EShape::Disc,1.22f,.45f,1.6f,22,30,164,0,false},
    {TEXT("Seven keys"),    EShape::Arc,.71f,.19f,.93f,15,28,239,80,true},
    {TEXT("Open the vault"),EShape::Ring,1.23f,.36f,1.3f,16,20,374,157,false},
    {TEXT("Black spout"),   EShape::Line,.89f,.33f,1.43f,15,21,1250,89,true},
    {TEXT("Break the jaw"), EShape::Arc,.62f,.18f,1.23f,16,24,225,74,true},
    {TEXT("In the splash"), EShape::Disc,1.04f,.51f,1.7f,19,23,220,0,false}
};
static_assert(UE_ARRAY_COUNT(Moves) == TechniqueCount);

static FVector Facing(float Yaw)
{
    const float A=FMath::DegreesToRadians(Yaw);
    return FVector(FMath::Cos(A),FMath::Sin(A),0);
}

static void Face(FOrraEnemy& E, FVector Direction, float Degrees)
{
    if (Direction.SizeSquared2D()>1)
        E.Yaw=FMath::FixedTurn(E.Yaw, float(Direction.Rotation().Yaw), Degrees);
}

static void Enter(FOrraEnemy& E, EAct State, float Duration=0)
{
    E.State=State;
    E.Timer=E.Duration=Duration;
}

static float EyeHeight(EKind K)
{
    if (K==EKind::Crawler || K==EKind::Drowned) return 63;
    if (K==EKind::Shade || K==EKind::Choir || K==EKind::Veil || K==EKind::Sweep) return 55;
    if (K==EKind::Mimic) return 82;
    if (K==EKind::Penitent) return 228;
    if (K==EKind::Hearse) return 218;
    return 146;
}

static bool IsRush(int32 Move)
{
    return Move==Eel || Move==Brace || Move==Sear || Move==Writ || Move==Rush || Move==Swoop || Move==Train || Move==Charge || Move==Crossing || Move==Lid;
}

static bool IsLeap(int32 Move)
{
    return Move==Stomp || Move==Leap || Move==Root || Move==CableDrop;
}

static FVector Bound(const FOrraEnemy& E, FVector P)
{
    const FVector V=P-E.Home;
    if (V.SizeSquared2D()>FMath::Square(E.Radius))
    {
        const FVector Edge=E.Home+V.GetSafeNormal2D()*E.Radius;
        P.X=Edge.X;
        P.Y=Edge.Y;
    }
    return P;
}

// All ground movement, including the path preview for a charge, uses the
// same floor and obstruction tests. Prowlers can drop by committing to Leap.
static bool Footing(const FOrraSim& S, const FOrraEnemy& E, FVector From, FVector& P)
{
    if (E.Kind==EKind::Drowned || E.Kind==EKind::Veil)
    {
        if (!S.Water(P)) return false;
        P.Z=From.Z;
    }
    else if (E.Kind!=EKind::Shade && E.Kind!=EKind::Moth && E.Kind!=EKind::Choir && E.Kind!=EKind::Sweep)
    {
        P.Z=From.Z;
        const float Floor=S.Ground(P);
        if (Floor<-4900 || Floor<From.Z-88) return false;
        P.Z=Floor;
    }
    return !S.Solid(P, E.Kind==EKind::Hearse ? 90.f : 36.f);
}

static void Walk(const FOrraSim& S, FOrraEnemy& E, FVector Goal, float Distance, float Side)
{
    Goal=Bound(E,Goal);
    const FVector V=Goal-E.Pos;
    const float Dt=E.TravelStep;
    if(S.Time-E.LastWalk>Dt*1.75f)E.Approach=FVector::ZeroVector;
    E.LastWalk=S.Time;
    const float Mass=FMath::Sqrt(E.Resistance());
    const double Push=E.Kind==EKind::Hearse?731.:
        E.Kind==EKind::Paper?5990.:E.Kind==EKind::Widow?3720.:3190./Mass;
    const FVector Desired=V.GetSafeNormal2D()*(Distance/Dt);
    E.Approach+=(Desired-E.Approach).GetClampedToMaxSize(Push*Dt);
    const float Travel=FMath::Min(float(E.Approach.Size2D()*Dt),float(V.Size2D()));
    if (Travel<.01f) return;
    const FVector Forward=E.Approach.GetSafeNormal2D();
    const FVector Lateral(-Forward.Y*Side,Forward.X*Side,0);
    const FVector Deltas[]={Forward, (Forward+Lateral)*.7071, (Forward-Lateral)*.7071, Lateral, -Lateral};
    for (const FVector& Delta : Deltas)
    {
        FVector Next=Bound(E,E.Pos+Delta*Travel);
        if ((Next-E.Pos).SizeSquared2D()<.01) continue;
        if (!Footing(S,E,E.Pos,Next)) continue;
        E.Pos=Next;
        E.Approach=Delta*E.Approach.Size2D();
        return;
    }
}

static void Investigate(FOrraSim& S, FOrraEnemy& E, FVector Point, float Suspicion, float Duration)
{
    E.Seen=Point;
    E.Suspicion=FMath::Max(E.Suspicion,Suspicion);
    E.SearchUntil=S.Time+Duration;
}

// Integrate at eye height, including a sample halfway across a canal. A
// guard on a bridge can look over the bank. Close silhouettes remain clear.
static float Transmission(const FOrraSim& S,FVector Eye,FVector Target,float Dist)
{
    if(Dist<265) return 1.f;
    const float Density=(S.FogBank(Eye)+2*S.FogBank((Eye+Target)*.5)+S.FogBank(Target))*.25f;
    return 1-.55f*Density*FMath::SmoothStep(265.f,845.f,Dist);
}

// Inspect each disturbance only once per witness. Seeing a body gives a
// place to investigate, never the current location of its attacker.
static void Inspect(FOrraSim& S, FOrraEnemy& E, FVector Eye, FVector Forward, int32 Id)
{
    if (E.Boss() || E.Alert || S.Time<E.InspectAt) return;
    E.InspectAt=S.Time+.31f+.037f*(Id%5);
    auto Evidence=[&](FVector P)
    {
        if ((P-E.Pos).SizeSquared()>1000*1000 || FVector::DotProduct(Forward,(P-E.Pos).GetSafeNormal2D())<.48) return false;
        for (const FVector& Known : E.Investigated)
            if ((Known-P).SizeSquared()<55*55) return false;
        const FVector Mark=P+FVector(0,0,42);
        const float Dist=float((Mark-Eye).Size());
        if (Dist>1000*Transmission(S,Eye,Mark,Dist) || !S.Clear(Eye,Mark)) return false;
        E.Investigated.Add(P);
        Investigate(S,E,P,.62f,5.8f);
        return true;
    };
    for (const FOrraEnemy& Other : S.Enemies)
        if (Other.State==EAct::Dead && Evidence(Other.Pos)) return;
    for (const FVector& P : S.Disturbances)
        if (Evidence(P)) return;
}

static bool Perceive(FOrraSim& S, FOrraEnemy& E, int32 Id, float Dt, bool Rain, float Exposure)
{
    const FOrraHero& N=S.Nell;
    const FVector Eye=E.Pos+FVector(0,0,EyeHeight(E.Kind));
    const FVector Target=N.Pos+FVector(0,0,N.Swimming ? 60 : N.Sneak ? 80 : 116);
    const FVector Forward=Facing(E.Yaw);
    const float Dist=float((Target-Eye).Size());
    const float Dot=float(FVector::DotProduct(Forward,(Target-Eye).GetSafeNormal2D()));
    const bool Nearby=Dist<125;
    const bool Splash=(E.Kind==EKind::Drowned || E.Kind==EKind::Veil) && N.Swimming;
    const bool Beneath=E.Kind==EKind::Sweep && Target.Z<Eye.Z && (Target-Eye).Size2D()<375;
    const float Light=.25f+.75f*Exposure;
    const float Air=Splash ? 1.f : Transmission(S,Eye,Target,Dist);
    const float Range=(E.Boss() ? E.Radius*2+220 : E.Alert ? 1950 :
        1900*Light*(N.Sneak ? .63f : 1.f)*(Rain ? .82f : 1.f)+110)*Air;
    const bool InView=E.Boss() || Nearby || Splash || Beneath || Dot>(E.Alert ? -.20f : .54f);
    const bool Sight=InView && (E.Kind!=EKind::Veil || N.Swimming) && Dist<Range && S.Clear(Eye,Target);
    if (Sight)
    {
        const float Motion=N.Vel.SizeSquared2D()>320*320 ? 1.55f : 1.f;
        const float Rate=(.67f+1.9f*(1-Dist/Range))*Motion*Light*Air*(N.Sneak ? .51f : 1.f)
            *(Beneath || E.Kind==EKind::Veil ? 2.25f : 1.f);
        const bool Forced=E.Boss() || E.HitFlash>0 || E.Alert || (Nearby && !N.Sneak);
        E.Suspicion=Forced ? 1.f : FMath::Min(1.f,E.Suspicion+Dt*Rate);
        E.Seen=N.Pos;
        E.LastSight=S.Time;
        if (E.Suspicion>=1.f) E.Alert=true;
        E.SearchUntil=S.Time+(E.Alert ? 5.2f : 2.4f);
        E.HeardThrough=S.LastSound;
        return true;
    }

    // Sound has a finite source, is damped by masonry and rain, and can
    // turn a guard toward a clue but cannot confirm an unseen target.
    if (S.Time-E.LastSight>.24f)
    {
        Inspect(S,E,Eye,Forward,Id);
        float Best=0;
        for (const FOrraNoise& Noise : S.Noises)
        {
            if (Noise.Serial<=E.HeardThrough || S.Time-Noise.Time>.65f) continue;
            const float Distance=float((E.Pos-Noise.Pos).Size());
            if (Distance>=Noise.Range || Noise.Range<=0) continue;
            float Reach=Noise.Range*S.SoundCarry(Noise.Pos,E.Pos);
            if (!S.Clear(Eye,Noise.Pos+FVector(0,0,72))) Reach*=.12f;
            if (Distance>=Reach) continue;
            const float Strength=1.f-Distance/Reach;
            if (Strength<=Best) continue;
            Best=Strength;
            Investigate(S,E,Noise.Pos,.26f+.41f*Strength,3.6f);
        }
        E.HeardThrough=S.LastSound;
        // Only first-hand sightings can be shared, preventing a squad from
        // keeping one another alerted forever after the player slips away.
        if (Best==0 && !E.Alert)
        {
            for (const FOrraEnemy& Ally : S.Enemies)
            {
                if (Ally.Kind==EKind::Caller || !Ally.Active || !Ally.Alert || Ally.HP<=0 || S.Time-Ally.LastSight>.22f) continue;
                const float CallRadius=1050.f*S.SoundCarry(Ally.Pos,E.Pos);
                if ((E.Pos-Ally.Pos).SizeSquared()>CallRadius*CallRadius) continue;
                if (!S.Clear(Eye,Ally.Pos+FVector(0,0,EyeHeight(Ally.Kind)))) continue;
                Investigate(S,E,Ally.Seen,.74f,3.6f);
                break;
            }
        }
    }
    if (E.HitFlash>0 && !E.Alert) Investigate(S,E,N.Pos,.81f,4.4f);
    if (S.Time>=E.SearchUntil)
    {
        E.Alert=false;
        E.Suspicion=FMath::Max(0.f,E.Suspicion-.71f*Dt);
    }
    return false;
}
}

namespace OrraAI
{
static bool Begin(FOrraSim& S, FOrraEnemy& E, ETechnique Technique)
{
    const FTechnique& Move=Moves[Technique];
    FVector Aim=E.Seen;
    const FVector Dir=(Aim-E.Pos).GetSafeNormal2D();
    if (IsRush(Technique))
    {
        // Walk the actual line before publishing its footprint. A low wall
        // or a missing section of a bridge shortens both the cue and the hit.
        const float Distance=float((Aim-E.Pos).Size2D());
        const FVector End=Bound(E,E.Pos+Dir*FMath::Min(Move.Reach,Distance+260));
        FVector Last=E.Pos;
        const int32 Steps=FMath::Max(1,FMath::CeilToInt(float((End-Last).Size2D())/44));
        for (int32 N=1; N<=Steps; ++N)
        {
            FVector P=FMath::Lerp(E.Pos,End,float(N)/Steps);
            if (!Footing(S,E,Last,P)) break;
            Last=P;
        }
        if ((Last-E.Pos).Size2D()+Move.Width<Distance) return false;
        Aim=Last;
    }
    else if (IsLeap(Technique))
    {
        Aim=Bound(E,Aim);
        Aim.Z=S.Ground(Aim,36);
        if (Technique==CableDrop && Aim.Z>E.Home.Z-105) return false;
        if (Aim.Z<-4900 || Aim.Z-E.Pos.Z>172 || E.Pos.Z-Aim.Z>880 || S.Solid(Aim,36)) return false;
        if (!S.Clear(E.Pos+FVector(0,0,85),Aim+FVector(0,0,85))) return false;
    }
    else if (Technique==Answer) Aim=E.Aim; // A second chord surrounds the first one's hole.
    else if (Technique==StiltStride || Technique==Tripod) Aim=E.Pos+Dir*Move.Reach;
    else if (Technique==CinderShower)
    {
        Aim=E.Pos;
        Aim.Z=S.Ground(Aim);
        if (Aim.Z<-4900) return false;
    }
    else if (Technique==BridalRise || Technique==LacePulse)
    {
        Aim=Bound(E,Aim);
        if (Technique==LacePulse)
        {
            Aim.X=E.Pos.X;
            Aim.Y=E.Pos.Y;
        }
        if (!S.Water(Aim) || S.Solid(Aim,36) ||
            !S.Clear(E.Pos+FVector(0,0,55),Aim+FVector(0,0,55))) return false;
    }
    else if (Technique==Alarm || Move.Shape==EShape::Ring) Aim=E.Pos;
    else if (Move.Shape==EShape::Disc && S.Nell.Grounded)
    {
        const float Floor=S.Ground(Aim,45);
        if (Floor>-4900) Aim.Z=Floor;
    }
    if(Technique==Tollpath)
    {
        // The hearse bell remembers three places, never a moving target.
        for(int K=0;K<3;K++)
        {
            E.Echo[K]=Aim;
            for(const auto& H:S.History)
                if(H.Move==EMove::Walk && H.Time<=S.Time-.68f*(K+1) &&
                   S.Clear(E.Pos+FVector(0,0,125),H.Pos+FVector(0,0,93))) E.Echo[K]=H.Pos;
        }
    }
    E.Origin=E.Pos;
    E.Aim=Aim;
    Face(E,Dir,360);
    E.Shape=Move.Shape;
    E.Width=Move.Width;
    E.Reach=Move.Reach;
    E.Move=Technique;
    E.Parryable=Move.Parry;
    E.Connected=false;
    E.Visible=true;
    ++E.Pattern;
    Enter(E,EAct::Wind,Move.Wind);
    return true;
}

static bool Contact(const FOrraSim& S, const FOrraEnemy& E)
{
    const FVector Feet=S.Nell.Pos;
    const FVector ToNell=Feet-E.Pos;
    const float Vertical=E.Kind==EKind::Drowned ? 226.f : E.Kind==EKind::Veil ? 107.f : 148.f;
    if (E.Kind==EKind::Veil && !S.Nell.Swimming) return false;
    if (E.Move==LongExposure && E.LastSight!=S.Time) return false;
    if(E.Move==Tollpath)
        for(FVector P:E.Echo)
            if((Feet-P).Size2D()<=E.Reach && FMath::Abs(Feet.Z-P.Z)<135 &&
                S.Clear(E.Pos+FVector(0,0,125),Feet+FVector(0,0,94)))return true;
    switch (E.Shape)
    {
    case EShape::Arc:
        if (FMath::Abs(ToNell.Z)>Vertical || ToNell.Size2D()>E.Reach) return false;
        if (ToNell.Size2D()>50 && FVector::DotProduct(Facing(E.Yaw),ToNell.GetSafeNormal2D())
            <FMath::Cos(FMath::DegreesToRadians(E.Width))) return false;
        break;
    case EShape::Line:
    {
        const FVector Span=E.Aim-E.Origin;
        const double T=FMath::Clamp(FVector::DotProduct(Feet-E.Origin,Span)/FMath::Max(1.0,Span.SizeSquared()),0.,1.);
        const FVector Distance=Feet-(E.Origin+Span*T);
        if (Distance.Size2D()>E.Width || FMath::Abs(Distance.Z)>Vertical) return false;
        if (IsRush(E.Move) && ToNell.Size2D()>E.Width+39) return false;
        break;
    }
    case EShape::Disc:
        if (IsLeap(E.Move) && E.Timer>.09f) return false;
        if ((Feet-E.Aim).Size2D()>E.Reach || FMath::Abs(Feet.Z-E.Aim.Z)>Vertical) return false;
        break;
    case EShape::Ring:
        if (FMath::Abs(Feet.Z-E.Aim.Z)>107 || FMath::Abs((Feet-E.Aim).Size2D()-E.Reach)>E.Width) return false;
        break;
    }
    return S.Clear(E.Pos+FVector(0,0,EyeHeight(E.Kind)),Feet+FVector(0,0,S.Nell.Swimming ? 55 : 94));
}

// The caller is silent until contact. Interrupting the windup or parrying
// the first pulse prevents both damage and the summons.
static void SoundBell(FOrraSim& S, FOrraEnemy& E)
{
    E.BellReadyAt=S.Time+6.3f;
    S.Burst(E.Pos+FVector(0,0,196),FLinearColor(1.f,.65f,.12f),TEXT("ALARM"));
    for (FOrraEnemy& Ally : S.Enemies)
    {
        if (&Ally==&E || Ally.Boss() || !Ally.Active || Ally.HP<=0 || Ally.Kind==EKind::Mimic) continue;
        float Reach=S.Wet(E.Pos) || S.Wet(Ally.Pos) ? 1260.f : 2120.f;
        if (!S.Clear(E.Pos+FVector(0,0,144),Ally.Pos+FVector(0,0,EyeHeight(Ally.Kind)))) Reach*=.29f;
        if ((Ally.Pos-E.Pos).Size()>Reach || (Ally.Alert && S.Time-Ally.LastSight<.24f)) continue;
        Investigate(S,Ally,E.Seen,1.f,6.2f);
        Ally.Alert=true;
    }
}

static bool Busy(FOrraSim& S, FOrraEnemy& E, int32 Id, float Dt)
{
    if (E.State==EAct::Idle || E.State==EAct::Seek) return false;
    E.Timer=FMath::Max(0.f,E.Timer-Dt);
    if (E.State==EAct::Stun || E.State==EAct::Recover)
    {
        if (E.Timer<=0) Enter(E,EAct::Seek);
        return true;
    }
    const FTechnique& Move=Moves[E.Move];
    const bool RingBell=E.State==EAct::Wind && E.Move==Alarm;
    if (E.State==EAct::Wind)
    {
        if (E.Move==LongExposure && E.LastSight!=S.Time)
        {
            // Even a brief occlusion spoils the whole exposure.
            Enter(E,EAct::Recover,1.05f);
            return true;
        }
        if (E.Move==BridalRise || E.Move==LacePulse)
        {
            const float Rise=1-E.Timer/Move.Wind;
            E.Pos=FMath::Lerp(E.Origin,E.Aim,Rise*Rise);
        }
        // Arc attacks turn for the first third of their tell. Other shapes
        // are committed at first sight, so the displayed target never jumps.
        if (E.Shape==EShape::Arc && E.Move!=LongExposure && E.Timer>Move.Wind*.65f && E.LastSight==S.Time)
            Face(E,E.Seen-E.Pos,126*Dt);
        if (E.Timer>0) return true;
        Enter(E,EAct::Swing,Move.Swing);
    }
    if (IsRush(E.Move) || IsLeap(E.Move))
    {
        const float T=1-E.Timer/Move.Swing;
        // A carriage gathers momentum into the end of the lane. A
        // lunging animal snaps forward and has to catch itself.
        // The last term gives the carriage zero speed at the far end.
        const float Travel=IsLeap(E.Move)?T:E.Kind==EKind::Hearse?T*(.37f+.63f*T)+1.63f*FMath::Pow(T,8.f)*(1-T):
            E.Kind==EKind::Paper?T*T*(3-2*T):T*(1.48f-.48f*T);
        FVector P=FMath::Lerp(E.Origin,E.Aim,Travel);
        if (IsLeap(E.Move))
        {
            if (E.Move==CableDrop) P.Z=FMath::Lerp(E.Origin.Z,E.Aim.Z,T*T);
            else P.Z+=(E.Move==Leap ? 174.f : 245.f)*4*T*(1-T);
        }
        else if (!Footing(S,E,E.Pos,P))
        {
            Enter(E,EAct::Recover,Move.Recovery);
            return true;
        }
        E.Pos=P;
    }
    if (!E.Connected && Contact(S,E))
    {
        E.Connected=true;
        S.HitNell(Id,Move.Damage,Move.Guard,E.Parryable);
        if (E.State!=EAct::Swing)
        {
            if (IsLeap(E.Move) && E.State==EAct::Stun) E.Pos=E.Aim;
            if (E.Kind==EKind::Paper && E.State==EAct::Stun)
            {
                // The puppet's parry pulls Vesper off balance as well.
                for (FOrraEnemy& Master : S.Enemies)
                    if (Master.Kind==EKind::Vesper && Master.Active && Master.HP>0)
                    {
                        Master.Vulnerable=true;
                        Enter(Master,EAct::Stun,1.16f);
                    }
            }
            return true;
        }
    }
    if (RingBell) SoundBell(S,E);
    if (E.Timer<=0)
    {
        Enter(E,EAct::Recover,Move.Recovery);
        if (E.Move==CableDrop) E.BrushPending=true;
        if (E.Kind==EKind::Veil) E.ReadyAt=S.Time+Move.Recovery+1.f;
        if (E.Kind==EKind::Plate) E.ReadyAt=S.Time+Move.Recovery+.51f;
        if (E.Kind==EKind::Widow) E.ReadyAt=S.Time+Move.Recovery+1.44f;
        if (E.Kind==EKind::Vesper) E.ReadyAt=S.Time+Move.Recovery+(E.HP>E.MaxHP*.52f ? .93f : .52f);
        if (E.Move==Answer) E.ReadyAt=S.Time+Move.Recovery+.95f;
    }
    return true;
}

// Understudy copies the last meaningful action after a readable delay.
// Only actions actually observed are saved. A defensive player can draw
// the double into a block, a dash or a one-hit parry rather than a heavy.
static void Imitation(FOrraSim& S, FOrraEnemy& E, bool Sight)
{
    E.CopiedStride=FVector::ZeroVector;
    if (!Sight)
    {
        E.CopiedThrough=S.Time;
        E.Mimic=EMove::Walk;
        return;
    }
    if (S.Time>E.MimicUntil) E.Mimic=EMove::Walk;
    for (const FOrraAction& A : S.History)
    {
        if (A.Time>S.Time-.46f) continue;
        if (A.Move==EMove::Walk)
        {
            // A mirror reverses approach/retreat along the line of sight,
            // preserving lateral motion in the floor's coordinate system.
            if (A.Time>=S.Time-.72f)
            {
                const FVector Axis=(E.Pos-A.Pos).GetSafeNormal2D();
                E.CopiedStride=A.Dir-Axis*(2*FVector::DotProduct(Axis,A.Dir));
                E.CopiedStride.Z=0;
            }
            continue;
        }
        if (A.Time<=E.CopiedThrough) continue;
        E.CopiedThrough=A.Time;
        E.Mimic=A.Move;
        E.MimicUntil=S.Time+.83f;
    }
}

static void Fight(FOrraSim& S, FOrraEnemy& E, int32 Id, float Dt)
{
    const FVector Delta=E.Seen-E.Pos;
    const float Distance=float(Delta.Size2D());
    const float DZ=float(FMath::Abs(Delta.Z));
    const FVector To=Delta.GetSafeNormal2D();
    const float Side=(Id+E.Pattern/2)%2==0 ? 1.f : -1.f;
    const FVector Left(-To.Y*Side,To.X*Side,0);
    const bool Late=E.HP<E.MaxHP*.52f;
    bool Ready=S.Time>=E.ReadyAt;
    Face(E,Delta,(E.Kind==EKind::Hearse ? 125 : E.Kind==EKind::Warden ? 102 : 330)*Dt);
    float Speed=226, Stop=145;
    FVector Offset=FVector::ZeroVector;

    // Local initiative, spacing and flanks. Already committed enemies follow
    // through, while reinforcements angle around the player instead of queuing.
    int32 Pressing=0;
    const FOrraEnemy* Conductor=nullptr;
    const FOrraEnemy* Protected=nullptr;
    double BestAid=1000;
    for (const FOrraEnemy& Ally : S.Enemies)
    {
        if (&Ally==&E || !Ally.Active || Ally.HP<=0) continue;
        if (Ally.Kind==EKind::Vesper) Conductor=&Ally;
        const FVector Gap=E.Pos-Ally.Pos;
        const float Spacing=float(Gap.Size2D());
        if (E.Kind==EKind::Warden && !Ally.Boss() && Ally.Alert && Ally.Kind!=EKind::Warden &&
            FMath::Abs(Gap.Z)<220 && Spacing<1050)
        {
            const double Priority=Spacing-(Ally.Kind==EKind::Caller || Ally.Kind==EKind::Choir ? 375 : 0);
            if (Priority<BestAid && S.Clear(E.Pos+FVector(0,0,127),Ally.Pos+FVector(0,0,104)))
            {
                Protected=&Ally;
                BestAid=Priority;
            }
        }
        if (Spacing<151 && FMath::Abs(Gap.Z)<146)
            Offset+=(Spacing<1 ? Left : Gap.GetSafeNormal2D())*(151-Spacing)*1.6;
        if (E.Boss() || !Ally.Alert || (Ally.Pos-E.Seen).Size2D()>1350) continue;
        if (Ally.State==EAct::Wind || Ally.State==EAct::Swing)
        {
            ++Pressing;
            if (Ally.State==EAct::Wind && Ally.Duration-Ally.Timer<.48f) Ready=false;
        }
    }
    if (Pressing>=2) Ready=false;
    if (!E.Boss() && Pressing>0 && (!Ready || Distance>310))
    {
        Stop=245;
        Offset+=Left*260;
    }
    auto Try=[&](ETechnique M){ return Ready && Begin(S,E,M); };
    switch (E.Kind)
    {
    case EKind::Watch:
        if (Distance>209 && Distance<526 && DZ<128 && Try(Writ)) return;
        if ((DZ>115 || (Distance>580 && E.Pattern%3==0)) && Distance<1550 && Try(Lantern)) return;
        if (DZ<138 && Distance<179 && Try(Toll)) return;
        break;
    case EKind::Usher:
        Speed=272;
        if (Distance<255 && DZ<138 && E.Pattern%2 && Try(Maw)) return;
        if (Distance<187 && DZ<136 && Try(Cuff)) return;
        if (Distance>235 && Distance<512 && DZ<90 && Try(Rush)) return;
        if (Distance>320) Offset+=Left*150;
        break;
    case EKind::Crawler:
        Speed=315;
        if (Distance<294 && DZ<107 && E.Pattern%3==1 && Try(Skin)) return;
        Stop=115;
        if (Distance<150 && DZ<115 && Try(Bite)) return;
        if (Distance<712 && Try(Leap)) return;
        break;
    case EKind::Shade:
        Stop=370;
        if (Distance<930 && E.Pattern%3==2 && Try(Mourning)) return;
        Speed=285;
        Offset+=Left*200;
        if (Distance<744 && DZ<143 && E.Pattern%2==0 && Try(Swoop)) return;
        if (Distance<1380 && Try(Chill)) return;
        break;
    case EKind::Drowned:
        Speed=280;
        if (Distance<584 && Distance>212 && DZ<139 && E.Pattern%2 && Try(Eel)) return;
        if (Distance<213 && DZ<224 && Try(Undertow)) return;
        if (Distance<732 && DZ<277 && Try(Breach)) return;
        break;
    case EKind::Caller:
        Speed=212;
        Stop=560;
        if (S.Time>=E.BellReadyAt && Distance<1510 && Try(Alarm)) return;
        if (Distance<172 && DZ<130 && Try(Handbell)) return;
        if (Distance>291 && Distance<633 && DZ<105 && Try(Dirge)) return;
        Offset+=Left*150;
        break;
    case EKind::Mimic:
        Speed=152;
        if (E.Pattern>0 && (Distance>180 || E.Pattern%3==2) && E.Move!=Tongue && Distance<632 && DZ<117 && Try(Tongue)) return;
        if ((E.Pattern==0 || Distance>222) && Distance<454 && DZ<105 && Try(Lid)) return;
        if (Distance<221 && DZ<140 && Try(Hinge)) return;
        break;
    case EKind::Warden:
    {
        // A slow turn gives Nell room to get around the shield. The guard
        // steps between an exposed singer and their threat when possible.
        const bool Front=FVector::DotProduct(Facing(E.Yaw),To)>.71;
        if (Front && Distance>280 && Distance<592 && DZ<118 && Try(Brace))return;
        if (Front && DZ<138 && E.Pattern%2 && Distance<268 && Try(ShieldSweep)) return;
        if (Front && DZ<138 && Distance<209 && Try(ShieldBash)) return;
        if (Protected && Distance>230)
        {
            const FVector Gap=E.Seen-Protected->Pos;
            const FVector Screen=Protected->Pos+Gap.GetSafeNormal2D()*FMath::Min(215.,Gap.Size2D()*.55);
            Walk(S,E,Screen,270*Dt,Side);
            return;
        }
        Speed=151;
        break;
    }
    case EKind::Choir:
        Speed=189;
        Stop=780;
        Offset+=Left*190;
        if (Distance<1630 && Try(E.Pattern%3==2?Discord:E.Pattern%3==1?Answer:FirstVoice)) return;
        break;
    case EKind::Penitent:
        Speed=451;
        Stop=352;
        if (E.FlankedAt!=E.Pattern && Distance<903)
        {
            E.FlankedAt=E.Pattern;
            E.FlankUntil=S.Time+.86f;
        }
        if (Distance>546 && Distance<818 && E.Move!=Stomp && Try(Stomp))return;
        if (Distance<242 && DZ<139 && Try(StiltSweep)) return;
        if (S.Time<E.FlankUntil) Offset+=Left*490;
        else if (Distance<565 && DZ<135 && Try(StiltStride)) return;
        break;
    case EKind::Sweep:
        Speed=258;
        Stop=77;
        if (E.BrushPending)
        {
            E.BrushPending=false;
            if (Distance<263 && DZ<143 && Try(BrushArc)) return;
        }
        if (E.Pos.Z<E.Home.Z-5) return;
        if (Distance>164 && Distance<390 && E.Move!=CinderShower && Try(CinderShower)) return;
        if (Distance<398 && Try(CableDrop)) return;
        break;
    case EKind::Veil:
        Stop=127;
        Speed=213;
        if (Distance<177 && DZ<101 && Try(Tentacle)) return;
        if (Distance>126 && Distance<325 && E.Move!=LacePulse && Try(LacePulse)) return;
        if (Distance<547 && Try(BridalRise)) return;
        break;
    case EKind::Plate:
        Speed=207;
        Stop=764;
        if (Distance<200 && DZ<140 && Try(BellowsSnap)) return;
        if (Distance<414 && DZ<132 && Try(Tripod)) return;
        if (Distance<1720 && DZ<148 && Try(LongExposure)) return;
        Offset+=Left*171;
        break;
    case EKind::Moth:
        Stop=297; Speed=280; Offset+=Left*213;
        if(Distance<213 && DZ<140 && Try(Snuff))return;
        if(Distance<817 && DZ<145 && E.Pattern%2 && Try(Sear))return;
        if(Distance<1050 && Try(Wick))return;
        break;
    case EKind::Knell:
        Speed=161; Stop=185;
        if(Distance<225 && DZ<143 && Try(Keys))return;
        if(Distance<524 && Distance>230 && DZ<98 && E.Pattern%2 && Try(Crypt))return;
        if(Distance<1330 && Try(Tollpath))return;
        break;
    case EKind::Gutter:
        Speed=315; Stop=167;
        if(Distance<209 && DZ<145 && Try(Spasm))return;
        if(Distance<1240 && Try(Spout))return;
        break;
    case EKind::Vale:
        Stop=187;
        Speed=Late ? 335 : 256;
        if (Distance<290 && DZ<128)
        {
            if (E.Pattern%3==0 && Try(Measure)) return;
            if (E.Pattern%3==2 && Distance>160 && Try(Shears)) return;
            if (Try(Stitch)) return;
        }
        if (Distance>=290 && Distance<470 && DZ<100 && E.Pattern%3==2 && Try(Shears)) return;
        if (Distance>400 && Distance<826 && DZ<94 && Try(Train)) return;
        break;
    case EKind::Widow:
        Speed=Late ? 470 : 384;
        if (!Ready)
        {
            Stop=395;
            Offset+=Left*390;
        }
        if (Distance<275 && DZ<134 && Try(Bloom)) return;
        if (Distance<915 && E.Pattern%3!=2 && Try(Root)) return;
        if (Distance<1530 && Try(Pollen)) return;
        break;
    case EKind::Hearse:
        Speed=279;
        Stop=275;
        if (DZ>140 && Distance<1530 && Try(Debris)) return;
        if (Distance<488 && E.Pattern%2==1 && Try(Rattle)) return;
        if (Distance<1560 && DZ<145 && Try(Charge)) return;
        if (Distance<1250 && Try(Debris)) return;
        break;
    case EKind::Paper:
    {
        Speed=Late ? 436 : 372;
        Stop=139;
        if (Conductor)
        {
            // Reel the double in when Nell rushes Vesper, let it slip back
            // when she withdraws. This also leaves room to read both actors.
            const FVector Leash=E.Seen-Conductor->Pos;
            const float Slack=FMath::Clamp((float(Leash.Size2D())-320)*.36f,0.f,292.f);
            Stop+=Slack;
            Offset+=Leash.GetSafeNormal2D()*Slack*.5;
        }
        const bool Guard=E.Mimic==EMove::Block || E.Mimic==EMove::Parry;
        if (Guard || E.Mimic==EMove::Dodge)
        {
            Offset+=Left*(Guard ? 85 : 460);
            if (!Guard) Stop+=220;
            Ready=false;
        }
        if (DZ<137 && Distance<272 && E.Mimic==EMove::Heavy && Try(Reprise)) return;
        if (DZ<135 && Distance<221 && Try(Imitate)) return;
        if (DZ<109 && Distance<619 && (E.Mimic==EMove::Reel || E.Mimic==EMove::Jump) && Try(Crossing)) return;
        if (!Guard && E.Mimic!=EMove::Dodge && !E.CopiedStride.IsNearlyZero())
        {
            const FVector Stride=E.CopiedStride.GetSafeNormal2D();
            // Pursuit takes over past melee range. Keep a component of the
            // copied sidestep even when Nell is trying to outrun her double.
            const float Pursuit=FMath::Clamp((Distance-255.f)/430.f,0.f,1.f);
            const FVector Travel=Stride*(1.f-.68f*Pursuit)+To*Pursuit;
            Walk(S,E,E.Pos+Travel*250+Offset*.19,Speed*Dt,Side);
            return;
        }
        break;
    }
    case EKind::Vesper:
        Stop=Late ? 497 : 632;
        Speed=235;
        Offset+=Left*190;
        if (Distance<245 && DZ<134 && Try(Silence)) return;
        if (Distance<1780 && (E.Pattern%3==1 || DZ>165) && Try(Refrain)) return;
        if (Distance<1820 && Try(Downbeat)) return;
        break;
    }
    Walk(S,E,E.Seen-To*Stop+Offset,Speed*Dt,Side);
}
}

namespace OrraAI
{
static void Search(FOrraSim& S, FOrraEnemy& E, int32 Id, float Dt)
{
    E.BrushPending=false;
    const float Side=Id%2 ? 1.f : -1.f;
    const float Beat=S.Time*.62f+Id*2.4f;
    const bool Investigating=E.Suspicion>.09f && S.Time<E.SearchUntil;
    FVector Goal=E.Home;
    if (Investigating)
    {
        Goal=E.Seen;
        // Once a clue goes cold, inspect a widening area around the clue.
        if (S.Time-E.LastSight>.55f && E.SearchUntil-S.Time<2.4f)
            Goal+=Facing(Beat*126)*176;
    }
    else if (!E.Boss() && E.Kind!=EKind::Crawler && E.Kind!=EKind::Drowned && E.Kind!=EKind::Mimic)
    {
        const float R=FMath::Min(304.f,E.Radius*.32f);
        Goal+=FVector(FMath::Sin(Beat*.63f)*R,FMath::Cos(Beat*.94f)*R*.58f,0);
    }
    Enter(E,Investigating ? EAct::Seek : EAct::Idle);
    const FVector V=Bound(E,Goal)-E.Pos;
    Face(E,V,(Investigating ? 220 : 62)*Dt);
    if (V.Size2D()>44)
        Walk(S,E,Goal,(E.Alert ? 220 : Investigating ? 130 : 87)*Dt,Side);
    else if (Investigating && E.LastSight!=S.Time)
        E.Yaw+=FMath::Sin(Beat*4)*77*Dt;
}

static void Presentation(FOrraSim& S, FOrraEnemy& E)
{
    const bool Casting=E.State==EAct::Wind || E.State==EAct::Swing;
    const bool Free=E.State==EAct::Seek || E.State==EAct::Idle;
    E.Guarding=(E.Kind==EKind::Vale && ((Free && E.Alert) || (E.State==EAct::Wind && E.Move==Measure)))
        || (E.Kind==EKind::Warden && ((Free && E.Suspicion>.1f) || (E.State==EAct::Wind && E.Move==ShieldBash)))
        || (E.Kind==EKind::Paper && Free && (E.Mimic==EMove::Block || E.Mimic==EMove::Parry));
    E.Vulnerable=!E.Guarding && !(Casting && (E.Kind==EKind::Vesper || E.Move==Charge));
    if (E.HitFlash>0 || Casting) E.RevealUntil=S.Time+.66f;
    const bool Conceals=E.Kind==EKind::Widow || E.Kind==EKind::Drowned;
    E.Visible=!Conceals || !Free || S.Time<E.RevealUntil || (E.Pos-S.Nell.Pos).Size2D()<148;
}
}

const TCHAR* FOrraEnemy::MoveName() const
{
    return Move>=0 && Move<OrraAI::TechniqueCount ? OrraAI::Moves[Move].Label : TEXT("");
}

void FOrraSim::MarkEvidence(FVector Where)
{
    for (const FVector& Point : Disturbances)
        if ((Where-Point).SizeSquared()<55*55) return;
    Disturbances.Add(Where);
}

void FOrraSim::TickAI(float Dt)
{
    const bool Rain=Wet(Nell.Pos);
    const float Light=FMath::Clamp(Exposure(Nell.Pos),.2f,1.f);
    for (int32 Id=0; Id<Enemies.Num(); ++Id)
    {
        FOrraEnemy& E=Enemies[Id];
        E.HitFlash=FMath::Max(0.f,E.HitFlash-Dt);
        if (E.HP<=0 || E.State==EAct::Dead)
        {
            E.State=EAct::Dead;
            E.Alert=E.Guarding=false;
            E.Visible=true;
            continue;
        }
        if (!E.Active || Nell.HP<=0) continue;
        E.TravelStep=FMath::Max(Dt,.0001f);
        if(!E.Recoil.IsNearlyZero(.2))
        {
            float Drag=FMath::Exp(-Dt*10);
            FVector P=OrraAI::Bound(E,E.Pos+E.Recoil*((1-Drag)*.1));
            if(E.State!=EAct::Swing && E.State!=EAct::Wind && OrraAI::Footing(*this,E,E.Pos,P))
            {
                E.Pos=P;
                E.Recoil*=Drag;
            }
            else E.Recoil=FVector::ZeroVector;
        }

        if (E.Kind==EKind::Mimic && !E.Alert && E.State==EAct::Idle)
        {
            // Closed coffins ignore shouts and distant footsteps.
            if ((Nell.Pos-E.Pos).Size()>(Nell.Sneak ? 146 : 348) ||
                !Clear(E.Pos+FVector(0,0,82),Nell.Pos+FVector(0,0,93))) continue;
            E.Alert=true;
            E.Pattern=0;
            E.Yaw=(Nell.Pos-E.Pos).Rotation().Yaw;
            OrraAI::Investigate(*this,E,Nell.Pos,1.f,4.5f);
        }
        const bool Flying=E.Kind==EKind::Moth || E.Kind==EKind::Shade || E.Kind==EKind::Choir;
        if (Flying && E.State!=EAct::Swing)
        {
            const double Hover=E.Kind==EKind::Choir ? 166. : 98.;
            const double Height=E.Alert ? FMath::Clamp(E.Seen.Z+Hover,E.Home.Z-320.,E.Home.Z+420.) : E.Home.Z+218;
            const FVector Drift(E.Pos.X,E.Pos.Y,Height+FMath::Sin(Time*2.9f+Id)*24);
            const FVector P=FMath::VInterpConstantTo(E.Pos,Drift,Dt,205);
            if (!Solid(P,36)) E.Pos=P;
        }
        else if (E.Kind==EKind::Sweep || E.Kind==EKind::Veil)
        {
            // Stay exposed while recovering. Only then retract the line or
            // sink to the channel floor before lining up another attack.
            if ((E.State==EAct::Idle || E.State==EAct::Seek) && !E.BrushPending)
            {
                const float Rate=E.Kind==EKind::Sweep ? 382.f : 296.f;
                E.Pos.Z+=FMath::Clamp(E.Home.Z-E.Pos.Z,double(-Rate*Dt),double(Rate*Dt));
            }
        }
        else if (E.Kind==EKind::Drowned)
        {
            const double Depth=E.Alert ? FMath::Clamp(E.Seen.Z,E.Home.Z-530.,E.Home.Z) : E.Home.Z;
            E.Pos.Z+=FMath::Clamp(Depth-E.Pos.Z,-250.*Dt,250.*Dt);
        }
        else if (!Flying && E.State!=EAct::Swing)
        {
            // A stagger can interrupt a leap before it lands.
            const float Floor=Ground(E.Pos,5);
            if (Floor>-4900 && Floor<E.Pos.Z) E.Pos.Z=FMath::Max(double(Floor),E.Pos.Z-980.*Dt);
        }
        const bool Sight=OrraAI::Perceive(*this,E,Id,Dt,Rain,Light);
        if (E.Kind==EKind::Paper) OrraAI::Imitation(*this,E,Sight);
        // A heavy landing sends a pressure wave through the flooded gutters.
        // A spout can answer the puddle even after Nell has slipped away.
        if (E.Kind==EKind::Gutter && SplashUntil>Time && E.ReadyAt<Time &&
            (E.State==EAct::Idle || E.State==EAct::Seek) && (SplashAt-E.Pos).Size()<1690 &&
            Clear(E.Pos+FVector(0,0,87),SplashAt+FVector(0,0,87)))
        {
            E.Seen=SplashAt; E.Suspicion=1; E.Alert=true; E.SearchUntil=Time+4;
            OrraAI::Begin(*this,E,OrraAI::Drain);
        }
        if (!OrraAI::Busy(*this,E,Id,Dt))
        {
            const bool InTerritory=(E.Seen-E.Home).Size2D()<E.Radius+290;
            if (Sight && E.Alert && InTerritory)
                OrraAI::Fight(*this,E,Id,Dt);
            else
                OrraAI::Search(*this,E,Id,Dt);
        }
        OrraAI::Presentation(*this,E);
    }
}
