#include "OrraGame.h"
#include "OrraFanlight.h"
#include "HAL/IConsoleManager.h"
#include "OrraDirectionInput.h"
#include "OrraCourse.h"
#include "OrraFace.h"
#include "OrraGloveMotion.h"
#include "OrraGloveStage.h"
#include "OrraNightStage.h"
#include "OrraNightStanding.h"
#include "Camera/CameraTypes.h"
#include "OpenColorIOConfiguration.h"
#include "OpenColorIODisplayExtensionWrapper.h"
#include "OpenColorIORendering.h"
#include "Misc/App.h"
#include "GameFramework/PlayerController.h"
#include "Engine/World.h"
#include "Engine/Texture2D.h"
#include "Engine/GameViewportClient.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundWaveProcedural.h"
#include "Components/AudioComponent.h"
#include "Engine/Engine.h"
#include "UnrealClient.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "HAL/FileManager.h"
#include "OrraYardPlayCheck.inl"
#include "OrraRehearsal.inl"

AOrraMode::AOrraMode()
{
    DefaultPawnClass=AOrraPawn::StaticClass();
    HUDClass=AOrraHUD::StaticClass();
}
AOrraPawn::AOrraPawn()
{
    PrimaryActorTick.bCanEverTick=true;
    RootComponent=CreateDefaultSubobject<USceneComponent>(TEXT("Orra"));
}
FString AOrraPawn::TakeFolder() const
{
    return FPaths::ProjectSavedDir()/(FaceStudy?TEXT("OrraFace"):PortraitTake?TEXT("OrraPortrait"):
        Study?TEXT("OrraStudy"):TEXT("OrraMotion"));
}
// Keep the display transform scoped to the Yard viewport and the owning pawn.
// Headless joint and logic tests have no display to transform.
void AOrraPawn::SetNightDisplay()
{
    auto* Config=LoadObject<UOpenColorIOConfiguration>(nullptr,
        TEXT("/Game/Orra/Color/OCIO_NellAgX.OCIO_NellAgX"));
    if(!Config || Config->DesiredColorSpaces.Num()!=1 || Config->DesiredDisplayViews.Num()!=1 ||
       Config->DesiredColorSpaces[0].ColorSpaceName!=TEXT("Linear Rec.709") ||
       Config->DesiredDisplayViews[0].Display!=TEXT("sRGB") ||
       Config->DesiredDisplayViews[0].View!=TEXT("Nell AgX") ||
       !Config->HasTransform(TEXT("Linear Rec.709"),TEXT("sRGB"),TEXT("Nell AgX"),EOpenColorIOViewTransformDirection::Forward))
    {
        UE_LOG(LogTemp,Fatal,TEXT("Missing Nell AgX forward transform. Run Tools/nell-ocio-mac.sh."));
        return;
    }
    FOpenColorIODisplayConfiguration Display;
    Display.bIsEnabled=true;
    auto& View=Display.ColorConfiguration;
    View.ConfigurationSource=Config;
    View.SourceColorSpace=Config->DesiredColorSpaces[0];
    View.DestinationDisplayView=Config->DesiredDisplayViews[0];
    NightDisplay=UOpenColorIODisplayExtensionWrapper::CreateInGameOpenColorIODisplayExtension(Display);
    if(!NightDisplay)UE_LOG(LogTemp,Fatal,TEXT("Cannot create the Yard display extension."));
}
void AOrraPawn::EndPlay(const EEndPlayReason::Type Reason)
{
    if(NightDisplay)NightDisplay->RemoveSceneExtension();
    NightDisplay=nullptr;
    DisplayReady=false;
    Super::EndPlay(Reason);
}
void AOrraPawn::BeginPlay()
{
    Super::BeginPlay();
    const auto Has=[](const TCHAR* Switch){return FParse::Param(FCommandLine::Get(),Switch);};
    const bool Source=Has(TEXT("OrraSource"));
    PortraitTake=Has(TEXT("OrraPortrait"));
    FaceStudy=Has(TEXT("OrraFace"));
    int32 CityView=0;
    const bool City=Has(TEXT("OrraRehearsal")) || FParse::Value(FCommandLine::Get(),TEXT("OrraView="),CityView);
    if(Has(TEXT("OrraNell")) || Has(TEXT("OrraWalk")) || Has(TEXT("OrraClimb")) ||
       Has(TEXT("OrraProof")) || Has(TEXT("OrraNellTiming")) ||
       (Has(TEXT("Yard")) && City) || (Has(TEXT("YardFilm")) && (!Has(TEXT("Yard")) ||
       (Has(TEXT("nullrhi")) && !Has(TEXT("YardReview"))))) ||
       ((Source || PortraitTake || FaceStudy) && (!Source || PortraitTake==FaceStudy ||
       !Has(TEXT("OrraRehearsal")) || Has(TEXT("OrraRemix")))))
    {
        UE_LOG(LogTemp,Error,TEXT("Invalid or retired Nell recording option. Use Tools/nell-yard-course.sh or a dedicated Blender source export."));
        FPlatformMisc::RequestExitWithStatus(false,1);
        return;
    }
    NellStudy=Source;
    if(FParse::Param(FCommandLine::Get(),TEXT("Yard")))
    {
        Sim.LayoutYard();
        Started=true; Pitch=-13; Zoom=348;
        YardHeight.Reset(YardAimHeight); YardZoom.Reset(348);
        YardPerformance=FParse::Param(FCommandLine::Get(),TEXT("YardPerformance"));
        YardClose=FParse::Param(FCommandLine::Get(),TEXT("YardClose"));
        YardContext=FParse::Param(FCommandLine::Get(),TEXT("YardContext"));
        YardRunStudy=FParse::Param(FCommandLine::Get(),TEXT("YardRun"));
        YardJoints=YardRunStudy || FParse::Param(FCommandLine::Get(),TEXT("YardRig"));
        PortraitShot=FParse::Param(FCommandLine::Get(),TEXT("YardPortrait"));
        if(PortraitShot)
        {
            PortraitMix=1.f;
            YardZoom.Reset(62.f);
            Yaw=166.f;
            Pitch=-2.f;
        }
        if(OrraFanlight::Enabled())
        {
            Sim.Nell.Pos=Sim.Checkpoint=OrraFanlight::Mark;
            Sim.Nell.Yaw=0;
            Hints=false;
            Yaw=157; Pitch=-2;
            Zoom=70;
            YardHeight.Reset(151); YardZoom.Reset(Zoom);
        }
        YardRecord=FParse::Param(FCommandLine::Get(),TEXT("YardFilm"));
        const bool SpecialTake=YardPerformance || YardJoints || YardContext || YardClose ||
            FParse::Param(FCommandLine::Get(),TEXT("YardQuiet")) || FParse::Param(FCommandLine::Get(),TEXT("YardListening")) ||
            FParse::Param(FCommandLine::Get(),TEXT("YardWalk")) || FParse::Param(FCommandLine::Get(),TEXT("YardHands")) ||
            FParse::Param(FCommandLine::Get(),TEXT("YardStrands")) || FParse::Param(FCommandLine::Get(),TEXT("YardProof"));
        YardCourse=YardRecord && !SpecialTake;
        if(YardRecord)
        {
            YardFrame=-44;
            IFileManager::Get().MakeDirectory(*(FPaths::ProjectSavedDir()/(YardRunStudy?TEXT("OrraYardRun"):YardJoints?TEXT("OrraYardRig"):TEXT("OrraYard"))),true);
        }
    }
    else Sim.Layout();
    Sim.Step({},.01);
    if(auto* PC=Cast<APlayerController>(GetController()))
    {
        PC->bShowMouseCursor=false;
        PC->SetInputMode(FInputModeGameOnly());
    }
    if(FParse::Param(FCommandLine::Get(),TEXT("OrraTest")))
    {
        SelfTest();
        FPlatformMisc::RequestExit(false); return;
    }
    InitArt();
    if(Sim.Yard && FApp::CanEverRender())SetNightDisplay();
    if(FParse::Param(FCommandLine::Get(),TEXT("OrraRehearsal")))
    {
        Started=Cinematic=true;
        Study=NellStudy || FParse::Param(FCommandLine::Get(),TEXT("OrraStudy"));
        Remix=FParse::Param(FCommandLine::Get(),TEXT("OrraRemix"));
        MotionFrame=Remix?0:NellStudy?-42:-110;
        Mix.SetNumZeroed((FaceStudy?8:Study?16:20)*48000*2);
        IFileManager::Get().MakeDirectory(*TakeFolder(),true);
    }
    if(FParse::Value(FCommandLine::Get(),TEXT("OrraView="),ViewIndex))
    {
        Preview=true; Started=true;
        TourFrame=-133;
        PreviewScene(ViewIndex);
    }
    if(FParse::Param(FCommandLine::Get(),TEXT("OrraPlay"))) Started=true;
    if(FParse::Param(FCommandLine::Get(),TEXT("YardPlayCheck")))
    {
        if(!Sim.Yard || YardRecord || Preview || MotionFrame!=-1000)
        {
            UE_LOG(LogTemp,Error,TEXT("YARD_PLAY_FAIL Requires interactive -Yard without film, preview or rehearsal"));
            FPlatformMisc::RequestExitWithStatus(false,1);
            return;
        }
        YardPlayCheck=MakeShared<FOrraYardPlayCheck>();
    }
    if(!Preview)UpdateView(.1);
    DrawWorld(.016f);
    UE_LOG(LogTemp,Display,TEXT("SAINT ORRA READY: %d enemy actors, %d decks, %d art instances"),Sim.Enemies.Num(),Sim.Decks.Num(),Sim.Set.Num());
}
void AOrraPawn::Tick(float Delta)
{
    const double CheckStart=YardPlayCheck?FPlatformTime::Seconds():0.;
    Super::Tick(Delta);
    if(NightDisplay && !DisplayReady)
    {
        const auto View=NightDisplay->GetOpenColorIOConfiguration();
        DisplayReady=FOpenColorIORendering::GetRenderPassResources(
            View.ColorConfiguration,GetWorld()->GetFeatureLevel()).IsValid();
        if(DisplayReady)
        {
            UE_LOG(LogTemp,Display,TEXT("NELL_OCIO_READY Linear Rec.709 to sRGB / Nell AgX"));
        }
        else if(YardRecord && YardFrame>=-8)
        {
            UE_LOG(LogTemp,Error,TEXT("Nell AgX GPU transform unavailable after Yard warmup. Capture aborted."));
            FPlatformMisc::RequestExitWithStatus(false,1);
            return;
        }
    }
    APlayerController* PC=Cast<APlayerController>(GetController());
    if(!PC || !PallMesh){HoldStrands();return;}
    const float Dt=FMath::Min(.066f,Delta);
    if(YardRecord){YardFilm();return;}
    // Exercise the live city actor, groom and skin bindings, including
    // both handoffs between city locomotion and the shared dash motion.
    static const bool CityCheck=FParse::Param(FCommandLine::Get(),TEXT("OrraCityEffortCheck"));
    if(CityCheck && !Sim.Yard && !Preview && MotionFrame==-1000)
    {
        Started=true;
        FOrraInput Input{};
        const int32 Sample=TourFrame++;
        if(Sample>152)return;
        if(Sample<30){ Input.Dir=FVector::ForwardVector; Input.Sprint=true; }
        Input.Burst=Input.Evade=Sample==18;
        Input.Jump=Sample==24;
        Sim.Step(Input,1.f/120.f);
        Input.Jump=Input.Burst=Input.Evade=false;
        Sim.Step(Input,1.f/120.f);
        UpdateView(1.f/60.f);
        DrawWorld(1.f/60.f);
        const bool Passed=!Sim.Yard && Sim.MuscleWork.Num()==FOrraSim::PathCount &&
            !Sim.Nell.Pos.ContainsNaN() && (Sample!=18 || (Sim.DashRun && Sim.Effort.Burst<1.f)) &&
            (Sample!=24 || (Sim.DashJump && !Sim.DashRun && Sim.Dash<=0)) &&
            (Sample!=52 || (!Sim.Nell.Grounded && Sim.DashJump)) &&
            (Sample!=96 || Sim.DashRollTime>0) &&
            (Sample!=152 || (!Sim.SharedMotion() && Sim.Nell.Grounded && Sim.Effort.BurstDebt>0 &&
                Sim.Effort.Breath>0 && Sim.SkinFlush>0 && Sim.Effort.HeartRate>60));
        if(!Passed || Sample==152)
        {
            UE_LOG(LogTemp,Display,TEXT("ORRA CITY EFFORT %s frame=%d pos=%s paths=%d bpm=%.2f debt=%.4f breath=%.4f flush=%.4f"),
                Passed?TEXT("PASS"):TEXT("FAIL"),Sample,*Sim.Nell.Pos.ToString(),Sim.MuscleWork.Num(),
                Sim.Effort.HeartRate,Sim.Effort.BurstDebt,Sim.Effort.Breath,Sim.SkinFlush);
            FPlatformMisc::RequestExitWithStatus(false,Passed?0:1);
        }
        return;
    }
    if(MotionFrame!=-1000)
    {
        const int Iterations=Remix?12:1;
        for(int i=0;i<Iterations;++i)Rehearse();
        return;
    }
    if(Preview)
    {
        DrawWorld(Dt);
        if(++TourFrame==65)
            FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/FString::Printf(TEXT("Orra%d.png"),ViewIndex),true,false);
        if(TourFrame==85)
        {
            if(FParse::Param(FCommandLine::Get(),TEXT("OrraTour")) && ViewIndex<22) {PreviewScene(++ViewIndex);TourFrame=0;}
            else FPlatformMisc::RequestExit(false);
        }
        return;
    }
    // Only the unattended input replay owns these samples. Controller
    // drift or the desktop mouse moving must not change its camera path.
    auto Tap=[&](FKey K){return YardPlayCheck?(K==EKeys::MouseScrollUp && YardPlayCheck->Scroll(Zoom)):PC->WasInputKeyJustPressed(K);};
    auto Down=[&](FKey K){return YardPlayCheck?(K==EKeys::W && YardPlayCheck->Forward()):PC->IsInputKeyDown(K);};
    auto Axis=[&](FKey K){return YardPlayCheck?0.f:PC->GetInputAnalogKeyState(K);};
    bool Confirm=Tap(EKeys::Enter)||Tap(EKeys::Gamepad_FaceButton_Bottom)||Tap(EKeys::SpaceBar);
    if(!Started)
    {
        HoldStrands();
        if(Confirm||Tap(EKeys::LeftMouseButton))
        {Started=true; Sound(294,1.1,.5,true);Sim.Notice(TEXT("Bell Street    /    Find the dressmaker.   H for controls"),5);}
        return;
    }
    if(Tap(EKeys::Escape)||Tap(EKeys::H)||Tap(EKeys::Gamepad_Special_Right)){Help=!Help;Map=false;}
    if(Tap(EKeys::M)||Tap(EKeys::Gamepad_Special_Left)){Map=!Map; Help=false;}
    if(Tap(EKeys::Tab))Hints=!Hints;
    if(Sim.Yard && Tap(EKeys::B))YardJoints=!YardJoints;
    if(Tap(EKeys::O) || (Help && Tap(EKeys::Gamepad_FaceButton_Left)))
    {
        FullWarnings=!FullWarnings;
        Sim.Notice(FullWarnings?TEXT("Full attack outlines"):TEXT("Body cues"),1.9f);
    }
    if(Tap(EKeys::R) || Tap(EKeys::Gamepad_DPad_Left))
    {
        if(Sim.Victory) { UGameplayStatics::OpenLevel(this,TEXT("SaintOrra"));return; }
        if(Sim.Yard)
        {
            Sim.YardReset(); YardPending={}; YardRemainder=0;
            YardSampleValid=false; YardZoom.Reset(348); YardHeight.Reset(YardAimHeight); CameraClearance=1; Pitch=-13; Zoom=348;
        }
        else Sim.Return();
        Help=Map=false; Yaw=0;
    }
    if(Tap(EKeys::I) || (Help && Tap(EKeys::Gamepad_FaceButton_Top)))
    {
        ImpactCamera=!ImpactCamera;
        Sim.Notice(ImpactCamera?TEXT("Camera response on"):TEXT("Camera response off"),1.8f);
    }
    if(Help||Map){HoldStrands();if(Confirm){Help=Map=false;}return;}
    if(Sim.Yard)
    {
        const FKey Marks[]={EKeys::Three,EKeys::Four,EKeys::Five,EKeys::Six,EKeys::Seven,EKeys::Eight,EKeys::Nine};
        static_assert(UE_ARRAY_COUNT(Marks)==UE_ARRAY_COUNT(Orra::Stations));
        for(int Slot=0;Slot<int(UE_ARRAY_COUNT(Marks));++Slot)
        {
            if(!Tap(Marks[Slot]))continue;
            const auto& Spot=Orra::Stations[Slot];
            Spot.MovePlayer(Sim);
            YardPending={}; YardRemainder=0; YardSampleValid=false;
            for(auto& Rig:Rigs)Rig.FirstPose=true;
            Zoom=348; Yaw=Spot.Facing; Pitch=-10; CameraClearance=1;
            YardHeight.Reset(Sim.Nell.Pos.Z+YardAimHeight); YardZoom.Reset(Zoom);
            Sim.Notice(Spot.Label,2.4f);
            break;
        }
    }
    if(Tap(EKeys::Equals)) Sensitivity=FMath::Min(2.f,Sensitivity+.1f);
    if(Tap(EKeys::Hyphen)) Sensitivity=FMath::Max(.2f,Sensitivity-.1f);
    float X=0,Y=0;
    if(!YardPlayCheck)PC->GetInputMouseDelta(X,Y);
    const auto MoveAxes=Orra::FMoveAxes::Read(Down(EKeys::W),Down(EKeys::S),Down(EKeys::D),Down(EKeys::A),
        Axis(EKeys::Gamepad_LeftY),Axis(EKeys::Gamepad_LeftX));
    if(MoveAxes.StickActive || Tap(EKeys::Gamepad_FaceButton_Bottom))Pad=true;
    else if(Down(EKeys::W)||FMath::Abs(X)>0 || Tap(EKeys::LeftMouseButton)) Pad=false;
    const float Pan=Axis(EKeys::Gamepad_RightX)+Down(EKeys::Right)-Down(EKeys::Left);
    const float Tilt=Axis(EKeys::Gamepad_RightY)+Down(EKeys::Up)-Down(EKeys::Down);
    Yaw+=Sensitivity*(X*2.6f+Pan*140*Dt);
    Pitch=FMath::Clamp(Pitch+Sensitivity*(Y*2.3f+Tilt*95*Dt),-64.f,48.f);
    Zoom=FMath::Clamp(Zoom+(Tap(EKeys::MouseScrollDown)-Tap(EKeys::MouseScrollUp))*
        (Sim.Yard && Zoom<150?14.f:45.f),Sim.Yard?56.f:245.f,800.f);
    if(Tap(EKeys::Q)||Tap(EKeys::MiddleMouseButton)||Tap(EKeys::Gamepad_RightThumbstick))
    {
        if(Sim.Target>=0) Sim.Target=-1;
        else Sim.Pick(Yaw,0);
    }
    if(Tap(EKeys::One)||Tap(EKeys::Gamepad_DPad_Up))Sim.Pick(Yaw,-1);
    if(Tap(EKeys::Two)||(!Sim.Yard && Tap(EKeys::Gamepad_DPad_Down)))Sim.Pick(Yaw,1);
    FOrraInput I;
    MoveAxes.Apply(I,Yaw,Orra::Forward,Sim.Yard);
    I.Pitch=Pitch;
    I.Jump=Tap(EKeys::SpaceBar)||Tap(EKeys::Gamepad_FaceButton_Bottom);
    I.Ascend=Down(EKeys::SpaceBar)||Down(EKeys::Gamepad_FaceButton_Bottom);
    I.Dive=I.Sneak=Down(EKeys::LeftControl)||Down(EKeys::C)||Down(EKeys::Gamepad_LeftTrigger);
    I.Guard=Down(EKeys::RightMouseButton)||Down(EKeys::K)||Down(EKeys::Gamepad_LeftShoulder);
    I.Attack=Tap(EKeys::LeftMouseButton)||Tap(EKeys::J)||Tap(EKeys::Gamepad_RightShoulder);
    I.Heavy=Tap(EKeys::L)||Tap(EKeys::F)||Tap(EKeys::Gamepad_RightTrigger);
    I.Sprint=Down(EKeys::LeftShift)||Down(EKeys::Gamepad_LeftThumbstick);
    I.Use=Tap(EKeys::E)||Tap(EKeys::Gamepad_FaceButton_Left);
    I.Evade=Tap(EKeys::LeftAlt)||Tap(EKeys::V)||Tap(EKeys::Gamepad_FaceButton_Right);
    I.Grapple=Tap(EKeys::G)||Tap(EKeys::Gamepad_FaceButton_Top);
    I.Tonic=Tap(EKeys::T)||Tap(EKeys::Gamepad_DPad_Right);
    I.Distract=Tap(EKeys::B)|| (I.Sneak && I.Use && Sim.At<0);
    if(Sim.Yard)
    {
        I.Roll=Tap(EKeys::C)||Tap(EKeys::LeftControl)||I.Tonic;
        I.Burst=I.Grapple;
        I.Guard|=Tap(EKeys::K)||Tap(EKeys::RightMouseButton)||Tap(EKeys::Gamepad_LeftShoulder);
        const bool PadLow=Down(EKeys::Gamepad_DPad_Down);
        I.Soak=Down(EKeys::U);
        I.Strafe=Down(EKeys::LeftAlt)||Down(EKeys::Gamepad_LeftTrigger);
        I.Evade=I.Roll||I.Burst||Tap(EKeys::V)||Tap(EKeys::Gamepad_FaceButton_Right);
        I.Tonic=I.Dive=I.Grapple=I.Distract=false;
        I.Sneak=Down(EKeys::Z)||PadLow;
        Orra::FMoveAxes::ApplyJog(I,Down(EKeys::X),Sim.Attached());
        if(Tap(EKeys::F6))PortraitShot=!PortraitShot;
        // Hand availability stays fixed from preparation through recovery.
        if(Sim.Nell.Grounded && !Sim.Attached() && !Sim.Nell.Block && !I.Guard &&
           Sim.SpringLeft<=0 && Sim.JumpRequest<=0 && Sim.Landing<=0 && Sim.Settle<=0 &&
           Sim.Dash<=0 && Sim.Stun<=0 && Sim.Strike<=0 && Sim.Held<=0 && Sim.Parry<=0 &&
           !I.Jump && !I.Use && !I.Evade && !I.Attack && !I.Heavy &&
           !YardPending.Jump && !YardPending.Use && !YardPending.Evade && !YardPending.Guard &&
           !YardPending.Attack && !YardPending.Heavy)
        {
            if(Tap(EKeys::Y))Sim.YardSwordHeld=!Sim.YardSwordHeld;
            if(Tap(EKeys::P))Sim.YardShieldHeld=!Sim.YardShieldHeld;
        }
        if(!Sim.YardSwordHeld)I.Attack=I.Heavy=false;
        YardTick(I,Dt);
    }
    else
    {
        // Preserve the city grapple and tonic bindings.
        I.Roll=I.Evade && I.Sneak;
        I.Burst=I.Evade && I.Sprint && !I.Roll;
        const int Steps=FMath::Max(1,FMath::CeilToInt(Dt*120));
        for(int j=0;j<Steps;j++)
        {
            Sim.Step(I,Dt/Steps);
            I.Distract=I.Tonic=I.Attack=I.Heavy=I.Use=I.Jump=I.Evade=I.Burst=I.Roll=I.Grapple=false;
        }
    }
    Atmosphere(Dt);
    if(Sim.Target>=0)
    {
        auto& E=Sim.Enemies[Sim.Target]; const FVector D=E.Pos-Sim.Nell.Pos;
        Yaw=Orra::Turn(Yaw,D.Rotation().Yaw,Dt*8);
        Pitch=Orra::Turn(Pitch,-12+FMath::RadiansToDegrees(FMath::Atan2(D.Z,double(D.Size2D())+Zoom)),Dt*4);
    }
    PresentFrame(Dt,true);
    if(YardPlayCheck)YardPlayCheck->After(*this,CheckStart,FPlatformTime::Seconds(),Dt);
}
FVector AOrraPawn::PresentationRoot() const
{
    const auto& N=Sim.Nell;
    if(!Sim.Yard || !YardSampleValid || YardRemainder<=0.f)return N.Pos;
    // Both live play and film show the completed physics tick at 60 Hz.
    // For a partial tick continue only the horizontal motion shared by
    // the last accepted displacement and the current velocity. Do not
    // predict across a vertical contact, a reversal or a blocked step.
    const FVector Delta=(N.Pos-PreviousRoot)*FVector(1.,1.,0.);
    const FVector Dir=Delta.GetSafeNormal();
    const double Speed=FMath::Clamp(N.Vel|Dir,0.,120.*Delta.Size());
    return N.Pos+Dir*(Speed*FMath::Min(double(YardRemainder),1./120.));
}
void AOrraPawn::PresentFrame(float Dt,bool Render)
{
    if(Sim.Yard && YardSampleValid && YardRemainder>0.f)
    {
        const float Alpha=FMath::Clamp(120.f*YardRemainder,0.f,1.f);
        auto& N=Sim.Nell;
        TGuardValue<FVector> Position(N.Pos,PresentationRoot());
        TGuardValue<float> Heading(N.Yaw,N.Yaw+Alpha*FMath::FindDeltaAngleDegrees(PreviousYaw,N.Yaw));
        TGuardValue<float> Stride(Sim.Gait,Sim.Gait+Alpha*FMath::UnwindRadians(Sim.Gait-PreviousGait));
        TGuardValue<float> Clock(Sim.Time,Sim.Time+Alpha*(Sim.Time-PreviousClock));
        UpdateView(Dt);
        if(Render)DrawWorld(Dt);
    }
    else
    {
        UpdateView(Dt);
        if(Render)DrawWorld(Dt);
    }
}
void AOrraPawn::UpdateView(float Dt)
{
    FVector Aim=Sim.Nell.Pos+FVector(0,0,149-CameraDrop.Step(Sim.Nell.Sneak?28.f:0.f,17.f,Dt));
    if(Sim.Yard)
    {
        // F6 is an optical preset. Preserve the orbit and the player's zoom on return.
        PortraitMix=FMath::Lerp(PortraitMix,PortraitShot?1.f:0.f,1.f-FMath::Exp(-12.f*Dt));
        const bool Arcade=OrraFanlight::Enabled();
        YardZoom.Step(FMath::Lerp(Zoom,Arcade?70.f:62.f,PortraitMix),18.f,Dt);
        YardFraming=1-FMath::SmoothStep(60.f,166.f,YardZoom.Value);
        // Match the longer station lens at portrait distance. The
        // extended boom still participates in the normal wall sweep.
        YardLensShift=GloveFrame>0?0.f:62.f*(1.f-FMath::SmoothStep(56.f,208.f,YardZoom.Value));
        YardLensShift+=6.f*PortraitMix;
        const OrraFanlight::FLens Lens(YardZoom.Value);
        if(Arcade)
        {
            YardFraming=Lens.Framing;
            YardLensShift=73.f*(1.f-FMath::SmoothStep(100.f,300.f,YardZoom.Value));
        }
        const float Height=Sim.Attached()?117.f:YardAimHeight;
        const float Offset=FMath::Lerp(Height,151.f,YardFraming);
        Aim+=Orra::Forward(Yaw+90)*(2.75*YardFraming);
        Aim.Z=YardHeight.Step(Sim.Nell.Pos.Z+Offset,Sim.Attached()?21.f:17.f,Dt);
        // Carry the seated pose with the interpolated root. Discard a stale
        // pose across a station cut before testing camera boom clearance.
        const FVector RootDelta=Sim.Nell.Pos-EyePlaneRoot;
        if(!EyePlane[0].IsZero() && RootDelta.Size()<136.)
        {
            const FVector Anchor=.5*(EyePlane[0]+EyePlane[1])+RootDelta;
            Aim=FMath::Lerp(Aim,Anchor-FVector(0,0,Arcade?Lens.AimDrop:1.7),double(Arcade?Lens.Face:PortraitMix));
        }
        // Anchor stays outside the wall even as the upper body passes over a lip.
        Aim.Z=FMath::Max(Aim.Z,Sim.Nell.Pos.Z+46.);
    }
    Look=FRotator(Pitch,Yaw,0);
    if(ImpactCamera && !Preview)
    {
        // Short damped displacement. Never write it into the player's aim.
        const float Since=.25f-Sim.ImpactLeft;
        const float Kick=Sim.ImpactForce*FMath::Exp(-Since*18)*FMath::Cos(Since*43)*(Sim.ImpactLeft>0);
        const float Land=(Sim.Yard?FOrraSim::YardLanding:.25f)-Sim.Landing;
        const float Dip=FMath::Clamp(Sim.LandingSpeed/820.f,0.f,1.f)*
            FMath::Sin(26*Land)*FMath::Exp(-Land*12)*(Sim.Landing>0);
        CameraDrive=Sim.Yard?0.f:FMath::FInterpTo(CameraDrive,Sim.MoveDrive,Dt,10);
        Aim.Z-=7*Dip+3*Kick;
        Look.Pitch+=Kick*.92f-Dip*.69f+CameraDrive*.23f;
        Look.Roll=Kick*(Sim.ImpactType==3?-.39f:.34f);
    }
    const bool Boss=Sim.Target>=0 && Sim.Enemies[Sim.Target].Boss();
    float Distance=(Sim.Yard?YardZoom.Value+YardLensShift:Zoom)+CameraRange.Step(Boss?135.f:0.f,11.f,Dt);
    const FVector Want=Aim-Look.Vector()*Distance+Orra::Forward(Yaw+90)*(Sim.Yard?24.*(1.-YardFraming):49.);
    FVector Next=Want;
    if(Sim.Yard)
    {
        // Solve the first contact continuously along the whole camera boom.
        // Quantised probes produced a visible 1/36th-arm pop at every corner.
        const FVector Axis=Want-Aim;
        double Safe=Axis.Z<0 ? FMath::Clamp((14.-Aim.Z)/Axis.Z,0.,1.) : 1.;
        for(const auto& Wall:Sim.Walls)
        {
            if(!Sim.On(Wall.Gate))continue;
            const FBox Bounds=Wall.Bounds.ExpandBy(14.);
            double In=0.,Out=Safe;
            for(int D=0;D<3 && In<=Out;++D)
            {
                if(FMath::Abs(Axis[D])<1.e-6)
                {
                    if(Aim[D]<Bounds.Min[D] || Aim[D]>Bounds.Max[D])Out=-1.;
                    continue;
                }
                const double A=(Bounds.Min[D]-Aim[D])/Axis[D];
                const double B=(Bounds.Max[D]-Aim[D])/Axis[D];
                In=FMath::Max(In,FMath::Min(A,B));
                Out=FMath::Min(Out,FMath::Max(A,B));
            }
            if(In<=Out && In>0.)Safe=In;
        }
        Next=Aim+Axis*Safe;
    }
    else for(int i=1;i<=36;i++)
    {
        const FVector P=FMath::Lerp(Aim,Want,i/36.f);
        if(!Sim.Clear(Aim,P) || Sim.Solid(P-FVector(0,0,23),18))
        { Next=FMath::Lerp(Aim,Want,FMath::Max(0.f,(i-2)/36.f));break; }
    }
    const float Reach=FVector::Dist(Aim,Next)/FMath::Max(1.,FVector::Dist(Aim,Want));
    CameraClearance=FMath::Min(Reach,CameraClearance+(1-CameraClearance)*(1-FMath::Exp(-8*Dt)));
    Eye=FMath::Lerp(Aim,Want,CameraClearance);
}
void AOrraPawn::CalcCamera(float Dt,FMinimalViewInfo& V)
{
    V.Location=Eye; V.Rotation=Look; V.FOV=Sim.Yard?FMath::Lerp(66.f,GloveFrame>0?45.f:25.8f,YardFraming):PortraitTake?54.7f:Study?49:Preview && ViewIndex>=10 && ViewIndex<=20 ? 43 : 80; V.bConstrainAspectRatio=false;
    V.PostProcessBlendWeight=1;
    auto& P=V.PostProcessSettings;
    const bool ListeningCamera=YardRecord && FParse::Param(FCommandLine::Get(),TEXT("YardListening"));
    if(Sim.Yard && (YardFraming>.001f || ListeningCamera))
    {
        P.bOverride_DepthOfFieldFocalDistance=P.bOverride_DepthOfFieldFstop=true;
        P.DepthOfFieldFocalDistance=FMath::Max(26.f,(YardZoom.Value+YardLensShift)*CameraClearance-10.f);
        P.DepthOfFieldFstop=FMath::Lerp(32.f,8.f,YardFraming);
        if(StationView>0)
        {
            const bool Rear=TurnFrame>0;
            // AUTO sensor fit uses the longer image dimension in Blender.
            const float Angle=Rear?float(FMath::RadiansToDegrees(2.*FMath::Atan(18.*992./(1120.*109.)))):float(FMath::RadiansToDegrees(2.*FMath::Atan(18./96.)));
            V.FOV=FMath::Lerp(V.FOV,Rear?1.43f*Angle:1.18f*Angle,StationView);
            P.DepthOfFieldFocalDistance=FMath::Lerp(P.DepthOfFieldFocalDistance,Rear?143.f:107.89733f,StationView);
            P.DepthOfFieldFstop=FMath::Lerp(P.DepthOfFieldFstop,Rear?18.f:11.f,StationView);
            P.bOverride_DepthOfFieldSensorWidth=true;
            P.DepthOfFieldSensorWidth=Rear?31.886f:36.f;
        }
        if(ListeningCamera)
        {
            V.FOV=float(OrraNightStanding::Fov);
            V.AspectRatio=float(OrraNightStanding::Width)/OrraNightStanding::Height;
            V.bConstrainAspectRatio=true;
            P.DepthOfFieldFocalDistance=OrraNightStanding::DepthOfField?float(OrraNightStanding::Focus):0.f;
            P.DepthOfFieldFstop=float(OrraNightStanding::Aperture);
        }
        if(GloveFrame>0)
        {
            V.FOV=float(OrraGloveStage::Fov);
            V.AspectRatio=float(OrraGloveStage::Width)/OrraGloveStage::Height;
            V.bConstrainAspectRatio=true;
            P.DepthOfFieldFocalDistance=float(OrraGloveStage::AtFrame(GloveFrame).Focus);
            P.DepthOfFieldFstop=26.f;
            P.bOverride_DepthOfFieldSensorWidth=true;
            P.DepthOfFieldSensorWidth=36.f;
        }
    }
    if(Sim.Yard && PortraitMix>.001f)
    {
        // 100 mm on a full-frame horizontal gate. UE focus is axial distance.
        const FVector Axis=V.Rotation.Vector();
        const double Near=FMath::Min((EyePlane[0]-Eye)|Axis,(EyePlane[1]-Eye)|Axis);
        const float Focus=Near>20. && Near<500. ? float(Near) : float(YardZoom.Value+YardLensShift);
        V.FOV=FMath::Lerp(V.FOV,20.40795f,PortraitMix);
        // The default vertical-FOV rule derives a scale from AspectRatio.
        // Use the live gate to preserve the 36 mm horizontal sensor width.
        auto* Client=GetWorld()->GetGameViewport();
        if(Client && Client->Viewport && !V.bConstrainAspectRatio)
        {
            const FIntPoint Size=Client->Viewport->GetSizeXY();
            if(Size.X>0 && Size.Y>0)
                V.AspectRatio=FMath::Lerp(V.AspectRatio,float(Size.X)/float(Size.Y),PortraitMix);
        }
        P.bOverride_DepthOfFieldSensorWidth=true;
        P.DepthOfFieldSensorWidth=36.f;
        const float PriorStop=P.bOverride_DepthOfFieldFstop?P.DepthOfFieldFstop:32.f;
        P.bOverride_DepthOfFieldFocalDistance=P.bOverride_DepthOfFieldFstop=true;
        P.DepthOfFieldFocalDistance=Focus;
        P.DepthOfFieldFstop=FMath::Lerp(PriorStop,2.8f,PortraitMix);
    }
    if(Sim.Yard && OrraFanlight::Enabled())
    {
        const OrraFanlight::FLens Lens(YardZoom.Value);
        V.FOV=FMath::RadiansToDegrees(2.f*FMath::Atan(18.f/Lens.Mm));
        const FVector Axis=V.Rotation.Vector();
        const double NearEye=FMath::Min((EyePlane[0]-Eye)|Axis,(EyePlane[1]-Eye)|Axis);
        const float Body=float((Sim.Nell.Pos+FVector(0,0,128)-Eye)|Axis);
        P.bOverride_DepthOfFieldSensorWidth=true;
        P.DepthOfFieldSensorWidth=36.f;
        P.bOverride_DepthOfFieldFocalDistance=P.bOverride_DepthOfFieldFstop=true;
        P.DepthOfFieldFstop=Lens.Stop;
        P.DepthOfFieldFocalDistance=FMath::Max(26.f,FMath::Lerp(Body,float(NearEye),NearEye>20.?Lens.Face:0.f));
    }
    const double FaceDistance=FMath::Max(1.,(V.Location-(Sim.Nell.Pos+FVector(0,0,153))).Size());
    const float FaceSize=float(11.5/(FaceDistance*FMath::Tan(FMath::DegreesToRadians(.5*V.FOV))));
    const float Closeness=FMath::SmoothStep(.045f,.21f,FaceSize);
    if(Study)
    {
        P.bOverride_DepthOfFieldFocalDistance=P.bOverride_DepthOfFieldFstop=true;
        P.DepthOfFieldFocalDistance=FaceStudy ? Zoom-2.f : FMath::Max(35.f,Zoom-6.f);
        P.DepthOfFieldFstop=FaceStudy?9.f:PortraitTake?6.3f:NellStudy?4.8f:4.7f;
    }
    if(Preview && ViewIndex>=10 && ViewIndex<=20)
    {
        P.bOverride_DepthOfFieldFocalDistance=P.bOverride_DepthOfFieldFstop=true;
        const float Focus[]={101,170,280,196,387,1050,780,486,470,163,400};
        P.DepthOfFieldFocalDistance=Focus[FMath::Clamp(ViewIndex-10,0,10)];
        P.DepthOfFieldFstop=3.2f;
    }
    P.bOverride_AutoExposureMinBrightness=P.bOverride_AutoExposureMaxBrightness=true;
    P.AutoExposureMinBrightness=P.AutoExposureMaxBrightness=0;
    P.bOverride_AutoExposureBias=true; P.AutoExposureBias=.59f;
    if(Sim.Yard)
    {
        const float Window=Closeness;
        if(OrraFanlight::Enabled())P.AutoExposureBias=.57f-.26f*Closeness;
        else P.AutoExposureBias+=GloveFrame>0?-.10f:-.41f*Window-.09f*PortraitMix;
        // OCIO receives exposed linear scene colour with no display LUT.
        P.bOverride_ColorGradingIntensity=true;
        P.ColorGradingIntensity=0.f;
        P.bOverride_LocalExposureHighlightContrastScale=P.bOverride_LocalExposureShadowContrastScale=true;
        P.LocalExposureHighlightContrastScale=P.LocalExposureShadowContrastScale=.8f+.2f*Window;
    }
    P.bOverride_MotionBlurAmount=true; P.MotionBlurAmount=0;
    P.bOverride_VignetteIntensity=true; P.VignetteIntensity=.39f;
    P.bOverride_BloomIntensity=true; P.BloomIntensity=Sim.Yard?.13f:.41f;
    if(Sim.Yard){P.bOverride_LensFlareIntensity=true; P.LensFlareIntensity=0;}
    P.bOverride_AmbientOcclusionIntensity=true; P.AmbientOcclusionIntensity=1.15f;
    P.bOverride_AmbientOcclusionRadius=true; P.AmbientOcclusionRadius=105.f;
    if(!Sim.Yard)
    {
        P.bOverride_ColorSaturation=true; P.ColorSaturation=FVector4(1,1,1,.84);
        P.bOverride_ColorContrast=true; P.ColorContrast=FVector4(1.03,1.025,1.025,1);
    }
    if(Sim.Yard && GloveFrame<=0)
    {
        const float Stage=Closeness;
        // The area lights already resolve brow and cheek contact. Limit
        // a second, view-dependent darkening across the face.
        P.AmbientOcclusionIntensity=FMath::Lerp(1.15f,.48f,Stage);
        P.AmbientOcclusionRadius=FMath::Lerp(105.f,26.f,Stage);
    }
    P.bOverride_SceneColorTint=true;
    P.SceneColorTint=Sim.Nell.Pos.Z< -235?FLinearColor(.22,.69,.75):FLinearColor(1,1-Sim.HurtFlash,1-Sim.HurtFlash);
    (void)Dt;
}
void AOrraPawn::PreviewScene(int32 Id)
{
    const FVector Positions[]={{-3720,0,0},{-630,0,0},{3000,-4460,320},{3450,4260,475},{9680,0,1060},{3110,204,0},{5650,-4610,900},{-2210,-54,0},{4260,1850,-550},{7130,-122,1060}};
    if(Id==21 || Id==22){Sim=FOrraSim();Sim.Layout();}
    Sim.Nell.Pos=Positions[Id==21?3:Id==22?5:FMath::Clamp(Id,0,9)]; Sim.Reel=Id>=2;
    Sim.Night=Id==21?135:Id==22?205:Id==7?197:103;
    Sim.GardenWon=Id==4 || Id==3 || Id==6; Sim.TrainWon=Id==4 || Id==9; Sim.Pall=Id==3?2:0; Sim.Filled=Sim.Valve=Id>=3;
    Sim.Nell.Yaw=Yaw=Id==6?182:Id==3?15:Id==8?37:Id==9?8:Id==5?-8:0;
    if(Id==21){Sim.Pall=1;Sim.GardenWon=true;Sim.Nell.Yaw=Yaw=16;}
    if(Id==22){Sim.Pall=0;Sim.Nell.Yaw=Yaw=-9;}
    for(auto& Rig:Rigs){Rig.FirstPose=true;Rig.Last=FVector::ZeroVector;}
    Runoff.Reset();Impacts.Reset();Debris=FOrraDebris{};
    Pitch=Id==6?-27:Id==3?-5:Id==8?0:Id==1?-5:-11;
    Zoom=Id==1?566:Id==6?322:475; Sim.Area=Sim.District(Sim.Nell.Pos);
    for(auto& E:Sim.Enemies)
    {
        E.Present=Sim.Manifest(E); E.Active=E.Present;
        if(Id==7 && (E.Kind==EKind::Caller || E.Kind==EKind::Crawler))E.Present=false;
        if(Id==8 && E.Kind==EKind::Veil)E.Yaw=218;
    }
    UpdateView(.025);
    #include "OrraPortraits.inl"
}


