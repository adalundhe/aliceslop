// After OrraMotion, before converting the part pose to component space.
// The extra rotations below use the simulation clock, including its hit stop.
if (E)
{
    const EKind Kind = E->Kind;
    const bool Arm = Part.Key.StartsWith(TEXT("arm"));
    const bool Wing = Part.Key.StartsWith(TEXT("wing"));
    const bool Leg = Part.Key.StartsWith(TEXT("leg"));
    const bool Head = Part.Key == TEXT("head");
    const bool Skirt = Part.Key == TEXT("skirt");
    const bool Extra = Part.Key == TEXT("extra");
    const bool Line = E->Shape == EShape::Line;
    const bool Ring = E->Shape == EShape::Ring;
    const bool Disc = E->Shape == EShape::Disc;
    const bool Recover = E->State == EAct::Recover;
    const bool Dazed = E->State == EAct::Stun;
    const float U = FMath::Clamp(T,0.f,1.f);
    const float Seconds = U*E->Duration;
    const float PoseTime = Time + 1.731f*j;

    // The shoulders start moving just before contact. Follow-through carries
    // into recovery. The second, smaller swing dies out in real seconds.
    const float Pre = FMath::SmoothStep(.89f,1.f,U);
    const float Load = Wind ? FMath::SmoothStep(.04f,.79f,U)*(1-.32f*Pre)
                            : Swing ? .68f*(1-FMath::SmoothStep(0.f,.28f,U)) : 0.f;
    const float Drive = Wind ? .17f*Pre : Swing ? .17f+.83f*FMath::SmoothStep(0.f,.38f,U)
                             : Recover ? 1-FMath::SmoothStep(.03f,.78f,U) : 0.f;
    const float Whip = Swing ? FMath::Sin(PI*U) : 0.f;
    const float Damping = FMath::Min(1.f,Seconds/.54f);
    const float Settle = Recover ? FMath::Sin(2*PI*Damping)*(1-Damping)*(1-U) : 0.f;
    const float Buckle = Dazed ? FMath::SmoothStep(0.f,.134f,Seconds)*(1-FMath::SmoothStep(.48f,.99f,U)) : 0.f;
    const float Land = Recover ? 1-FMath::SmoothStep(0.f,.217f,Seconds)
                               : Swing ? FMath::SmoothStep(.79f,1.f,U) : 0.f;

    // A held guard halts the striking limb. A parry throws it back. A
    // successful blow continues through the target. Lesser victims of a
    // simultaneous sweep can still react using their own hit clock.
    const bool Contact = S.ImpactEnemy == j-1 && S.ImpactLeft > 0;
    const float Age = 1-FMath::Clamp(S.ImpactLeft*4.f,0.f,1.f);
    const float Pulse = Contact ? S.ImpactForce*FMath::Square(1-Age)*FMath::Cos(6.1f*Age) : 0.f;
    const float Parried = S.ImpactType == 3 ? Pulse : 0.f;
    const float Arrest = S.ImpactType == 2 ? Pulse : 0.f;
    const float Through = S.ImpactType == 5 ? Pulse : S.ImpactType == 4 ? Pulse*.58f : 0.f;
    const float Blow = Contact ? (S.ImpactType == 1 ? Pulse : 0.f)
                               : .56f*FMath::Square(FMath::Clamp(E->HitFlash/.18f,0.f,1.f));
    const float Compliance = 1.f/E->Resistance();
    const FRotator Facing(0,E->Yaw,0);
    const FVector From = Facing.UnrotateVector((N.Pos-E->Pos).GetSafeNormal2D());
    const float Back = Compliance*(Blow*float(From.X)+1.12f*Parried+.34f*Arrest-.27f*Through);
    const float SideHit = Compliance*Blow*float(From.Y);
    const float Rebound = Compliance*(Parried+.51f*Arrest-.29f*Through);
    const float Support = FMath::Cos(R.Gait);
    const float Sway = Support*Walk;

    // All parts share a single body rotation about the pelvis or chassis.
    // Only joint deltas depend on which mesh is currently being drawn.
    FVector Fulcrum(0,0,86);
    FVector Joint = Part.Pivot;
    FVector Shift(0,1.65f*Sway,-1.8f*Beat*Beat);
    float Bend = 3.2f*Load-5.7f*Drive-2.5f*Whip-2.8f*Settle-2.3f*Walk;
    float Twist = 3.7f*Beat;
    float Bank = 1.6f*Sway;
    float Flex = 0, Swivel = 0, Spread = 0;
    float Stagger = 13.f;
    float LegArc = 26.f;
    float SoleLift = 7.f;
    bool Biped = true;
    if (Arm) Joint = FVector(0,-23*F,134);
    if (Head) Joint = FVector(0,0,146);
    if (Leg) Joint = FVector(0,-10*F,86);
    if (Skirt) Joint = FVector(0,0,91);

    switch (Kind)
    {
    case EKind::Vale:
        // The hanging cage trails the bodice. The return stitch unwinds
        // in the opposite direction to the short measuring stroke.
        Biped = false;
        Fulcrum = FVector(0,0,323);
        Bend = (Line ? 2.4f : .93f)*Load - (Line ? 3.2f : 1.4f)*Drive - Settle;
        Twist = (Ring ? 14.f : Line ? 0.f : E->Width>85 ? -9.f : 6.f)*(Drive-Load);
        Bank = 1.15f*Beat + .76f*FMath::Sin(1.46f*PoseTime);
        Shift.Z = 5*Load - 6*Drive - 3*Settle;
        Stagger = 3;
        if (Head) Joint = FVector(0,0,507);
        // The long suspension cables resist sudden changes of heading.
        Twist -= R.Swerve*.18f;
        Bank += .27f*FMath::Sin(PoseTime*.68f);
        if (Arm)
        {
            Joint = FVector(0,-103*F,471);
            Swivel = F*(6*Whip+7*Settle);
            Flex = 7*Whip-4*Settle;
        }
        if (Skirt)
        {
            Joint = FVector(0,0,318);
            Swivel = (Ring ? 18.f : 5.f)*(Settle-Whip)-Twist*.47f;
            Flex = -Bend*.85f;
            Spread = -Bank*.85f;
        }
        break;
    case EKind::Widow:
    case EKind::Crawler:
    case EKind::Drowned:
    {
        // Diagonal pairs fold under the body on takeoff, splay to
        // absorb the landing and leave the head briefly hanging low.
        Biped = false;
        const bool Glass = Kind == EKind::Widow;
        const bool Fish = Kind == EKind::Drowned;
        const bool Leaping = Disc && !Fish && (!Glass || E->Parryable);
        const float Coil = Leaping ? Load+Land+.37f*Settle : .26f*Load;
        const float Scuttle = R.Gait*(Glass ? .68f : 1.94f);
        const float Ripple = FMath::Sin(Scuttle)*Walk;
        Fulcrum = FVector(0,0,Glass ? 206 : 44);
        Stagger = Glass ? 5 : 9;
        Shift.Z = (Glass ? -14 : -5)*Coil + (Glass ? 3 : 1.5f)*Ripple*Ripple;
        Bend = (Fish ? 6 : 2)*Load - (Leaping ? 5 : 3)*Drive - 3*Settle;
        Twist = Fish ? 7*FMath::Sin(5*PoseTime) : 2*Ripple;
        Bank = (Glass ? 1.2f : 3.f)*Ripple;
        if (Head)
        {
            Joint = Glass ? FVector(7,0,255) : FVector(27,0,48);
            Flex = -7*Land+5*Whip-6*Settle;
        }
        if (Arm || Leg)
        {
            Joint = Glass ? FVector(Arm ? 9 : -21,-24*F,Arm ? 237 : 178)
                          : FVector(Arm ? 22 : -42,-23*F,43);
            const float Pair = Arm ? F : -F;
            const float Lift = FMath::Max(0.f,Pair*FMath::Cos(Scuttle))*Walk;
            // The glass spider has a much longer lever from socket to claw.
            // Limit downward rotation as a claw accepts the body's load.
            if (!Fish)
            {
                const float Reach = Arm ? 1.f : -1.f;
                const float Step = Pair*Ripple;
                const float Plant = 1-FMath::SmoothStep(0.f,.46f,Lift);
                Flex = -Plant*(Glass ? 7.7f : 12.f)*Step + Reach*5*Whip;
                Spread = F*((Glass ? 4.f : 9.f)*Lift - 6*Coil - 5*Land);
                Swivel = Pair*(6*Whip-4*Settle);
            }
            else
            {
                Flex = Pair*11*FMath::Sin(5*PoseTime-.75f);
                Swivel = Pair*9*Whip;
            }
        }
        if (Extra)
        {
            Joint = FVector(-40,0,44);
            Swivel = -Twist-13*Whip+14*Settle;
        }
        break;
    }
    case EKind::Hearse:
    {
        // Brake the chassis first. The iron front recoils on its mount
        // while the two teams of bearers settle under the load.
        Biped = false;
        Fulcrum = FVector(0,0,218);
        Stagger = 1.6f;
        const float Axle = R.Gait*.47f;
        const float March = FMath::Sin(Axle)*Walk;
        Bend = (Line ? -.83f : .42f)*Load + (Line ? 1.f : -.66f)*Whip - 1.12f*Land - .65f*Settle;
        Bend += R.Compression;
        Twist = 0;
        // Outside suspension takes the load around bends. Brake before
        // the carried weight settles back across both axles.
        Bank = .79f*March + (Ring ? 1.17f : .31f)*Settle - .055f*R.Swerve*Walk;
        Shift = FVector(0,1.1f*March,1.6f*March*March-4*Load-6*Land-3*Settle);
        if (Arm || Leg)
        {
            const float Team = F*(Arm ? 1.f : -1.f);
            Joint = FVector(Arm ? -184 : 284,-162*F,218);
            Offset.Z += 6*Walk*FMath::Max(0.f,Team*FMath::Cos(Axle))-
                R.Compression*(Arm?-3.2f:4.95f);
            Flex = -.71f*float(Rot.Pitch)-Bend+1.3f*Team*Settle;
            Spread = -.67f*float(Rot.Roll)-Bank;
        }
        if (Head)
        {
            Joint = FVector(467,0,281);
            Flex = -3*Whip+4*Settle;
            Spread = 1.5f*Settle;
        }
        break;
    }
    case EKind::Vesper:
        // He stops the hand on the beat, then lets the elbow fall.
        // A parry against the double pulls his raised hand out of position.
        Bend = 1.4f*Load-(Line ? 5.f : 3.f)*Drive-1.2f*Settle;
        Twist = (Line ? 5.f : Disc ? 9.f : 14.f)*(Load-Drive);
        Bank = -2.7f*Load+1.9f*Drive;
        LegArc = 14.f;
        SoleLift = 4.f;
        if (Arm)
        {
            Flex = F>0 ? -17*Buckle+6*Settle : -12*Whip+8*Settle;
            Swivel = -Twist*.44f+F*7*Whip;
        }
        if (Head) Swivel = -Twist*.83f;
        break;
    case EKind::Paper:
        // Tension snaps the wrists ahead of the chest. The puppet then
        // overshoots the end of a copied stroke and swings back on its strings.
        Bend += 5*Load-6*Whip+7*Settle;
        Twist += (E->Width>90 ? 16.f : 9.f)*(Load-Drive-Settle);
        Bank += 6*Load-6*Settle;
        if (Arm) Flex = F*(8*Load-11*Whip+15*Settle);
        if (Skirt) Swivel = -Twist*.71f-12*Settle;
        if (Head) Spread = -8*Whip+11*Settle;
        break;
    case EKind::Warden:
        Fulcrum = FVector(0,0,119);
        LegArc = 14;
        SoleLift = 4;
        if (Arm) Joint = FVector(0,-38*F,201);
        if (Leg) Joint = FVector(0,-22*F,119);
        if (Head) Joint.Z = 208;
        Bend = -3*Walk+2*Load-(Line ? 7.f : 5.f)*Drive-3*Settle;
        Twist = (E->Parryable || Line ? 4.f : 13.f)*(Drive-Load);
        Bank = -2+1.3f*Sway;
        Shift.Z -= 2*Load+2*Land;
        if (Arm && F>0)
        {
            Flex = -5*Load+4*Whip-5*Settle-15*Rebound;
            Swivel = -3*Load+7*Settle;
        }
        break;
    case EKind::Caller:
        if (Head) Joint.Z = 162;
        if (Arm)
        {
            Joint.Z = 153;
            Flex = F>0 ? 9*Load-12*Whip+19*Settle : 6*Whip;
        }
        if (Skirt) Swivel = -4*Beat+7*Settle;
        Bank += 3*Load-5*Drive;
        Twist += (Ring ? 10.f : 5.f)*(Load-Drive);
        break;
    case EKind::Penitent:
        Fulcrum = FVector(-7,0,193);
        LegArc = 13;
        SoleLift = 13;
        if (Arm) Joint = FVector(4,-28*F,244);
        if (Head) Joint = FVector(9,0,252);
        if (Leg) Joint = FVector(-7,-15*F,193);
        Bank = 4*Sway+3*Whip-3*Settle;
        Bend += 4*Load-5*Whip-7*Land;
        Shift.Z -= 4*Land;
        if (Head) Flex = -6*Land+7*Settle;
        break;
    case EKind::Watch:
        Twist += (Disc ? 4.f : Line ? 7.f : 13.f)*(Drive-Load);
        if (Arm && F<0) Flex = 8*Load-12*Whip+8*Settle;
        break;
    case EKind::Usher:
        if (Arm) Joint = FVector(-13,-37*F,181);
        if (Head) Joint.Z = 185;
        Bend -= 4*Walk+(Line ? 6 : 2)*Drive;
        Twist += (Line ? 2 : 11)*(Load-Drive);
        if (Arm) Swivel = F*(7*Whip+6*Settle);
        break;
    case EKind::Plate:
        Bend = -2*Walk-4*Load+6*Whip-6*Settle;
        if (Head) Joint = Part.Pivot;
        if (Extra) Flex = 5*Whip-7*Settle;
        if (Arm) Flex = 4*Load-7*Whip;
        break;
    case EKind::Mimic:
        Biped = false;
        Fulcrum = FVector(0,0,4);
        Shift = FVector(0,0,1.7f*Walk);
        Bank = 2*Sway;
        Bend = 4*Load-7*Drive-5*Settle;
        Twist = 0;
        Stagger = 4;
        if (Head) Joint = FVector(25,0,116);
        if (Arm)
        {
            Joint = FVector(26,-40*F,111);
            Swivel = F*(12*Whip-14*Settle);
        }
        break;
    case EKind::Gutter:
        Biped = false;
        Fulcrum = FVector(-34,0,24);
        Bend = 3*Load-(Line ? 2 : 4)*Drive-2*Settle;
        Bank = 2*Sway;
        Shift.Z = 2*Beat*Beat;
        Stagger = 4;
        if (Head) Joint = FVector(35,0,97);
        if (Arm) Joint = FVector(17,-24*F,82);
        if (Wing) Joint = FVector(-18,-24*F,85);
        if (Part.Key==TEXT("tail"))
        {
            Joint = FVector(-50,0,51);
            Swivel = -12*Beat+15*Settle;
        }
        break;
    case EKind::Knell:
        Biped = false;
        Fulcrum = FVector(0,0,111);
        Bend = -4*Walk+5*Load-5*Drive+4*Settle;
        Bank = -2*Beat;
        Shift.Z += 4+2*FMath::Sin(2.7f*PoseTime);
        if (Head) Joint = FVector(13,0,178);
        if (Arm)
        {
            Joint = FVector(5,-26*F,164);
            Flex = F*(6*Whip+11*Settle);
        }
        break;
    case EKind::Sweep:
        Biped = false;
        // The tied ankle remains at the end of the cable as the rest
        // pendulums around it. The grounded sweep pivots at the waist.
        Fulcrum = FVector(0,0,122+100*FMath::SmoothStep(24.f,162.f,float(E->Pos.Z-Floor)));
        Bend = 7*Load-12*Whip+7*Settle;
        Bank = 5*FMath::Sin(3*PoseTime);
        Shift.Z = -9*Land;
        if (Head) Joint.Z = 62;
        if (Arm) Joint.Z = 86;
        break;
    case EKind::Veil:
        Biped = false;
        Fulcrum = FVector(0,0,87);
        Bend = -6*Load+8*Whip-10*Settle;
        Twist = 6*FMath::Sin(PoseTime*1.5f)+11*Drive;
        Shift.Z = -8*Load+9*Whip;
        Joint = Part.Pivot;
        if (Arm) Joint.Z = 134;
        if (Extra) Flex = 9*Whip-7*Settle;
        break;
    case EKind::Shade:
    case EKind::Moth:
    case EKind::Choir:
    {
        Biped = false;
        const bool Moth = Kind==EKind::Moth;
        const bool Choir = Kind==EKind::Choir;
        const float Flight = Moth ? Time*11 : PoseTime*(Choir ? 8.6f : 3.4f);
        Fulcrum = FVector(0,0,Moth ? 76 : Choir ? 79 : 117);
        Bend = (Choir ? 4.f : 9.f)*Load-(Line ? 12 : 5)*Drive-4*Settle;
        Bank = 3*Beat + (Moth ? 4 : 2)*FMath::Sin(PoseTime*2.7f);
        Shift.Z = (Moth ? -5 : Choir ? -3 : -12)*FMath::Cos(Flight)-6*Load+6*Whip;
        if (Arm) Joint = Moth ? FVector(0,-16*F,73)
                       : Choir ? FVector(-8,-26*F,79) : FVector(0,-16*F,132);
        if (Wing) Joint = FVector(-11,-15*F,76);
        if (Head && Choir) Joint=FVector(0,0,119);
        if (Head && Moth) Joint=Part.Pivot;
        if (Wing || Arm) Spread = F*(5*FMath::Cos(Flight)+10*Settle);
        break;
    }
    }

    // Perpendicular flanks and backward steps use the actual approach vector,
    // so a guard moving sideways doesn't continue to march straight ahead.
    const bool Walking = Time-E->LastWalk <= 1.8f*E->TravelStep && !E->Approach.IsNearlyZero();
    const FVector Path = Walking ? Facing.UnrotateVector(E->Approach.GetSafeNormal2D()) : FVector(1,0,0);
    // A witness may glance toward its last clue even after losing sight.
    // Never track Nell through a wall. Commit to the telegraphed line
    // once the swing has started.
    const float Free = Dazed || Swing ? 0.f : Wind ? 1-FMath::SmoothStep(.12f,.64f,U)
                     : Recover ? FMath::SmoothStep(.31f,.96f,U) : 1.f;
    if (Head && Free>0 && (E->Alert || E->Suspicion>.09f) &&
        Kind!=EKind::Hearse && Kind!=EKind::Vale && Kind!=EKind::Choir)
    {
        const FVector Clue=Facing.UnrotateVector(E->Seen-E->Pos);
        if (Clue.SizeSquared2D()>144.)
        {
            const float Attention=Kind==EKind::Vesper ? .89f : Kind==EKind::Plate ? .79f
                               : Kind==EKind::Warden ? .31f : .62f;
            const FRotator Direction=Clue.Rotation();
            const float Glance=FMath::Clamp(float(Direction.Yaw),-34.f,34.f);
            const float Lift=FMath::Clamp(float(Direction.Pitch),-16.f,13.f);
            Swivel += Attention*Free*Glance;
            Flex += Attention*Free*Lift;
        }
    }
    if (Biped)
    {
        const float TurnIn=R.Swerve*Free;
        // The pelvis follows planted feet, shoulders lead into the turn.
        Twist += .34f*TurnIn;
        Bank += .18f*TurnIn*Walk;
        if (Arm) Swivel -= .58f*TurnIn;
        if (Head) Swivel += .26f*TurnIn;
        // Short inhalation, slow exhalation. Vesper barely breathes.
        const float Chest=FMath::Sin(PoseTime*1.91f+.35f*FMath::Sin(PoseTime*1.71f));
        const float Rise=Kind==EKind::Paper?0.f:Free*(Kind==EKind::Vesper ? .24f : Kind==EKind::Usher ? 1.2f : .61f)*Chest;
        Bend += Rise;
        if (Arm) Spread += F*Rise;
        if (Head) Flex -= Rise;
    }
    Bend += 11*Back-Stagger*Buckle;
    Bank -= 10*SideHit;
    Bank += float(Path.Y)*Walk*(Biped ? 3 : 1);
    Twist += 8*SideHit;
    Shift.Z -= Biped ? 3*Buckle+1.8f*FMath::Abs(Back) : 0.f;
    if (Head)
    {
        Flex += 9*Back-4*Buckle;
        Swivel -= 12*SideHit;
        Spread -= 7*SideHit;
    }
    if (Arm || Wing)
    {
        Flex += 7*Back-6*Buckle;
        Spread += F*(11*Rebound+4*Back);
        Swivel -= F*8*Rebound;
    }

    // Advance the thigh on the same half-step as the flex rig's knee
    // fold. Rotate back under the body to accept weight on the other foot.
    float Clearance=0;
    const float SwingFoot=FMath::Max(0.f,F*Support);
    if (Leg && Biped)
    {
        const float Pace=FMath::Min(1.f,1.48f*Walk)*(1-.68f*Buckle);
        const float Arc=F*FMath::Sin(R.Gait)*Pace*LegArc;
        Flex += Arc*float(Path.X) - .94f*Bend;
        if (Part.Flex) Flex += 11*SwingFoot*Walk;
        Spread += Arc*.52f*float(Path.Y)-.9f*Bank;
        Swivel -= Twist*.83f;
        Clearance=SwingFoot*SwingFoot*Pace*SoleLift;
    }

    // Compose the secondary rotation at the already-posed attachment point.
    // Transform every socket by the same torso motion, preserving connections.
    const FQuat Original = Rot.Quaternion();
    const FVector Socket = Offset+Part.Pivot+Original.RotateVector(Joint-Part.Pivot);
    const FQuat Torso = FRotator(Bend,Twist,Bank).Quaternion();
    const FQuat Posed = Torso*FRotator(Flex,Swivel,Spread).Quaternion()*Original;
    FVector Origin = Fulcrum + Shift + Torso.RotateVector(Socket-Fulcrum) - Posed.RotateVector(Joint);
    if (Leg && Biped)
    {
        const bool Stilt = Kind==EKind::Penitent;
        const bool Shield = Kind==EKind::Warden;
        const float Track = Stilt ? 31.f : Shield ? 22.f : 10.f;
        const FVector Heel(Stilt ? 4 : Shield ? -12 : -7,-F*Track,0);
        const FVector Toe(Shield || Stilt ? 35 : 21,-F*Track,Shield ? 0 : 2);
        // Predict the sole using the angles in OrraJointMotion. The
        // flex pass itself remains the sole writer of knee and ankle pose.
        FVector Rear=Heel, FrontToe=Toe;
        if (Part.Flex)
        {
            const float Fold=Walk*SwingFoot;
            const FQuat Knee=FRotator(-Fold*23-(Dazed?7.f:1.f),0,0).Quaternion();
            const FQuat Ankle=FRotator(Fold*12+F*Beat*13,0,0).Quaternion();
            const FVector A=Part.Flex->Joint, B=Part.Flex->Tip;
            auto SolePoint=[&](const FVector& P)
            {
                return A+Knee.RotateVector(B-A+Ankle.RotateVector(P-B));
            };
            Rear=SolePoint(Heel);
            FrontToe=SolePoint(Toe);
        }
        const double Sole=Origin.Z+FMath::Min(Posed.RotateVector(Rear).Z,Posed.RotateVector(FrontToe).Z);
        // Retain the copied jump. A rigid shin only permits a small correction
        // at the hip before the joint would separate from the costume.
        if (Kind==EKind::Paper && E->Mimic==EMove::Jump)
            Clearance += 32*FMath::Sin(PI*FMath::Clamp((E->MimicUntil-Time)/.83f,0.f,1.f));
        Origin.Z += FMath::Clamp(Clearance-Sole,-4.5,5.5);
    }

    // DrawWorld still applies its generic lean and bob outside this pass.
    // Replace just those two contributions, retaining simulation motion.
    Origin.Z += E->Pos.Z-Pos.Z;
    const FQuat Unlean = FRotator(-Lean,0,0).Quaternion();
    const FQuat FinalPose = Unlean*Posed;
    Offset = Unlean.RotateVector(Origin)-Part.Pivot+FinalPose.RotateVector(Part.Pivot);
    Rot = FinalPose.Rotator();
}
