// Part-local motion pass in AOrraPawn::DrawWorld. Pins below are the
// anatomical attachment points in cast.py / chorus.py, in Unreal centimetres.
// The pose follows the combat clock, including interruptions and recovery.
if (E)
{
    const bool IsArm = Part.Key.StartsWith(TEXT("arm"));
    const bool IsLeg = Part.Key.StartsWith(TEXT("leg"));
    const bool IsHead = Part.Key == TEXT("head");
    const bool IsHem = Part.Key == TEXT("skirt");
    const bool IsExtra = Part.Key == TEXT("extra");
    const bool IsRing = E->Shape == EShape::Ring;
    const bool IsRush = E->Shape == EShape::Line;
    const float Phase = Time + j * 1.731f;
    const float Quiet = Wind ? 1-FMath::SmoothStep(0.f,.57f,T)
                      : Swing || E->State==EAct::Stun ? 0.f
                      : E->State==EAct::Recover ? FMath::SmoothStep(.25f,1.f,T) : 1.f;
    const float Breath = FMath::Sin(Phase*2.3f+.38f*FMath::Sin(.93f*Phase));
    // A brief contraction and long rest, useful for a swallow or a nervous
    // head movement. Each witness drifts in and out of phase independently.
    const float Catch = Quiet*FMath::SmoothStep(.66f,.99f,
        FMath::Sin(Phase*2.04f+.66f*FMath::Sin(1.46f*Phase)));
    const float Release = FMath::SmoothStep(0.f, .52f, T);
    const float Gather = Wind ? FMath::SmoothStep(0.f, .91f, T) : Swing ? 1.f - Release : 0.f;
    const float Extend = Swing ? Release : E->State == EAct::Recover ? 1.f - FMath::SmoothStep(.04f, .87f, T) : 0.f;
    const float Limp = E->State == EAct::Stun ? 1.f - FMath::SmoothStep(.44f, 1.f, T) : 0.f;
    const float Flick = Swing ? FMath::Sin(PI * T) : 0.f;
    const float Stride = F * Beat;
    FVector Pin = Part.Pivot;
    Rot = FRotator::ZeroRotator;
    if (IsArm)
    {
        Pin = FVector(0, -F * 23, 134);
        Rot.Pitch = -Stride * 19;
    }
    if (IsLeg)
    {
        Pin = FVector(0, -F * 10, 86);
        // The support pass drives travel. Keep only action angles here.
    }
    if (IsHead)
    {
        Pin = FVector(0, 0, 146);
        Rot.Yaw = 4 * FMath::Sin(1.6f * Phase) * (1 - Gather);
        Rot.Pitch = Breath * 2 - 15 * Limp;
    }
    switch (E->Kind)
    {
    case EKind::Sweep:
        Rot = FRotator::ZeroRotator;
        if(IsArm){Pin.Z=86; Rot.Pitch=F*8*Breath-44*Gather+67*Extend;Rot.Roll=F*18*Flick;}
        if(IsHead){Pin.Z=62;Rot.Roll=12*Breath+9*Catch;Rot.Yaw=21*Gather-14*Catch;}
        if(IsLeg && F>0){Pin.Z=116;Rot.Pitch=8*Breath+13*Gather;}
        break;
    case EKind::Veil:
        Pin=Part.Pivot;
        Offset.Z+=Breath*6;
        if(IsArm){Pin.Z=134; Rot.Roll=F*(11*Breath+31*Gather-15*Extend);}
        if(IsExtra){Pin.Z=117; Rot.Pitch=15*Breath;Rot.Yaw=11*FMath::Sin(Phase*1.76f-.53f);}
        if(IsHead) Rot.Roll=5*Breath;
        break;
    case EKind::Plate:
        if(IsArm){Rot.Pitch=-5*Stride+(F>0?52:12)*Gather-13*Extend;}
        if(IsExtra)
        {
            // The photographer cranks the focus out, pauses, then trips the plate.
            const float Focus=Wind ? FMath::SmoothStep(.23f,.71f,T) : Swing ? 1-Release : 0.f;
            Offset.X+=9*Focus-5*Flick+1.6f*Catch;
            Rot.Pitch=Quiet*(2.6f*Breath-5*Catch);
        }
        if(IsHead){Pin=Part.Pivot; Rot.Roll=7+6*Gather+10*Limp;}
        break;
    case EKind::Moth:
        Pin=Part.Pivot;
        if(Part.Key.StartsWith(TEXT("wing"))){Pin=FVector(-11,-15*F,76);Rot.Roll=F*(32*FMath::Sin(Time*11)+22*Gather);}
        if(IsArm){Pin=FVector(0,-16*F,73);Rot.Pitch=9*Breath+18*Flick+5*FMath::Sin(Time*11-.8f+F*.32f);}
        break;
    case EKind::Gutter:
        Pin=Part.Pivot;
        if(IsArm){Pin=FVector(17,-24*F,82);Rot.Pitch=Stride*16+31*Gather-25*Extend;}
        // Stone vanes resist until the animal heaves its shoulders.
        if(Part.Key.StartsWith(TEXT("wing"))){Pin=FVector(-18,-24*F,85);Rot.Roll=F*(3*Catch+18*Gather-6*Flick);}
        if(IsHead){Pin=FVector(35,0,97);Rot.Pitch=18*Gather-(IsRush?9:25)*Extend-7*Catch;
            Rot.Yaw=11*Catch;Rot.Roll=-8*Catch;}
        if(Part.Key==TEXT("tail")){Pin=FVector(-50,0,51);Rot.Yaw=5*Breath+11*Beat-9*Gather;}
        break;
    case EKind::Knell:
        if(IsArm){Pin=FVector(5,-26*F,164);Rot.Pitch=-Stride*6+(F>0?54:21)*Gather-(F>0?17:29)*Extend+F*5*Catch;}
        if(IsHead){Pin=FVector(13,0,178);Rot.Roll=6*Breath+18*Extend;Rot.Pitch-=9*Catch;}
        if(IsExtra)Rot.Pitch=22*FMath::Sin(9*Phase);
        break;
    case EKind::Vesper:
        // A held left hand keeps the marionette aloft. The right cuts the beat.
        if (IsArm)
        {
            const float Cue = F > 0 ? 1.f : .62f;
            Rot.Pitch = Cue * (IsRush ? 56 : 34) * Gather - (F > 0 ? 9 : 36) * Extend
                - Stride*4 + 2*FMath::Sin(Phase*3+F) - 29*Limp;
            // A small count-in of the free hand precedes each downbeat.
            if (F<0 && Wind) Rot.Pitch += 7*FMath::Sin(T*4*PI)*(1-T);
            Rot.Yaw = F * (13 * Gather - (IsRush ? 6 : 26) * Extend);
            Rot.Roll = F * (6 * Breath + 21 * Gather - 19 * Flick);
        }
        if (IsHead)
        {
            Rot.Roll = -7 + 9 * Gather - 12 * Limp;
            Rot.Yaw = Quiet*(8*Catch-2*Breath);
            Rot.Pitch += 8 * Gather - 13 * Extend;
        }
        break;

    case EKind::Paper:
    {
        const float Copy = FMath::Clamp((E->MimicUntil - Time) / .83f, 0.f, 1.f);
        const float Arc = FMath::Sin(PI * Copy);
        const float Hop = E->Mimic == EMove::Jump ? Arc : 0.f;
        const float Slip = E->Mimic == EMove::Dodge ? Arc : 0.f;
        Offset.Z += Hop * 32 - Slip * 5;
        if (IsArm)
        {
            Rot.Roll = F * (17 + Hop * 33 + Slip * 26 - 22 * Limp);
            Rot.Pitch = -Stride*13 + (F > 0 ? (Guard ? 49 : 4) : 15*Gather+81*Extend);
            Rot.Roll += F*4*Catch;
            Rot.Yaw = F * (36 * Gather - 31 * Extend);
        }
        if (IsHead)
        {
            // The head catches on a taut string, then drops in two distinct beats.
            Rot.Roll = 6*FMath::Sin(Phase*1.4f)+17*Slip-16*Limp-11*Catch;
            Rot.Yaw += 9*Catch-5*Hop;
        }
        if (IsHem) Rot.Roll = 6 * Beat + 9 * Slip;
        if (IsLeg) Rot.Pitch += F * 23 * Hop;
        break;
    }

    case EKind::Vale:
        // The bodice stays suspended while the cage swings underneath.
        if (IsArm)
        {
            Pin = FVector(0, -F * 103, 471);
            Rot.Pitch = 5*Stride + (Guard ? 9 : 0)
                + (IsRing ? 29 : F > 0 ? 13 : -24) * Gather + 41 * Extend - 15 * Limp;
            Rot.Yaw = F * (-11 * Gather + (IsRing ? 38 : 19) * Extend);
            Rot.Roll = F * (2 * Breath + 15 * Gather - 9 * Extend);
        }
        if (IsHead)
        {
            Pin = FVector(0,0,507);
            Rot = FRotator(2*Breath-3*Extend,7*Beat,2*Beat);
        }
        if (IsHem)
        {
            Pin = FVector(0, 0, 318);
            Rot.Yaw = 5 * Beat + (IsRing ? 86 : 13) * (Extend - Gather * .5f);
            Rot.Roll = 2 * Beat + Breath;
        }
        break;

    case EKind::Widow:
    case EKind::Crawler:
    case EKind::Drowned:
    {
        const bool Glass = E->Kind == EKind::Widow;
        const bool Swim = E->Kind == EKind::Drowned;
        const float Skitter = FMath::Sin(R.Gait * (Glass ? .68f : 1.94f));
        if (Swim) Offset.Z += Breath * 5 + 23 * Extend - 11 * Gather;
        if (IsArm || IsLeg)
        {
            const float Pair = IsArm ? F : -F;
            const float Step = Pair * Skitter * Walk;
            Pin = Glass ? FVector(IsArm ? 9 : -21, -24 * F, IsArm ? 237 : 178)
                : FVector(IsArm ? 22 : -42, -23 * F, 43);
            Rot.Pitch = (Glass ? 9 : 17) * Step + (IsArm ? 14 : -7) * Extend;
            Rot.Roll = F * (3 * Breath + (IsArm ? 14 : 6) * Gather);
            Rot.Yaw = (IsArm ? 1 : -1) * F * (8 * Gather - 12 * Extend) + 5 * Step;
        }
        if (IsHead)
        {
            Pin = Glass ? FVector(7,0,255) : FVector(27,0,48);
            Rot.Roll = Glass ? 7*Breath+12*Gather : 5*Beat;
            Rot.Yaw += Glass ? 12*Catch : Swim ? 5*FMath::Sin(Phase*5+.73f) : -13*Catch;
            Rot.Pitch += Glass ? -6*Catch : Swim ? 3*Breath : 9*Catch;
            Rot.Pitch += (Glass ? 9 : 22) * Gather - (Glass ? 14 : 25) * Extend;
        }
        if (IsExtra)
        {
            Pin = FVector(-40,0,44);
            Rot.Yaw = 21 * FMath::Sin(5 * Phase) - 24 * Gather + 23 * Extend;
        }
        break;
    }
    case EKind::Hearse:
        // Two groups of pallbearers walk in diagonal pairs, bracing for impact.
        if (IsArm || IsLeg)
        {
            const float Step = F * (IsArm ? 1.f : -1.f) * FMath::Sin(R.Gait * .47f);
            Pin = FVector(IsArm ? -184 : 284,-162*F,218);
            Rot.Pitch = Walk*10*Step - 7*Gather + 9*Extend;
            Rot.Roll = F * (5 * Gather - 4 * Extend);
        }
        if (IsHead)
        {
            Pin=FVector(467,0,281);
            Rot=FRotator(-1.4f*Gather,0,3.7f*Gather*FMath::Sin(Time*22));
        }
        break;

    case EKind::Shade:
    case EKind::Choir:
    {
        const bool Wings = E->Kind == EKind::Choir;
        const float Flap = FMath::Sin(Phase * (Wings ? 8.6f : 3.4f));
        if (IsArm)
        {
            Pin = Wings ? FVector(-8,-26 * F,79) : FVector(0,-16 * F,132);
            Rot.Roll = F * (Flap * (Wings ? 18 : 9) + 21 * Gather - 18 * Extend);
            Rot.Yaw = F * (5 * Breath - 15 * Gather + (Wings ? 28 : 48) * Extend);
        }
        if (IsHead)
        {
            Pin=Wings ? FVector(0,0,119) : FVector(0,0,146);
            Rot.Pitch = Breath*4+9*Gather-14*Extend;
            Rot.Roll += Wings ? 4*Flap : 8*Catch;
        }
        if (IsExtra) Rot.Yaw = Time * 21 + 63 * Extend;
        break;
    }
    case EKind::Caller:
        if (IsArm)
        {
            Pin.Z = 153;
            Rot.Pitch = F > 0 ? -4*Beat + (IsRing?27:42)*Gather - 22*Extend + 9*Flick + 5*Catch
                               : -13*Stride - 19*Gather + 32*Extend;
            Rot.Roll = F * (13 * Gather + 4 * Breath);
        }
        if (IsHead)
        {
            Pin.Z = 162;
            Rot.Pitch += 23 * Gather - 9 * Extend;
        }
        if (IsHem) {Pin=FVector(0,0,91);Rot.Yaw=6*Beat;}
        break;

    case EKind::Mimic:
        if (IsArm)
        {
            Pin = FVector(26,-40 * F,111);
            Rot.Yaw = F * ((E->Alert ? 2 : 36) - 25 * Gather + 46 * Extend);
        }
        if (IsHead)
        {
            Pin = FVector(25,0,116);
            Rot = FRotator(13 * Gather - 14 * Extend,0,Breath * 3);
            Offset.X += Flick*12;
            if (E->Alert) Rot.Roll += 9*Catch;
            else Rot=FRotator::ZeroRotator;
        }
        break;

    case EKind::Warden:
        if (IsLeg)
        {
            Pin = FVector(0,-22 * F,119);
        }
        if (IsArm)
        {
            Pin = FVector(0,-38 * F,201);
            if (F > 0)
            {
                Rot.Pitch = (Guard ? 2 : -4) - 7 * Gather + 12 * Extend;
                Rot.Yaw = -6 * Gather + (E->Parryable ? 5 : 28) * Extend;
            }
            else Rot.Pitch = -9*Stride - 13*Gather + 38*Extend;
        }
        if (IsHead) {Pin.Z=208;Rot.Roll-=7*Catch;Rot.Yaw+=11*Catch;}
        break;

    case EKind::Penitent:
        if (IsLeg)
        {
            Pin = FVector(-7,-15 * F,193);
            const bool Burial=E->Shape==EShape::Disc;
            Rot.Pitch = F*(Burial ? 8*Gather+19*Flick : 8*Gather-10*Extend);
            Rot.Roll = F*(Burial ? 5*Flick : 3*Extend);
        }
        if (IsArm)
        {
            Pin = FVector(4,-28 * F,244);
            Rot.Pitch = F > 0 ? 6 * Breath : -14*Stride + 34*Gather - 28*Extend;
        }
        if (IsHead)
        {
            Pin = FVector(9,0,252);
            Rot.Pitch += 11 * Gather - 21 * Extend;
            Rot.Roll = Beat*7 - 11*Catch;
        }
        break;

    case EKind::Usher:
        if (IsArm)
        {
            Pin = FVector(-13,-37 * F,181);
            Rot.Pitch = -Stride*12 - Gather*16 + Extend*(E->Parryable ? 41 : 24);
            Rot.Yaw = F * (-15 * Gather + 29 * Extend);
        }
        if (IsHead)
        {
            Pin.Z = 185;
            Rot.Pitch += 21*Gather - 19*Extend - 7*Catch;
        }
        break;

    case EKind::Watch:
        if (IsArm)
        {
            if(S.Yard)
            {
                const float Phrase=E->Move==0?1.f:-1.f;
                Rot.Pitch+=(F<0?41:12)*CueLift+(F<0?79:-14)*CuePose;
                Rot.Yaw+=F*Phrase*(13*CuePose-28*CueLift);
                Rot.Roll+=F*Phrase*(6*CueLift+8*CuePose);
                Rot.Pitch-=Stride*4*(1-CuePose);
                break;
            }
            Rot.Pitch += F < 0 ? 56*Gather + 31*Extend : 14 * Gather - 15 * Extend;
            Rot.Yaw = F * (28 * Extend - 19 * Gather);
        }
        if (IsHead) Rot.Yaw += (8*Breath-9*Catch)*Quiet;
        break;
    }
    // Convert the rotation around the attachment into one around the mesh pivot.
    const FVector PinDelta = Pin - Part.Pivot;
    Offset += PinDelta - Rot.Quaternion().RotateVector(PinDelta);
}