void AOrraPawn::NellPose(FName Segment,float Bend,float Turn,float Tilt)
{
    if(!Sim.Yard)return;
    if(!BodyTrim.Set(Segment,FRotator(Bend,Turn,Tilt)))
        UE_LOG(LogTemp,Warning,TEXT("NellPose needs Pelvis, Lumbar, Ribs, Sternum, Left, Right or Reset and three angles."));
}

void AOrraPawn::YardTick(const FOrraInput& Input,float Dt)
{
    // Poll once, keep edge events until a physics tick consumes them.
    FOrraInput Next=Input;
    if(YardPending.Jump && !Next.Jump && Next.Dir.IsNearlyZero())
        Next.Dir=YardPending.Dir;
    Next.Jump|=YardPending.Jump; Next.Use|=YardPending.Use;
    Next.Attack|=YardPending.Attack; Next.Heavy|=YardPending.Heavy;
    Next.Guard|=YardPending.Guard;
    if(!Next.Evade && YardPending.Evade)
    {
        Next.Evade=true; Next.Roll=YardPending.Roll; Next.Burst=YardPending.Burst;
        Next.Dir=YardPending.Dir;
    }
    constexpr float StepTime=1.f/120;
    YardRemainder+=Dt;
    YardPending=Next;
    while(YardRemainder+1.e-7f>=StepTime)
    {
        PreviousRoot=Sim.Nell.Pos;
        PreviousYaw=Sim.Nell.Yaw; PreviousGait=Sim.Gait; PreviousClock=Sim.Time;
        Sim.Step(Next,StepTime);
        YardSampleValid=Sim.Nell.Grounded && !Sim.Attached() && Sim.Dash<=0 &&
            Sim.HitPause<=0 && FVector::DistSquared(PreviousRoot,Sim.Nell.Pos)<100.;
        YardRemainder-=StepTime;
        Next=Input;
        Next.Jump=Next.Use=Next.Attack=Next.Heavy=Next.Evade=Next.Roll=Next.Burst=false;
        YardPending={};
    }
}
#include "OrraYardFilm.inl"

