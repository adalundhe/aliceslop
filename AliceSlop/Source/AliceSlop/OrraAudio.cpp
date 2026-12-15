#include "OrraGame.h"
#include "Components/AudioComponent.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundWaveProcedural.h"

#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/MemoryReader.h"
#include "OrraStudio.inl"

void AOrraPawn::Sound(float Hz,float Seconds,float Gain,bool Bell)
{
    if(!Studio)Studio=MakeShared<FOrraStudio>();
    const float ToneScale=FMath::Clamp(FMath::Sqrt(Hz/243.f),.54f,1.46f);
    Studio->Take(Bell?TEXT("bell"):TEXT("gate"),Gain*.82f,0,ToneScale,0,0,.32f,Seconds);
    if(!Studio->Gathering)Studio->Print(this);
}

namespace OrraAudio
{
constexpr int32 Rate=FOrraStudio::Rate;

template<class FSample>
static void Play(AOrraPawn* Pawn, float Length, float Gain, FSample Sample, float Pan=0)
{
    Pawn->Studio->Layer(FMath::RoundToInt(Length*Rate),Gain,Pan,0,
        [&](int I){return Sample(float(I)/Rate);});
}

// Rotating phase avoids evaluating several sine functions per sample.
struct FVoice
{
    float X,Y,C,S;
    FVoice(float Hz,float Start)
    {
        FMath::SinCos(&Y,&X,Start*Hz*2.f*PI);
        FMath::SinCos(&S,&C,Hz*(2.f*PI/Rate));
    }
    float Next()
    {
        const float NX=X*C-Y*S;
        Y=Y*C+X*S;
        X=NX;
        return Y;
    }
};

// Each impulse excites three inharmonic modes. The second and third decay
// faster, so the initial edge of the strike leaves a darker resonance behind.
struct FMode
{
    float X=0, Y=0, C, S;
    FMode(float Hz,float Decay)
    {
        FMath::SinCos(&S,&C,Hz*(2.f*PI/Rate));
        const float Damping=FMath::Exp(-1.f/(Rate*Decay));
        C*=Damping;
        S*=Damping;
    }
    float Excite(float Impulse)
    {
        X+=Impulse;
        const float NX=X*C-Y*S;
        Y=Y*C+X*S;
        X=NX;
        return Y;
    }
};

enum class ESurface : uint8
{
    Stone, Oak, Water, Bone, Hide, Rags, Iron, Glass, Shield, Deflect, Shatter
};

struct FTimbre
{
    float Low,Mid,High,Decay,Resonance,Grain;
    int32 Fragments;
};

static FTimbre Timbre(ESurface Surface)
{
    switch (Surface)
    {
    //                     modes (Hz)       decay   ring   grit   aftershocks
    case ESurface::Stone:  return {359, 883,2440,.012f, .18f, .34f, 3};
    case ESurface::Oak:    return {167, 421,1351,.037f, .27f, .24f, 4};
    case ESurface::Water:  return {243, 541, 861,.013f, .07f, .50f,17};
    case ESurface::Bone:   return {363,1242,2490,.017f, .23f, .38f, 6};
    case ESurface::Hide:   return {175, 511,1550,.014f, .16f, .44f, 4};
    case ESurface::Rags:   return {249, 715,1032,.011f, .09f, .50f,11};
    case ESurface::Iron:   return {296, 882,2370,.089f, .24f, .29f, 3};
    case ESurface::Glass:  return {946,1731,3711,.128f, .18f, .21f, 8};
    case ESurface::Shield: return {231, 662,1712,.049f, .32f, .26f, 2};
    case ESurface::Deflect:return {587,1397,2984,.274f, .25f, .25f, 2};
    case ESurface::Shatter:return {194, 581,2094,.031f, .25f, .37f,12};
    }
    return {};
}

static ESurface Substance(EKind Kind)
{
    switch (Kind)
    {
    case EKind::Hearse: case EKind::Warden: case EKind::Knell:
    case EKind::Watch: case EKind::Caller: return ESurface::Iron;
    case EKind::Paper: case EKind::Moth: case EKind::Shade: return ESurface::Rags;
    case EKind::Mimic: case EKind::Penitent: return ESurface::Oak;
    case EKind::Plate: case EKind::Widow: return ESurface::Glass;
    case EKind::Veil: case EKind::Drowned: case EKind::Gutter: return ESurface::Water;
    case EKind::Vale: case EKind::Vesper: case EKind::Usher: return ESurface::Hide;
    default: return ESurface::Bone;
    }
}

// A single PCM voice carries the whole strike, including the lower body
// resonance, the snap at contact and independent splinters in its wake.
static void Contact(AOrraPawn* Pawn, ESurface Surface, float Weight, float Gain,
    float Pan=0, bool Wet=false)
{
    const FTimbre Tone=Timbre(Surface);
    const bool Splash=Surface==ESurface::Water;
    const bool Break=Surface==ESurface::Shatter;
    const bool Counter=Surface==ESurface::Deflect;
    FRandomStream Stream(FMath::RoundToInt(Pawn->Sim.Time*1000)+int32(Surface)*251);
    const float Scale=Stream.FRandRange(.93f,1.08f)*(Counter ? 1.f : 1.12f-.23f*Weight);
    FMode Low(Tone.Low*Scale,Tone.Decay),Mid(Tone.Mid*Scale,Tone.Decay*.72f),
          High(Tone.High*Scale,Tone.Decay*.45f);
    const float Duration=FMath::Max(3.6f*Tone.Decay,(Break || Splash ? .49f : .20f)+.12f*Weight);
    const float Pitch=(122.f-70.f*Weight)*Scale;
    const float PunchDecay=FMath::Exp(-1.f/(Rate*(.027f+.049f*Weight)));
    const float GritDecay=FMath::Exp(-1.f/(Rate*(Splash || Wet ? .018f : .006f)));
    float Body=1, Snap=1, Bend=1, Phase=0, Fast=0, Slow=0;
    int32 Left=Tone.Fragments+(Wet?5:0);
    float Next=Stream.FRandRange(.008f,.019f);
    Play(Pawn,Duration,Gain*.36f,[&](float T)
    {
        float Tap=T==0 ? 1.f : 0.f;
        if (Left>0 && T>=Next)
        {
            // Brass skips once on the rim. A guard break has two separate
            // blows with a ragged trail of loosened fittings after the first.
            --Left;
            Tap=Stream.FRandRange(.12f,.38f)*(1.f-T/Duration);
            Snap=FMath::Max(Snap,Tap*1.7f);
            if (Counter && Left==1) Tap=.56f;
            if (Break && Left==7) { Body=.85f; Snap=1.f; Tap=.78f; Bend=.58f; }
            Next+=Stream.FRandRange(.003f,Break?.034f:.019f);
        }
        const float White=Stream.FRand()*2.f-1.f;
        Fast+=(Splash?.35f:.76f)*(White-Fast);
        Slow+=.085f*(Fast-Slow);
        const float Grain=Tone.Grain*Snap*(Fast-Slow+.53f*White);
        const float Modes=Tone.Resonance*(Low.Excite(Tap)+.77f*Mid.Excite(Tap)+.58f*High.Excite(Tap));
        Phase+=(Pitch+(Break?205.f:148.f)*Bend)*(2.f*PI/Rate);
        const float Mass=Body*((.21f+.27f*Weight)*FMath::Sin(Phase)+.42f*Slow);
        Body*=PunchDecay;
        Snap*=GritDecay;
        Bend*=.991f;
        return Grain+Modes+Mass;
    },Pan);
}

// Air and fabric use filtered noise. Opening the filter just before the
// fastest part of the arc gives the swing a direction, even on a miss.
enum class ERush : uint8 { Blade, Coat, Drag, Reel, Breath, Wake };

static void Rush(AOrraPawn* Pawn, ERush Style, float Length, float Weight, float Gain,
    float Pan=0, float Peak=.35f)
{
    FRandomStream Stream(FMath::RoundToInt(Pawn->Sim.Time*1000)+int32(Style)*37);
    const bool Cloth=Style==ERush::Coat || Style==ERush::Drag;
    const bool Water=Style==ERush::Wake;
    const bool Chain=Style==ERush::Reel;
    const float Brightness=Stream.FRandRange(.87f,1.08f)*(1.f-.48f*Weight);
    float Fast=0, Slow=0, Roar=0, Flutter=0, Next=0;
    FMode Ratchet(1563,.011f);
    Play(Pawn,Length,Gain*.61f,[&](float T)
    {
        const float U=T/Length;
        const float E=U<Peak ? U/Peak : (1.f-U)/(1.f-Peak);
        const float White=Stream.FRand()*2.f-1.f;
        const float Cut=Brightness*((Cloth?.305f:.08f)+(Water?.13f:.43f)*E);
        Fast+=Cut*(White-Fast);
        Slow+=Cut*.2f*(Fast-Slow);
        Roar+=.045f*(Slow-Roar);
        Flutter+=.016f*(White-Flutter);
        const float Fold=Cloth || Water ? FMath::Clamp(.75f+3.7f*Flutter,.09f,1.15f) : 1.f;
        const float Air=(Fast-Slow)*Fold + (Water?1.8f:1.2f)*(Slow-Roar) + Roar*Weight*1.8f;
        float Metal=0;
        if (Chain)
        {
            const bool Tick=T>=Next;
            if (Tick) Next+=Stream.FRandRange(.011f,.019f)+.021f*U;
            Metal=.27f*Ratchet.Excite(Tick?Stream.FRandRange(.58f,1.f):0.f);
        }
        return (Air+Metal)*E;
    },Pan);
}

static ESurface Footing(const FOrraSim& S)
{
    const FVector P=S.Nell.Pos;
    if (S.Nell.Swimming) return ESurface::Water;
    // Consult the same plank flags the renderer uses, only on foot contact.
    for (const FOrraPiece& Piece:S.Set)
    {
        if (Piece.Floor!=2 || !S.On(Piece.Gate)) continue;
        const FVector D=P-Piece.Pos;
        if (FMath::Abs(D.Z-.5*Piece.Size.Z)<6 && FMath::Abs(D.X)<.5*Piece.Size.X
            && FMath::Abs(D.Y)<.5*Piece.Size.Y) return ESurface::Oak;
    }
    return ESurface::Stone;
}

static float Direction(const AOrraPawn* Pawn, FVector Origin)
{
    const FVector Right=Orra::Forward(Pawn->Yaw+90);
    return .76f*float(FVector::DotProduct(Right,(Origin-Pawn->Sim.Nell.Pos).GetSafeNormal2D()));
}

#include "OrraMix.inl"

static void Hero(AOrraPawn* P,float Dt)
{
    const FOrraSim& S=P->Sim;
    const FOrraHero& N=S.Nell;
    const float Drive=FMath::Clamp(float(N.Vel.Size2D())/685.f,0.f,1.f);
    const bool NewImpact=S.ImpactId!=P->PriorImpactId && S.ImpactId>0;
    const bool NewStrike=S.Strike>P->PriorStrike;
    const bool Landed=S.Landing>P->PriorLanding;
    const bool Entered=N.Swimming && !P->PriorSwim;
    const bool Dash=S.Dash>P->PriorDash;
    const bool Heavy=S.StrikeHeavy;
    P->ScuffLeft-=Dt;

    auto& Mix=*P->Studio;
    // Trigger the exhale on the same thoracic phase as the moving ribs.
    const float AirPhase=P->Rigs.IsEmpty()?0.f:P->Rigs[0].BreathPhase;
    const bool Exhaling=Mix.LastAirPhase<.422f && AirPhase>=.422f;
    Mix.LastAirPhase=AirPhase;
    if(NewStrike || Dash || (Exhaling && S.Effort.Breath>.12f))
    {
        const float Air=NewStrike && Heavy?.19f:Dash?.14f:.16f*S.Effort.Breath;
        Mix.Take(TEXT("breath"),Air,0,NewStrike && Heavy?.84f:1.06f,NewStrike?.061f:0.f,2);
    }
    if (NewStrike)
    {
        Mix.Take(TEXT("cloth"),Heavy?.23f:.15f,-.32f,Heavy?.67f:1.21f,0,3);
        Mix.Take(TEXT("scrape"),Heavy?.18f:.093f,.4f,Heavy?.88f:1.46f,Heavy?.183f:.054f,2);
        Mix.Take(TEXT("metal"),.065f,.36f,1.01f,Heavy?.171f:.046f,2,.78f);
        // The heavy preparation drags a sleeve before the accelerating cut.
        if (Heavy) Rush(P,ERush::Drag,.245f,.59f,.21f,-.14f);
        else Rush(P,ERush::Blade,.195f,S.Combo==2?.48f:.16f,.34f,S.Combo==1?-.21f:.21f,.57f);
    }
    if (S.Strike>0 && Heavy && !S.StrikeDone && P->PriorStrike>S.StrikeTime*.72f && S.Strike<=S.StrikeTime*.72f)
        Rush(P,ERush::Blade,.325f,.87f,.52f,.19f,.53f);
    if (S.StrikeDone && !P->PriorContact && !NewImpact)
        Rush(P,ERush::Coat,Heavy?.295f:.15f,Heavy?.68f:.28f,Heavy?.32f:.20f,-.22f,.18f);
    if (N.Block && !P->PriorBlock && !NewImpact) Contact(P,ESurface::Shield,.18f,.15f,-.18f);

    if (NewImpact)
    {
        const FOrraEnemy* E=S.Enemies.IsValidIndex(S.ImpactEnemy)?&S.Enemies[S.ImpactEnemy]:nullptr;
        const float Force=FMath::Clamp(S.ImpactForce,0.f,1.f);
        const float Pan=E ? .48f*Direction(P,E->Pos) : 0.f;
        switch (S.ImpactType)
        {
        case 1:
            Contact(P,E ? Substance(E->Kind) : ESurface::Bone,Force,.43f+.32f*Force,Pan);
            if (Force>.69f) Rush(P,ERush::Drag,.24f,.9f,.21f,Pan,.12f);
            break;
        case 2: Contact(P,ESurface::Shield,Force,.54f,Pan); break;
        case 3: Contact(P,ESurface::Deflect,.72f,.63f,Pan); break;
        case 4:
            Contact(P,ESurface::Hide,Force,.61f+.13f*Force);
            Rush(P,ERush::Breath,.32f,.95f,.32f,0,.22f);
            break;
        case 5: Contact(P,ESurface::Shatter,1.f,.73f); break;
        default: break;
        }
    }
    if (S.HookLeft>P->PriorHook)
    {
        const bool Reel=FVector::Dist(S.HookStart,S.HookEnd)>225;
        Rush(P,Reel?ERush::Reel:ERush::Coat,S.HookTime,.46f,Reel?.32f:.21f,0,.28f);
        if (Reel) Contact(P,ESurface::Iron,.12f,.23f);
    }
    if(Dash && !S.DashRun)
    {
        const bool Roll=S.DodgeStyle==FOrraSim::EDodge::Roll;
        const bool Step=S.DodgeStyle==FOrraSim::EDodge::Step;
        const float Water=S.Fabric.Load(), Land=S.DodgeTime*(Roll?.85f:Step?.73f:.84f);
        Mix.Take(TEXT("scrape"),.19f,-.22f,Step?1.06f:.88f,0,2);
        Mix.Take(TEXT("cloth"),.22f-.09f*Water,.16f,.91f-.23f*Water,.035f,3);
        if(Roll)Mix.Take(TEXT("thud"),.27f,.05f,.79f,S.DodgeTime*.39f,2);
        else if(!Step)Mix.Take(TEXT("stone"),.166f,-.14f,1.08f,S.DodgeTime*.44f,2);
        Mix.Take(TEXT("stone"),(Step?.16f:.23f)+.05f*Water,.19f,.92f,Land,2);
        Rush(P,ERush::Coat,S.DodgeTime,.54f,.27f-.11f*Water,0,.25f);
    }
    if (Landed || Entered)
    {
        const float Weight=Entered?.76f:FMath::Clamp(S.LandingSpeed/1140.f,.12f,1.f);
        Mix.Take(Entered?TEXT("splat"):TEXT("thud"),.19f+.41f*Weight,0,.94f-.24f*Weight,0,2);
        Mix.Take(TEXT("cloth"),.17f,.15f,.76f,.091f,3);
        Contact(P,Footing(S),Weight,.19f+.36f*Weight,0,!Entered && S.Wet(N.Pos));
        Rush(P,N.Swimming?ERush::Wake:ERush::Coat,.18f+.21f*Weight,Weight,.14f+.19f*Weight);
        P->ScuffLeft=.18f;
    }
    else if ((S.DashRun || S.Dash<=0) && S.StepTime>P->PriorStep && S.Landing<.14f && (N.Swimming || N.Grounded))
    {
        const float Gain=N.Sneak?.045f:.095f+.128f*Drive;
        const bool Wood=Footing(S)==ESurface::Oak;
        const float Side=FMath::Cos(S.Gait)>0?.17f:-.17f;
        if(N.Swimming || S.Wet(N.Pos))Mix.Take(TEXT("wet"),Gain*.54f,Side,1.29f,.034f,3,.71f);
        if(!N.Swimming)
        {
            Mix.Take(Wood?TEXT("wood"):TEXT("stone"),Gain*1.22f,Side,.94f-.12f*Drive,0,3);
            Mix.Take(TEXT("cloth"),Gain*.37f,-Side,.99f,.04f,3);
        }
        if (N.Swimming)
            Rush(P,ERush::Wake,.41f,N.Pos.Z< -240?.95f:.29f,.21f);
        else
            Contact(P,Footing(S),.16f+.33f*Drive,Gain,0,S.Wet(N.Pos));
    }
    if (P->ScuffLeft<=0 && N.Grounded && !N.Sneak && S.Dash<=0 &&
        ((FMath::Abs(S.TurnDrive)>.66f && Drive>.36f) || (S.MoveDrive<-.46f && Drive<.28f && P->PriorDrive>=.28f)))
    {
        Rush(P,ERush::Drag,.205f,.29f,.14f,0,.19f);
        P->ScuffLeft=.42f;
    }

    if (S.HitPause<=0)
    {
        for (const FOrraEvent& Event:S.Events)
        {
            if (Event.End<=S.Time+.7f-Dt) continue;
            if (Event.Text==TEXT("CLINK")) Contact(P,ESurface::Glass,.05f,.24f,Direction(P,Event.Pos));
            else if (Event.Text==TEXT("TONIC")) Rush(P,ERush::Wake,.37f,.6f,.22f);
        }
    }
    P->PriorImpactId=S.ImpactId;
    P->PriorContact=S.StrikeDone;
    P->PriorStrike=S.Strike;
    P->PriorBlock=N.Block;
    P->PriorStep=S.StepTime;
    P->PriorDrive=Drive;
    P->PriorLanding=S.Landing;
    P->PriorDash=S.Dash;
    P->PriorHook=S.HookLeft;
    P->PriorSwim=N.Swimming;
}

static void Enemy(AOrraPawn* P,const FOrraEnemy& E,float Gain)
{
    const float Pan=Direction(P,E.Pos);
    const float Mass=FMath::Clamp(FMath::Sqrt(E.Resistance())*.37f+(E.Parryable?0.f:.20f),.19f,1.f);
    const ESurface Body=Substance(E.Kind);
    const ERush Air=Body==ESurface::Water?ERush::Wake:
        Body==ESurface::Rags || Body==ESurface::Hide?ERush::Coat:ERush::Blade;

    auto& Mix=*P->Studio;
    if (E.State==EAct::Swing)
    {
        const auto Gesture=FOrraContact::Action(E);
        if(Gesture==EOrraBlow::Thread || Gesture==EOrraBlow::Film)
        {
            const bool Snap=Gesture==EOrraBlow::Film;
            Mix.Take(Snap?TEXT("latch"):TEXT("crunch3"),Gain*1.45f,Pan,Snap?1.55f:1.8f);
            Mix.Take(TEXT("crack"),Gain*1.35f,Pan,Snap?1.4f:.72f,.008f,2);
            Rush(P,ERush::Blade,E.Duration,.2f,Gain,-Pan*.5f,.52f);
        }
        else if(Gesture==EOrraBlow::Slam)
        {
            Mix.Take(TEXT("thud"),Gain*.86f,Pan,.61f,.074f,2);
            Mix.Take(E.Kind==EKind::Hearse?TEXT("clank"):TEXT("cloth1"),Gain,Pan,.63f,.024f);
        }
        else Mix.Take(TEXT("cloth"),Gain*.8f,Pan,1.26f-Mass*.58f,0,3);
        if (E.Kind==EKind::Caller && E.Shape==EShape::Disc)
            P->Sound(482.f,1.62f,Gain,true);
        else if (E.Kind==EKind::Plate)
            Contact(P,ESurface::Iron,.14f,Gain,Pan);
        else if (E.Kind==EKind::Hearse)
            Rush(P,ERush::Reel,.68f,.95f,Gain*1.34f,Pan);
        else
            Rush(P,Air,FMath::Clamp(E.Duration+.13f,.18f,.58f),Mass,Gain,Pan,.23f);
        return;
    }

    // Preserve the church and choir motifs. Material sounds occupy the
    // preparation, with the loudest part of the intake late in the tell.
    switch (E.Kind)
    {
    case EKind::Knell:
        P->Sound(98,1.85f,Gain*.76f,true);
        P->Sound(104,1.64f,Gain*.66f,true);
        break;
    case EKind::Choir:
        P->Sound(293,.96f,Gain*.65f,true);
        P->Sound(349,.85f,Gain*.54f,true);
        break;
    case EKind::Vesper: P->Sound(220.f,.79f,Gain*.65f,true); break;
    case EKind::Sweep: Rush(P,ERush::Reel,.42f,.27f,Gain*.73f,Pan); break;
    case EKind::Vale: Contact(P,ESurface::Shield,1.f,Gain,Pan); break;
    case EKind::Moth: case EKind::Shade: case EKind::Paper: break;
    default: Contact(P,Body,Mass,Gain*(E.Parryable?.60f:1.f),Pan); break;
    }
    if(E.Kind==EKind::Hearse)Mix.Take(TEXT("gate"),Gain*.87f,Pan,1.24f);
    else if(E.Kind==EKind::Vesper)Mix.Take(TEXT("latch"),Gain*.57f,Pan,1.21f);
    else if(Body==ESurface::Bone || Body==ESurface::Hide)
        Mix.Take(TEXT("breath"),Gain*.82f,Pan,E.Kind==EKind::Vale?.39f:.59f,0,2);
    else if(Body==ESurface::Iron || Body==ESurface::Glass)
        Mix.Take(TEXT("metal"),Gain*.84f,Pan,.73f,0,2);
    const ERush Draw=Air==ERush::Wake?Air:E.Kind==EKind::Hearse || Body==ESurface::Iron?ERush::Drag:
        Body==ESurface::Rags?ERush::Coat:ERush::Breath;
    Rush(P,Draw,FMath::Clamp(E.Duration,.22f,.82f),Mass,Gain*.74f,Pan,.78f);
}

// Atmosphere runs just before DrawWorld advances each gait. Listen for
// a planted limb crossing its support phase, including the slower axle.
static bool Planted(const FOrraEnemy& E,const FOrraRig& Rig)
{
    if (!E.Visible || E.State!=EAct::Seek) return false;
    if (E.Kind==EKind::Choir || E.Kind==EKind::Moth || E.Kind==EKind::Shade ||
        E.Kind==EKind::Sweep || E.Kind==EKind::Veil) return false;
    const float Travel=float(FVector::Dist2D(Rig.Last,E.Pos));
    if (Travel<.08f || Travel>85) return false;
    const float Stride=E.Kind==EKind::Hearse?.47f:E.Kind==EKind::Crawler?1.94f:
        E.Kind==EKind::Widow?.68f:1.f;
    const float Phase=FMath::Fmod(Rig.Gait*Stride+.5f*PI,PI);
    return Phase+FMath::Min(Travel,22.f)*.024f*Stride>=PI;
}

static void Weather(AOrraPawn* Pawn)
{
    const FOrraSim& Sim=Pawn->Sim;
    const FVector P=Sim.Nell.Pos;
    const bool Under=Sim.Nell.Swimming && P.Z<-160;
    const float Strength=Sim.RainStrength();
    const float Ice=Under ? 0.f : Sim.Sleet(P);
    const float Fog=Sim.FogBank(P+FVector(0,0,95));
    const FVector Current=Sim.Breeze(P);
    const float Wind=Under ? 0.f : FMath::Min(1.f,float(Current.Size())/320.f);
    const float Rain=Under ? .016f : Sim.Wet(P) ? (.084f+.169f*Strength)*(1-.69f*Ice) :
        .016f+.035f*Strength;
    const float Water=Sim.Nell.Swimming ? .91f : Sim.Water(P) ? .46f : .12f;
    FRandomStream Stream(FMath::RoundToInt(Sim.Time*1000)+31);
    FVoice Bass(73.4f,Sim.Time), Fifth(110.2f,Sim.Time), Chord(155.56f,Sim.Time);
    // Ice grains strike metal in irregular pairs. A second, much shorter
    // high resonance supplies the glassy sound at the first contact.
    FMode Rail(1671,.024f), Pane(3728,.007f);
    float NextGrain=Stream.FRandRange(.003f,.047f), ReturnGrain=0;
    FMode Draught(156+43*Wind,.012f);
    FVoice FogLow(61.74f,Sim.Time), FogHigh(62.13f,Sim.Time);
    float Hiss=0, Wash=0, Drops=0, Rumble=0;
    auto& Mix=*Pawn->Studio;
    Mix.Bed(Sim.Wet(P)?TEXT("rain"):TEXT("window"),.027f+.32f*Rain,-.46f,Sim.Time);
    Mix.Bed(TEXT("gutter"),.023f+.083f*Rain,.69f,Sim.Time,2.3f);
    Mix.Bed(Wind>.29f?TEXT("wind"):TEXT("draught"),.044f+.051f*Wind,.31f,Sim.Time,.71f);
    if(P.Y>2900)Mix.Bed(TEXT("train"),Sim.Arrived()?.153f:.068f,.37f,Sim.Time);
    if(P.X>8820 || P.Y>2900)Mix.Bed(TEXT("machine"),.052f,-.59f,Sim.Time);
    Play(Pawn,2.f,.11f,[&](float T)
    {
        const float White=Stream.FRand()*2.f-1.f;
        Hiss+=.41f*(White-Hiss);
        Wash+=.045f*(Hiss-Wash);
        Drops*=.984f;
        if (White>.9987f) Drops=.51f;
        const float Sheet=Rain*((Hiss-Wash)*.62f+White*Drops);
        float Grains=0;
        if (Ice>.01f)
        {
            float Tap=0;
            if (T>=NextGrain)
            {
                Tap=Stream.FRandRange(.26f,.92f);
                NextGrain+=Stream.FRandRange(.008f,.057f)/(.32f+Ice);
                ReturnGrain=T+Stream.FRandRange(.003f,.011f);
            }
            else if(ReturnGrain>0 && T>=ReturnGrain)
            {
                Tap=.19f;
                ReturnGrain=0;
            }
            Grains=Ice*(.115f*Rail.Excite(Tap)+.108f*Pane.Excite(Tap)+.103f*White*Tap);
        }
        Rumble+=.015f*(Wash-Rumble);
        const float Air=Wind*(.52f*Rumble+.006f*Draught.Excite(Wash-Rumble));
        const float Pipes=.062f*Bass.Next()+.032f*Fifth.Next()+.023f*Chord.Next();
        const float Channel=.048f*Fog*(FogLow.Next()+FogHigh.Next());
        // Overlap adjacent beds by a second. The component supplies the tail.
        return (Sheet+Grains+Water*Wash+Pipes+Channel+Air)*FMath::Min(1.f,1.5f*T);
    },.19f*Wind*float(Current.GetSafeNormal2D()|Orra::Forward(Pawn->Yaw+90)));
}

static void Whistle(AOrraPawn* Pawn)
{
    // Two detuned pipes sag together as pressure falls.
    Play(Pawn,1.86f,.28f,[](float T)
    {
        const float A=2.f*PI*(252.f*T-5.4f*T*T);
        return FMath::Min(T*7.f,1.f)*(.36f*FMath::Sin(A)+.24f*FMath::Sin(A*1.183f)
            +.07f*FMath::Sin(A*2.005f));
    });
}
}

