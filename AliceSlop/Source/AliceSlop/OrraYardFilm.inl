#include "ProceduralMeshComponent.h"
#include "Components/LightComponent.h"

void AOrraPawn::YardFilm()
{
    const bool Fanlight=OrraFanlight::Enabled();
    const bool Audit=Fanlight && YardClose && FParse::Param(FCommandLine::Get(),TEXT("FanlightAudit"));
    const bool Hands=FParse::Param(FCommandLine::Get(),TEXT("YardHands"));
    const bool YardWalkPass=FParse::Param(FCommandLine::Get(),TEXT("YardWalk"));
    const bool StudyPlate=FParse::Param(FCommandLine::Get(),TEXT("YardProof"));
    const bool TressStudy=FParse::Param(FCommandLine::Get(),TEXT("YardStrands"));
    // This is an explicit weather fixture for the wet Blender comparison.
    // Camera changes and character actions never supply water.
    const bool WetReference=FParse::Param(FCommandLine::Get(),TEXT("YardNightRain"));
    const bool Quiet=FParse::Param(FCommandLine::Get(),TEXT("YardQuiet"));
    const bool ListeningTake=FParse::Param(FCommandLine::Get(),TEXT("YardListening"));
    const bool WindowShot=YardPerformance && !Quiet && !ListeningTake && !Hands && !YardWalkPass && !TressStudy;
    if(YardWalkPass)YardJoints=true;
    if(TressStudy)TurnFrame=FMath::Clamp(129.+FMath::Max(YardFrame,0)*.4,129.,236.);
    StationView=(TressStudy || Quiet)?1.f:WindowShot?1.f-FMath::SmoothStep(263.f,400.f,float(YardFrame)):0.f;
    if(Quiet || Hands || YardWalkPass || TressStudy || ListeningTake)YardPerformance=true; // share the 60 Hz performance clock and audio mix
    constexpr float Dt=1.f/60;
    const int Length=YardCourse?Orra::ShotFrames:Quiet?960:ListeningTake?720:YardWalkPass?720:TressStudy?300:Hands?420:YardPerformance?1200:YardContext?210:Orra::ShotFrames;
    int Limit=YardCourse?Length*int(UE_ARRAY_COUNT(Orra::Stations)):StudyPlate?201:YardContext?4*Length:Length;
    const bool Review=FParse::Param(FCommandLine::Get(),TEXT("YardReview"));
    const bool Numerical=FParse::Param(FCommandLine::Get(),TEXT("nullrhi"));
    int32 Station=0;
    if(FParse::Value(FCommandLine::Get(),TEXT("YardReviewStation="),Station))
    {
        if(!Review || !YardCourse || Station<3 || Station>=3+int(UE_ARRAY_COUNT(Orra::Stations)))
        {
            UE_LOG(LogTemp,Error,TEXT("Select a playable station 3 to 9 in a Course review"));
            FPlatformMisc::RequestExitWithStatus(false,1);
            return;
        }
        Limit=Length;
    }
    const bool DashReview=FParse::Param(FCommandLine::Get(),TEXT("YardDashJump"));
    if(DashReview && (!Review || Station!=9 || FParse::Param(FCommandLine::Get(),TEXT("YardJumpStarts"))))
    {
        UE_LOG(LogTemp,Error,TEXT("YardDashJump needs a dedicated station 9 course review"));
        FPlatformMisc::RequestExitWithStatus(false,1);
        return;
    }
    const bool StartsReview=Review && Station==5 && FParse::Param(FCommandLine::Get(),TEXT("YardJumpStarts"));
    const bool RunReview=Review && Station==4 && FParse::Param(FCommandLine::Get(),TEXT("YardRunCourse"));
    // Review-only sample runs write to a separate directory. They cannot
    // be mistaken for complete takes by the normal publication path.
    int32 ReviewFrames=0;
    if(Review && FParse::Value(FCommandLine::Get(),TEXT("YardReviewFrames="),ReviewFrames))
        Limit=FMath::Clamp(ReviewFrames,1,Limit);
    const FString Path=FPaths::ProjectSavedDir()/(Audit?TEXT("NellLightStudy"):Fanlight?TEXT("NellFanlightFrames"):Review?TEXT("NellReviewFrames"):TEXT(""))/(DashReview?TEXT("OrraDashJump"):StartsReview?TEXT("OrraJumpStarts"):RunReview?TEXT("OrraRunCourse"):YardCourse?TEXT("OrraYardCourse"):Quiet?TEXT("OrraYardQuiet"):ListeningTake?TEXT("OrraYardListening"):StudyPlate?TEXT("OrraStageProof"):YardWalkPass?TEXT("OrraYardWalk"):TressStudy?TEXT("OrraYardStrands"):Hands?TEXT("OrraYardHands"):YardPerformance?TEXT("OrraYardPerformance"):YardClose?TEXT("OrraYardClose"):YardContext?TEXT("OrraYardContext"):YardRunStudy?TEXT("OrraYardRun"):YardJoints?TEXT("OrraYardRig"):TEXT("OrraYard"));
    // Match the authored camera including roll. The arm solve has already
    // applied the common floor correction to the wrist in YardChain.
    auto FrameHand=[&]()
    {
        if(Rigs.IsEmpty())return;
        if(StationView>0)
        {
            const auto Lens=OrraNightStage::At(Quiet?97.:TressStudy?TurnFrame:Rigs[0].Mind.Frame,TressStudy);
            if(YardFrame<=0)StageOrigin=BodyPins[0]-Sim.Nell.Pos-Lens.Skull;
            if(StudyPlate && YardFrame%5==0)
                UE_LOG(LogTemp,Display,TEXT("YARD_STAGE %d head=%s collar=%s offset=%s"),YardFrame,
                    *(BodyPins[0]-Sim.Nell.Pos).ToString(),*(BodyPins[1]-Sim.Nell.Pos).ToString(),*StageOrigin.ToString());
            Eye=FMath::Lerp(Eye,Sim.Nell.Pos+StageOrigin+Lens.Eye+
                (TressStudy?FVector(0.,0.,2.4):FVector(0.,0.,.71)),double(StationView));
            Look=FQuat::Slerp(Look.Quaternion(),Lens.Camera,StationView).Rotator();
            CameraClearance=1;
        }
        if(ListeningTake)
        {
            Eye=Sim.Nell.Pos+OrraNightStanding::Eye;
            Look=OrraNightStanding::Camera.Rotator();
            CameraClearance=1;
        }
        if(!Hands)return;
        const auto Stage=OrraGloveStage::AtFrame(GloveFrame);
        const auto& Rig=Rigs[0];
        const FQuat Heading=FRotator(0.,Rig.Motion.Facing.Value,0.).Quaternion();
        Eye=YardChain[0][2]+Heading.RotateVector(Stage.CameraOffset);
        Look=(Heading*Stage.Camera).Rotator();
        CameraClearance=1;
    };
    // Build temporal history at the same world mark, light and wetness as
    // the opening exposure. Moving to this mark on frame zero ghosts the face.
    auto StageListening=[&]()
    {
        Sim.Nell.Pos=FVector(-155,0,0); Sim.Nell.Yaw=0;
        if(Quiet)Sim.YardSwordHeld=false; // Free right hand for the resting performance.
        if(WetReference){Sim.SurfaceFilm=.67f; Sim.Fabric.Saturate(.67f);}
        Hints=false; Yaw=169; Pitch=-4.65; Zoom=Quiet?56:418;
        YardHeight.Reset(83.4); YardZoom.Reset(Zoom);
    };
    if(YardFrame<0)
    {
        if(YardFrame==-44)
        {
            IFileManager::Get().MakeDirectory(*Path,true);
            Mix.SetNumZeroed(Limit*800*2);
            UE_LOG(LogTemp,Display,TEXT("YARD_MOTION live-course-v2 60 %d"),Limit);
            if(!Review)UE_LOG(LogTemp,Display,TEXT("YARD_STRAND_RENDER 1"));
            if(Station)UE_LOG(LogTemp,Display,TEXT("YARD_REVIEW_STATION %d %d"),Station,Limit);
        }
        if(ListeningTake || Quiet)StageListening();
        if(Audit){Yaw=161;Pitch=-9;Zoom=373;YardZoom.Reset(Zoom);}
        if(Hands){Hints=false;GloveFrame=1.;Zoom=42;YardZoom.Reset(Zoom);}
        PresentFrame(Dt,true); FrameHand(); ++YardFrame; return;
    }
    if(Audit)
    {
        // Hold a single wide shot, including the glass, masonry and drapery.
        constexpr int Modes[]={0,3,5,4,13,0};
        constexpr int Dwell=10;
        auto* Mode=IConsoleManager::Get().FindConsoleVariable(TEXT("r.Lumen.Visualize"));
        if(!Mode)UE_LOG(LogTemp,Fatal,TEXT("Missing r.Lumen.Visualize"));
        const int Phase=YardFrame/Dwell;
        if(Phase>=int(UE_ARRAY_COUNT(Modes))){FPlatformMisc::RequestExit(false);return;}
        if(YardFrame%Dwell==0)Mode->Set(int32(Modes[Phase]),ECVF_SetByConsole);
        if(YardFrame%Dwell==Dwell-1)
        {
            const int Current=Mode->GetInt();
            if(Current!=Modes[Phase])UE_LOG(LogTemp,Fatal,TEXT("Unable to switch Lumen mode"));
            UE_LOG(LogTemp,Display,TEXT("FANLIGHT Lumen %d"),Current);
            FScreenshotRequest::RequestScreenshot(Path/FString::Printf(TEXT("light%02d_%02d.png"),Phase,Current),false,false);
        }
        HoldStrands();
        ++YardFrame;
        return;
    }
    // Hold the actual first pose and lens. Exclude one emitter at a time
    // and let the temporal history settle before reading it back. Never
    // replace production frames with the diagnostics.
    if(Review && ListeningTake && !ReviewLights.IsEmpty() && YardFrame>0)
    {
        HoldStrands();
        constexpr int Settle=12;
        const int Pass=(YardFrame-1)/Settle;
        if(Pass>ReviewLights.Num())
        {
            if(++YardFrame>Settle*(ReviewLights.Num()+1)+5)FPlatformMisc::RequestExit(false);
            return;
        }
        if((YardFrame-1)%Settle==0)
            for(int i=0;i<ReviewLights.Num();++i)
                if(ULightComponent* Lamp=ReviewLights[i].Value.Get())Lamp->SetVisibility(i!=Pass-1);
        if(YardFrame%Settle==0)
        {
            const FString Omit=Pass==0?TEXT("None"):ReviewLights[Pass-1].Key;
            UE_LOG(LogTemp,Display,TEXT("YARD_LIGHT omit %s"),*Omit);
            FScreenshotRequest::RequestScreenshot(Path/(TEXT("omit")+Omit+TEXT(".png")),false,false);
        }
        ++YardFrame;
        return;
    }
    if(YardFrame>=Limit)
    {
        // The numerical stations share the review directory with the
        // rendered jump shot. Keep that shot's audio paired with its frames.
        if(YardFrame==Limit && !Numerical)
        {
            TArray<uint8> PCM;
            PCM.Append(reinterpret_cast<const uint8*>(Mix.GetData()),Mix.Num()*sizeof(float));
            FFileHelper::SaveArrayToFile(PCM,*(Path/TEXT("mix.f32")));
        }
        if(++YardFrame==Limit+6)FPlatformMisc::RequestExit(false);
        return;
    }
    MotionFrame=YardFrame;
    const int Variant=Station?Station-3:YardFrame/Length;
    const bool JointStudy=YardJoints && !YardPerformance;
    const auto& Spot=Orra::Stations[YardCourse?Variant:JointStudy?(YardRunStudy?1:3):3];
    const int Take=DashReview?11:StartsReview?10:RunReview?12:Spot.Route;
    const int LocalFrame=YardFrame%Length;
    const int K=LocalFrame;
    if(!LocalFrame)
    {
        Spot.Place(Sim);
        YardRemainder=0; YardPending={}; CameraClearance=1; YardSampleValid=false;
        YardHeight.Reset(Sim.Nell.Pos.Z+(Spot.Range<90?151.f:YardAimHeight));
        for(auto& Rig:Rigs)Rig.FirstPose=true;
        Yaw=Spot.View; Pitch=Spot.Tilt; Zoom=Spot.Range;
        Hints=false;
        if(JointStudy){Yaw=87; Pitch=-3; Zoom=340;}
        if(YardContext)
        {
            Hints=false;
            YardSampleValid=false;
            Sim.YardSwordHeld=Variant==3;
            Sim.YardShieldHeld=Variant==1;
            // Recreate a later free-handed approach. The same live planner
            // still measures the rail, both lanes and the receiving floor.
            if(Variant==2)Sim.FreeSweeps=Orra::SinglePassesBeforeTuck;
            if(Variant==3){Sim.SurfaceFilm=Sim.BootWater=1;Sim.Fabric.Saturate(1);}
            Yaw=Variant==1?-52:52; Pitch=-8; Zoom=296;
        }
        if(ListeningTake || Quiet)StageListening();
        else if(YardClose || YardPerformance)
        {
            Sim.Nell.Pos=YardPerformance?FVector(-155,0,0):FVector::ZeroVector;
            if(WetReference)
            {
                Sim.SurfaceFilm=.67f;
                Sim.Fabric.Saturate(.67f);
            }
            Hints=false; Yaw=166; Pitch=-2; Zoom=Hands?42:56;
            YardHeight.Reset(151);
            if(Fanlight && YardClose)
            {
                Sim.Nell.Pos=OrraFanlight::Mark; Sim.Nell.Yaw=0;
                Yaw=157;Zoom=70;
            }
            if(YardWalkPass)
            {
                Sim.Nell.Pos=FVector(-705,-1160,0);
                Yaw=88;Pitch=-2;Zoom=263;
                YardHeight.Reset(YardAimHeight);
            }
            if(TressStudy){Yaw=-21.65; Pitch=-4.74; Zoom=56; YardHeight.Reset(137);}
        }
        YardZoom.Reset(Zoom);
    }
    FOrraInput I{};
    auto Hold=[&](){I=FOrraInput{};};
    if(YardCourse || JointStudy)
    {
        I=Orra::CourseInput(Take,LocalFrame,Sim);
        if(StartsReview || DashReview || RunReview)
        {
            UE_LOG(LogTemp,Display,TEXT("YARD_INPUT %d %.4f %.4f %d"),YardFrame,I.Dir.X,I.Dir.Y,int(I.Jump));
        }
        if(YardCourse)
        {
            auto EaseView=[&](float A,float B){return FMath::SmoothStep(A,B,float(LocalFrame));};
            if(Take==8)
            {
                Zoom=72+307*EaseView(12,109)-292*EaseView(392,479);
                Yaw=163-94*EaseView(62,294)+83*EaseView(312,479);
                Pitch=-2-4*EaseView(42,108)+4*EaseView(392,479);
            }
            if(Take==9)Yaw=119-49*EaseView(12,403);
            if(Take==3)Yaw=-65-32*EaseView(46,380);
            if(Take==10)Yaw=81+78*EaseView(118,178)-39*EaseView(280,341);
            if(Take==0)Yaw=-54-22*EaseView(133,261);
            if(Take==1)Yaw=-51-27*EaseView(0,203);
        }
    }
    if(YardContext && LocalFrame<150)
    {
        I.Dir=FVector(1,0,0); I.ForwardAxis=1;
        I.Sprint=true; I.Jump=LocalFrame==70;
    }
    if(YardClose && Fanlight)
    {
        // A single dolly from the near eye, through the bodice, to boots
        // and full walk. Same optical stops and world lighting as play.
        Hold();
        auto Ease=[&](float A,float B){return FMath::SmoothStep(A,B,float(K));};
        Yaw=157+32*Ease(8,221)-64*Ease(224,467);
        Pitch=-2-3*Ease(235,405);
        Zoom=70-14*Ease(8,91)+61*Ease(112,228)+269*Ease(219,403);
        if(K>=265 && K<415){I.Dir=FVector(1,0,0); I.ForwardAxis=1;}
    }
    else if(YardClose)
    {
        Hold();
        Yaw=166.f+39.f*FMath::SmoothStep(37.f,165.f,float(K));
        Zoom=56+129*FMath::SmoothStep(110.f,195.f,float(K));
        if(K>=141 && K<213){I.Dir=FVector(1,0,0); I.ForwardAxis=1;}
    }
    if(Hands)
    {
        Hold();
        GloveFrame=FMath::Min(double(OrraGloveStage::Count),1.+K*OrraGloveStage::Fps/60.);
    }
    else if(Quiet || YardWalkPass || TressStudy || ListeningTake)
    {
        Hold();
        if(YardWalkPass)
        {
            // Continuous change of view shows the weight crossing both
            // hips as well as the timing of the heel roll in profile.
            Yaw=91+87*FMath::SmoothStep(52.f,159.f,float(K))-161*FMath::SmoothStep(243.f,383.f,float(K));
            // Hold the rear view past the last step, then come around
            // to the settled hands and face without a pose reset or cut.
            Yaw+=151*FMath::SmoothStep(491.f,675.f,float(K));
            Zoom=246;
        }
        if(YardWalkPass && K>=30 && K<425)
        {
            I.Dir=FVector(1,0,0); I.ForwardAxis=1;
        }
    }
    else if(YardPerformance)
    {
        // One input stream. Allow the first complete Blender phrase and
        // follow the transition back to watch in the same moving light.
        Hold();
        const auto Ramp=[&](float A,float B){return FMath::SmoothStep(A,B,K*Dt);};
        // The Window take has a fixed view. Keep it still through
        // source frame 199, then orbit as she moves into the yard.
        Yaw=166.3f+33*Ramp(4.38,7.65)-109*Ramp(7.65,10.65)+87*Ramp(13,19.3);
        Pitch=-1.35f-6.65f*Ramp(7,10)+5*Ramp(13.5,16.5);
        Zoom=56+232*Ramp(6.4,10.6)-231*Ramp(12.6,16.5);
        if(K>=540 && K<634)
        {
            I.Dir=FVector(1,0,0); I.ForwardAxis=1;
            I.Sprint=K>=574 && K<609;
        }
    }
    if(WetReference && (!WindowShot || K<480) && Sim.SurfaceFilm<.67f)Sim.SurfaceFilm=.67f;
    YardTick(I,Dt); Atmosphere(Dt);
    if(DashReview)
    {
        UE_LOG(LogTemp,Display,TEXT("YARD_DASH_JUMP %d %d %d %d %.5f"),YardFrame,
            int(I.Burst),int(I.Jump),int(Sim.DashJump),Sim.SpringLeft);
        const auto& E=Sim.Effort;
        UE_LOG(LogTemp,Display,TEXT("YARD_EFFORT %d %d %.5f %.5f %.5f %.5f %.5f %.5f %.5f %.5f %.5f %d"),
            YardFrame,int(Sim.DashRun),Sim.DashRollTime,E.Burst,E.Legs,E.Form,E.Breath,E.Oxygen,
            E.Lactate,E.Warmth,Sim.SkinFlush,Sim.MuscleWork.Num());
        UE_LOG(LogTemp,Display,TEXT("YARD_ENDURANCE %d %.5f %.6f %.6f %.6f %.6f %d"),
            YardFrame,E.HeartRate,E.Fuel,E.CentralFatigue,E.HeatStress,E.BurstDebt,int(E.CanDash()));
        if(YardFrame%12==0)
            for(int PathId=0;PathId<Sim.MuscleWork.Num();++PathId)
                UE_LOG(LogTemp,Display,TEXT("YARD_FATIGUE %d %d %.6f"),YardFrame,PathId,Sim.MuscleWork[PathId].Local.Load);
    }
    UE_LOG(LogTemp,Display,TEXT("YARD_WATER %d %.5f %.5f %.5f %.5f %d"),
        YardFrame,Sim.SurfaceFilm,Sim.BootWater,Sim.Fabric.Upper,Sim.Fabric.Hem,int32(WetReference));
    if(YardCourse)
    {
        const auto& N=Sim.Nell;
        UE_LOG(LogTemp,Display,TEXT("YARD_COURSE %d %d %d %d %d %d %.2f %.2f %.2f"),
            YardFrame,Take,int(Sim.Traverse),int(N.Grounded),int(N.Sneak),
            Sim.Dash>0?1+int(Sim.DodgeStyle):0,N.Vel.Size2D(),N.Pos.Z,N.Vel.Z);
    }
    if(LocalFrame==72)
        UE_LOG(LogTemp,Display,TEXT("YARD_PLAN %d %d %d %.3f %.3f %d %.1f %.1f"), YardFrame,
            int(Sim.VaultPlan.Move),Sim.VaultPlan.LeftHand,Sim.VaultPlan.Drive,Sim.VaultPlan.Score,
            Sim.VaultPlan.Alternatives,Sim.VaultSample.Distance,Sim.VaultSample.NormalSpeed);
    PresentFrame(Dt,true); FrameHand();
    if(PortraitShot || Fanlight)
    {
        FMinimalViewInfo Lens;
        CalcCamera(0.f,Lens);
        const FVector Axis=Lens.Rotation.Vector();
        UE_LOG(LogTemp,Display,TEXT("YARD_PORTRAIT %d %.5f %.5f %.5f %.5f %.5f %.5f"),
            YardFrame,Lens.FOV,Lens.PostProcessSettings.DepthOfFieldFstop,
            (EyePlane[0]-Lens.Location)|Axis,(EyePlane[1]-Lens.Location)|Axis,
            Lens.PostProcessSettings.DepthOfFieldFocalDistance,Lens.PostProcessSettings.ColorGradingIntensity);
    }
    if(FParse::Param(FCommandLine::Get(),TEXT("YardProjection")) &&
        !ProjectYardHair(Path/TEXT("groom"),YardFrame,Dt))
    {
        UE_LOG(LogTemp,Error,TEXT("Invalid groom projection at %d"),YardFrame);
        FPlatformMisc::RequestExitWithStatus(false,1);
        return;
    }
    if(ListeningTake && (K==0 || K==108 || K==145 || K==170 || K==171 || K==208 || K==255))
    {
        for(const auto& Piece:Rigs[0].Parts)if(Piece.Key==TEXT("head"))
        {
            const auto Final=Piece.Mesh->GetRelativeTransform();
            for(int Slot=0;Slot<Piece.Mesh->GetNumSections();++Slot)
            {
                const auto* Section=Piece.Mesh->GetProcMeshSection(Slot);
                if(!Section || (Slot>3 && Section->ProcVertexBuffer.Num()!=1738))continue;
                TArray<FVector3f> XYZ;
                for(const auto& V:Section->ProcVertexBuffer)
                    XYZ.Emplace(Final.TransformPosition(V.Position)-Sim.Nell.Pos);
                const auto Bytes=MakeArrayView(reinterpret_cast<const uint8*>(XYZ.GetData()),int32(XYZ.Num()*sizeof(FVector3f)));
                if(!FFileHelper::SaveArrayToFile(Bytes,*(Path/FString::Printf(TEXT("face%d_%d.bin"),K,Slot))))
                    UE_LOG(LogTemp,Error,TEXT("Cannot save facial geometry %d %d"),K,Slot);
            }
        }
    }
    UE_LOG(LogTemp,Display,TEXT("YARD_VIEW %d %.4f %.4f %.4f %.4f %.4f %.4f %.5f"),YardFrame,
        Sim.Nell.Pos.X,Sim.Nell.Pos.Y,Sim.Nell.Pos.Z,Eye.X,Eye.Y,Eye.Z,CameraClearance);
    const bool Quick=FParse::Param(FCommandLine::Get(),TEXT("YardQuick"));
    if(K%6==0)
        UE_LOG(LogTemp,Display,TEXT("YARD %d %s mode %d action %d/%d/%d contact %d/%d/%d avoid %d wet %.2f links %d open %.2f"),
            YardFrame,*Sim.Nell.Pos.ToCompactString(),int(Sim.Traverse),Sim.Dash>0,Sim.Strike>0?Sim.Combo+1:0,Sim.StrikeHeavy,
            Sim.YardBlocks,Sim.YardParries,Sim.YardHits,Sim.YardAvoids,Sim.Fabric.WaterKg(),Sim.Chain,Sim.Opening);
    if(!Numerical &&
        (StudyPlate?(K%24==0 || K==145 || K==65):(!Quick || K%12==0)))
        FScreenshotRequest::RequestScreenshot(Path/FString::Printf(TEXT("take%04d.png"),YardFrame),false,false);
    ++YardFrame;
}