void AOrraPawn::NellFinger(int32 Hand,int32 Digit,float Base,float Middle,float Tip)
{
    if(Hand<0 || Hand>1 || Digit<0 || Digit>4)return;
    FingerTrim[Hand][Digit]=FVector(Base,Digit?Middle:Tip,Tip);
}

void AOrraPawn::NellGrip(int32 Hand,float Fist,float Cup,float Fan,float Oppose,float ThumbClearance,float ThumbWrap)
{
    if(Hand<0 || Hand>1)return;
    auto& T=HandTrim[Hand];
    T.Fist=FMath::Clamp(Fist,0.f,1.f);
    T.Cup=FMath::Clamp(Cup,-1.f,1.f);
    T.Fan=FMath::Clamp(Fan,-1.f,1.f);
    T.Oppose=FMath::Clamp(Oppose,-1.f,1.f);
    T.Clearance=FMath::Clamp(ThumbClearance,0.f,1.f);
    T.Wrap=FMath::Clamp(ThumbWrap,0.f,1.f);
}

void AOrraPawn::NellCurl(int32 Hand,int32 Digit,float Curl)
{
    if(Hand<0 || Hand>1 || Digit<1 || Digit>4)return;
    HandTrim[Hand].Curl[Digit-1]=FMath::Clamp(Curl,0.f,1.f);
}

void FOrraHandTrim::Apply(OrraGloveMotion::FSample& Input) const
{
    Input.Fist=FMath::Clamp(Input.Fist+Fist,0.f,1.f);
    Input.Cup=FMath::Clamp(Input.Cup+Cup,-1.f,1.f);
    Input.Fan=FMath::Clamp(Input.Fan+Fan,-1.f,1.f);
    Input.Oppose=FMath::Clamp(Input.Oppose+Oppose,-1.f,1.f);
    Input.ThumbClearance=FMath::Clamp(Input.ThumbClearance+Clearance,0.f,1.f);
    Input.ThumbWrap=FMath::Clamp(Input.ThumbWrap+Wrap,0.f,1.f);
    for(int D=0;D<4;++D)Input.Curl[D]=FMath::Clamp(Input.Curl[D]+Curl[D],0.f,1.f);
}
