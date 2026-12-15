// Low, persistent floor effects, separate from the material shed by a hit.
// A contact can push loose flakes around again long after their first bounce.
{
    using EChip = FOrraDebris::EKind;
    auto& Chips = Debris.Pieces;
    if (Time < Debris.PreviousTime || S.Deaths != Debris.Deaths)
    {
        Debris = FOrraDebris{};
        Debris.Deaths = S.Deaths;
        Debris.LastStep = S.StepTime;
        Debris.LastImpact = S.ImpactId;
        Debris.LastClink = Time + .7f;
    }
    const float Elapsed = Debris.PreviousTime < 0 ? 0.f :
        FMath::Clamp(Time - Debris.PreviousTime, 0.f, .10f);
    const FVector Vertical = FVector::UpVector;
    auto Range = [&](float A, float B){ return Debris.Scatter.FRandRange(A, B); };
    auto Scuff = [&](FVector Where, FVector Direction, float Weight, bool Blow)
    {
        if (FVector::DistSquared(Where, Eye) > 1550.*1550.) return;
        const float Level = S.Ground(Where, 12);
        if (Level < -685 || Where.Z - Level > 68 || (S.Water(Where) && Level < -81)) return;
        Where.Z = Level + 2;
        const bool Wet = S.Wet(Where);
        const bool Garden = Where.X >= 1520 && Where.X <= 6420 && Where.Y < -2800;
        const bool Stage = Where.X >= 8650;
        const int32 Amount = Blow ? 4 + FMath::RoundToInt(Weight * 8) : Weight > .36f ? 3 : 1;
        const float Radius = Blow ? 51 + 34 * Weight : 25;
        int32 Moved = 0;
        for (auto& Loose : Chips)
        {
            if (Loose.Support == INDEX_NONE ||
                FVector::DistSquared(Loose.P, Where) > Radius * Radius) continue;
            Loose.Support = INDEX_NONE;
            Loose.Wet = S.Wet(Loose.P);
            Loose.V = ((Loose.P - Where).GetSafeNormal2D() + Direction) * (47 + Weight * 118)
                + Vertical * Range(33, 83) * (Weight + .29f);
            Loose.Spin = Range(-390, 390);
            Loose.P.Z += 1;
            Loose.Life = FMath::Max(Loose.Life, Loose.Age + 1.7f);
            if (++Moved == Amount) break;
        }
        const int32 Dust = Blow ? 3 : 1;
        for (int32 I = Moved; I < Amount + Dust; ++I)
        {
            // Cull the piece nearest its natural expiry at the hard cap.
            if (Chips.Num() >= 88)
            {
                int32 Old = 0;
                for (int32 K = 1; K < Chips.Num(); ++K)
                    if (Chips[K].Life - Chips[K].Age < Chips[Old].Life - Chips[Old].Age) Old = K;
                Chips.RemoveAtSwap(Old, 1, EAllowShrinking::No);
            }
            const FVector ScatterDir = Forward(Range(-180, 180));
            const FVector Start = Where + ScatterDir * Range(2, Blow ? 22 : 8);
            const float FloorZ = S.Ground(Start, 12);
            if (FMath::Abs(Level - FloorZ) > 15) continue;
            const FVector Birth(Start.X, Start.Y, FloorZ + Range(1.9f, 4.2f));
            if (S.Walls.ContainsByPredicate([&](const FOrraWall& Wall){
                return S.On(Wall.Gate) && Wall.Bounds.IsInside(Birth);
            })) continue;
            auto& Chip = Chips.AddDefaulted_GetRef();
            Chip.P = Birth;
            Chip.Wet = Wet;
            const FVector Launch = Direction * Range(.53f, .98f) + ScatterDir * Range(.49f, 1.14f);
            if (I >= Amount)
            {
                Chip.Kind = EChip::Mist;
                Chip.V = Launch * (19 + Weight * 37) + Vertical * Range(17, 37);
                Chip.Length = Range(8, 15) * (.52f + Weight);
                Chip.Life = Range(.25f, .47f) * (Wet ? .65f : 1.f);
                Chip.Dye = Wet ? FLinearColor(.36f, .49f, .62f) :
                    Stage ? FLinearColor(.45f, .26f, .11f) : FLinearColor(.32f, .265f, .193f);
                Chip.Dye.A = (.045f + Weight * .081f) * (Wet ? .68f : 1.f);
                continue;
            }
            Chip.Kind = Garden && I % 3 != 2 ? EChip::Leaf :
                Stage && I % 4 != 3 ? EChip::Gilt : EChip::Slate;
            const bool Leaf = Chip.Kind == EChip::Leaf;
            const bool Timber = Chip.Kind == EChip::Gilt;
            Chip.Length = Range(.97f, 2.9f) * (.72f + Weight * .58f) * (Leaf ? 2.42f : Timber ? 1.91f : 1.f);
            Chip.Width = Chip.Length * Range(.36f, .71f) * (Timber ? .33f : 1.f);
            Chip.Dye = Leaf ? (I % 2 ? FLinearColor(.28f,.128f,.027f) : FLinearColor(.092f,.184f,.061f)) :
                Timber ? FLinearColor(.47f,.209f,.052f) : FLinearColor(.219f,.25f,.285f);
            Chip.Dye *= Range(.49f, 1.18f) * (Wet ? .64f : 1.f);
            Chip.Dye.A = 0;
            Chip.Heading = Range(-180,180);
            Chip.Spin = Range(230,735) * (I % 2 ? -1 : 1);
            Chip.Life = Range(4.5f, 9.4f) * (Wet ? .71f : 1.f);
            Chip.V = Launch * (49 + Weight * 162) + Vertical * (49 + Weight * Range(64, 225));
            if (Wet) Chip.V *= .79;
        }
    };

    // Sample edge-triggered fields once. Multiple draws during hit stop and
    // the audio pass observing the same contact must not replay a spray.
    const bool NewHit = S.ImpactId != Debris.LastImpact && S.ImpactLeft > 0;
    const bool AtFeet = NewHit && S.ImpactType != 1;
    if (NewHit && S.Enemies.IsValidIndex(S.ImpactEnemy))
    {
        const auto& Other = S.Enemies[S.ImpactEnemy];
        const FVector Away = (Other.Pos - N.Pos).GetSafeNormal2D();
        if (!AtFeet) Scuff(Other.Pos, Away, S.ImpactForce, true);
        else if (!N.Swimming && N.Grounded)
            Scuff(N.Pos, S.ImpactType == 3 ? Away : -Away, S.ImpactForce * .78f, true);
    }
    // The arcade emits its dust and marks from the final posed boot pads.
    if (!Fanlight && !AtFeet && N.HP > 0 && !N.Swimming && (N.Grounded || S.Landing > 0))
    {
        const FVector Back = -N.Vel.GetSafeNormal2D();
        if (S.Landing > Debris.LastLanding && S.LandingSpeed > 134)
            Scuff(N.Pos, Back * .37, FMath::Clamp(S.LandingSpeed / 900.f, .24f, 1.f), true);
        else if (S.Dash > Debris.LastDash)
            Scuff(N.Pos, -S.SlipDir, .55f, true);
        else if (S.StepTime > Debris.LastStep && S.Landing < .13f && S.Dash <= 0 && !N.Sneak)
        {
            const float Drive = FMath::Clamp(float(N.Vel.Size2D()) / 685.f, 0.f, 1.f);
            const float Side = FMath::Cos(S.Gait) > 0 ? -10.f : 10.f;
            if (Drive > .27f)
                Scuff(N.Pos + Forward(N.Yaw + 90) * Side, Back, .13f + .31f * Drive, false);
        }
    }
    for (const auto& Event : S.Events)
    {
        if (Event.End <= Debris.LastClink || Event.Text != TEXT("CLINK")) continue;
        Debris.LastClink = Event.End;
        Scuff(Event.Pos, FVector::ZeroVector, .29f, false);
    }
    Debris.PreviousTime = Time;
    Debris.LastImpact = S.ImpactId;
    Debris.LastLanding = S.Landing;
    Debris.LastDash = S.Dash;
    Debris.LastStep = S.StepTime;

    for (int32 I = Chips.Num()-1; I >= 0; --I)
    {
        auto& Chip = Chips[I];
        Chip.Age += Elapsed;
        if (Chip.Age >= Chip.Life || Chip.P.Z < -720 ||
            FVector::DistSquared(Chip.P, Eye) > 2100.*2100. ||
            (Chip.P.Z < -81 && S.Water(Chip.P)))
        {
            Chips.RemoveAtSwap(I, 1, EAllowShrinking::No);
            continue;
        }
        if (Chip.Kind == EChip::Mist)
        {
            Chip.P += Chip.V * Elapsed;
            const float U = Chip.Age / Chip.Life;
            FLinearColor Tint = Chip.Dye;
            Tint.A *= FMath::Square(1 - U);
            if (Tint.A > .002f) Mist.Puff(Chip.P, Eye, Chip.Length * (.45f + 1.38f * U), Tint);
            continue;
        }
        const bool Leaf = Chip.Kind == EChip::Leaf;
        const bool Timber = Chip.Kind == EChip::Gilt;
        if (Chip.Support != INDEX_NONE && (!S.Decks.IsValidIndex(Chip.Support) || !S.On(S.Decks[Chip.Support].Gate)))
            Chip.Support = INDEX_NONE;
        // Sleeping pieces do no collision work until a shoe dislodges them
        // or their section of the street disappears beneath the Pall.
        float Left = Chip.Age <= Elapsed ? 0.f : Elapsed;
        while (Left > 0 && Chip.Support == INDEX_NONE)
        {
            const float H = FMath::Min(Left, 1.f/60.f);
            Left -= H;
            Chip.V.Z -= 981 * H;
            Chip.V *= FMath::Exp(-H * (Leaf ? 4.8f : Timber ? 1.65f : .54f));
            if (Leaf) Chip.V.Y += H * 134 * FMath::Sin(14 * Chip.Age + Chip.Width);
            const FVector From = Chip.P;
            Chip.P += Chip.V * H;
            Chip.Heading += H * Chip.Spin;
            Chip.Tilt += H * Chip.Spin * .73f;
            for (const auto& Wall : S.Walls)
            {
                if (!S.On(Wall.Gate) || !Wall.Bounds.IsInside(Chip.P)) continue;
                if (From.X <= Wall.Bounds.Min.X || From.X >= Wall.Bounds.Max.X) Chip.V.X *= -.42;
                else if (From.Y <= Wall.Bounds.Min.Y || From.Y >= Wall.Bounds.Max.Y) Chip.V.Y *= -.42;
                else Chip.V.Z *= -.32;
                Chip.P = From;
                break;
            }
            double Height = -5000;
            int32 Support = INDEX_NONE;
            for (int32 K = 0; K < S.Decks.Num(); ++K)
            {
                const auto& Deck = S.Decks[K];
                const FVector Delta = Chip.P - Deck.Center;
                if (FMath::Abs(Delta.X) > Deck.Size.X * .5 || FMath::Abs(Delta.Y) > Deck.Size.Y * .5 ||
                    !S.On(Deck.Gate)) continue;
                const double Surface = Deck.Center.Z + Delta.X * Deck.Slope + Delta.Y * Deck.CrossSlope;
                if (Surface > Height && Surface <= From.Z + 3.5)
                {
                    Height = Surface;
                    Support = K;
                }
            }
            if (Support == INDEX_NONE || Chip.P.Z > Height + .83) continue;
            const auto& FloorDeck = S.Decks[Support];
            Chip.Normal = FVector(-FloorDeck.Slope, -FloorDeck.CrossSlope, 1).GetSafeNormal();
            Chip.P.Z = Height + .84;
            const double Down = FMath::Max(0., -(Chip.V | Chip.Normal));
            Chip.V += Chip.Normal * Down;
            Chip.V *= FMath::Exp(-H * (Chip.Wet ? 9. : 14.));
            if (Down > 43)
            {
                const double Bounce = Leaf ? .12 : Timber ? .31 : .42;
                Chip.V += Chip.Normal * (Down * Bounce * (Chip.Wet ? .61 : 1.));
                Chip.Spin *= -.62f;
            }
            else
            {
                Chip.Tilt = 0;
                Chip.Spin *= .79f;
                if (Chip.V.SizeSquared() < 24.*24.)
                {
                    Chip.Support = Support;
                    Chip.V = FVector::ZeroVector;
                }
            }
        }

        // Two planes meet at the central vein of a curled leaf, the gilt
        // edge of a splinter or a fractured ridge in a piece of blue slate.
        const float Size = FMath::SmoothStep(0.f, .68f, Chip.Life - Chip.Age);
        const FVector Up = Chip.Support == INDEX_NONE ? Vertical : Chip.Normal;
        const FVector Axis = FVector::VectorPlaneProject(Forward(Chip.Heading), Up).GetSafeNormal();
        const FVector Along = Axis * (Size * Chip.Length);
        const FQuat Tumble(Axis, FMath::DegreesToRadians(Chip.Tilt));
        const FVector Across = Tumble.RotateVector(Up ^ Axis) * (Size * Chip.Width);
        const FVector Fold = Tumble.RotateVector(Up) * (Size * Chip.Width * (Leaf ? .27 : .19));
        const FVector A = Chip.P - Along + Fold;
        const FVector B = Chip.P + Along + Fold;
        for (int32 Side : {-1,1})
        {
            const FVector Edge = Across * Side;
            const FVector C = Chip.P - Along * .46 + Edge;
            const FVector D = Chip.P + Along * .35 + Edge * (Timber ? .56 : .84);
            const FLinearColor Dye = Chip.Dye * (Side > 0 ? 1.f : Timber ? .43f : .68f);
            G.Face(A, C, D, B, Dye);
            G.Face(B, D, C, A, Dye);
        }
        if (Leaf || Timber) G.Line(A, B, .13f * Size, Chip.Dye * 1.61f);
    }
}