void AOrraPawn::Atmosphere(float Dt)
{
    if (!GetWorld() || (!GetWorld()->GetAudioDeviceRaw() && MotionFrame==-1000)) return;
    if(!Studio)Studio=MakeShared<FOrraStudio>();
    Studio->Gathering=true;
    OrraAudio::HeardContacts(this);
    OrraAudio::Hero(this,Dt);
    BedLeft-=Dt;
    if (BedLeft<=0)
    {
        BedLeft+=1.f;
        OrraAudio::Weather(this);
    }
    BellLeft-=Dt;
    if (BellLeft<=0)
    {
        if (BellCount>0) Sound(BellCount%2 ? 147.f : 110.f,2.2f,.115f,true);
        BellLeft=BellCount++%3==1 ? 1.41f : 18.7f;
    }
    const int32 Status=Sim.Pall|(Sim.Arrived()?4:0);
    if (Status!=PriorPall)
    {
        if ((Status&4) && !(PriorPall&4)) OrraAudio::Whistle(this);
        else Sound(82.f,1.35f,.3f);
        PriorPall=Status;
    }
    PriorActs.SetNumZeroed(Sim.Enemies.Num());
    bool HeardStep=false;
    for (int32 I=0;I<Sim.Enemies.Num();++I)
    {
        const FOrraEnemy& E=Sim.Enemies[I];
        const EAct Before=PriorActs[I];
        PriorActs[I]=E.State;
        if (!E.Active) continue;
        if(E.State==EAct::Dead && Before!=EAct::Dead && FVector::DistSquared(E.Pos,Sim.Nell.Pos)<1020.*1020.)
        {
            const float Pan=OrraAudio::Direction(this,E.Pos);
            const bool Human=E.Kind==EKind::Vesper || E.Kind==EKind::Paper;
            const bool Large=E.Boss() && !Human;
            Studio->Take(TEXT("thud"),Large?.83f:.32f,Pan,Large?.48f:.75f,Large?.68f:.41f,2);
            Studio->Take(Large?TEXT("clank"):TEXT("cloth1"),Large?.43f:.26f,Pan,.68f,Large?.75f:.47f);
        }
        const bool Attack=Before!=E.State && (E.State==EAct::Wind || E.State==EAct::Swing);
        if (!Attack && (HeardStep || !Rigs.IsValidIndex(I+1) || !OrraAudio::Planted(E,Rigs[I+1]))) continue;
        const FVector Listener=Sim.Nell.Pos+FVector(0,0,105);
        const float Distance=float(FVector::Dist(Listener,E.Pos));
        if (Distance>(Attack?2100:900) || !Sim.Clear(Listener,E.Pos+FVector(0,0,92))) continue;
        if (Attack)
            OrraAudio::Enemy(this,E,.37f*(1.f-Distance/2390));
        else
        {
            const float Weight=FMath::Min(1.f,.35f*FMath::Sqrt(E.Resistance()));
            const float Carry=Sim.SoundCarry(E.Pos,Sim.Nell.Pos);
            const float Gain=(.08f+.12f*Weight)*(1.f-Distance/950.f)*(.33f+.67f*Carry);
            const float Pan=OrraAudio::Direction(this,E.Pos);
            if(E.Kind==EKind::Hearse)Studio->Take(TEXT("clank"),Gain*1.7f,Pan,.71f);
            else if(E.Kind==EKind::Paper)Studio->Take(TEXT("wood"),Gain,Pan,1.24f,0,3);
            else Studio->Take(TEXT("stone"),Gain,Pan,1.24f-.53f*Weight,0,3);
            OrraAudio::Contact(this,OrraAudio::Substance(E.Kind),Weight,Gain,OrraAudio::Direction(this,E.Pos));
            HeardStep=true;
        }
    }
    Studio->Print(this);
}
#include "OrraAudition.inl"
