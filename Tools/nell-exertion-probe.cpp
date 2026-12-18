// Adapted from the supplied numeric review. The sustained pace is forced, so it can exceed available capacity.
#include "OrraExertion.h"
#include <cstdio>
#include <vector>
#include <initializer_list>
using namespace Orra;

static const float H = 1.f/120.f;

static void Run(FExertion& E, float Seconds, float Speed, bool Grounded, bool AllOut,
                float Work, float Core, float Align = 1.f)
{
    const int N = int(Seconds*120.f + .5f);
    for (int I = 0; I < N; ++I) E.Step(H, Speed, Grounded, AllOut, Work, Core, Align);
}

static void Row(const char* Label, const FExertion& E)
{
    std::printf("%-34s Burst %.3f Legs %.3f Form %.3f O2 %.3f Lac %.3f Warm %.3f Breath %.3f Heavy %.3f Imb %.3f Jump %.3f Vault %.3f  HR %.1f Fuel %.3f Central %.3f Heat %.3f Sprint %.3f Debt %.3f\n",
        Label, E.Burst, E.Legs, E.Form, E.Oxygen, E.Lactate, E.Warmth, E.Breath, E.Heavy(), E.Imbalance(),
        E.JumpScale(), E.VaultScale(), E.HeartRate, E.Fuel, E.CentralFatigue, E.HeatStress, E.SprintScale(), E.BurstDebt);
}

int main()
{
    std::puts("A recovery value of -1 means the threshold was not reached during observation.");
    // 1. Does anything keep accumulating? Sustained sprint for 30 s, 2 min, 10 min, 60 min.
    std::puts("== 1. Sustained run at 540 cm/s (work .52, core .25): duration sweep ==");
    for (float T : {10.f, 30.f, 60.f, 120.f, 600.f, 3600.f})
    {
        FExertion E; Run(E, T, 540, true, false, .52f, .25f);
        char L[64]; std::snprintf(L, sizeof L, "run %.0f s", T); Row(L, E);
    }

    // 2. Recovery after 60 s vs 3600 s of the same run: time until each channel < 5% / breath < .05
    std::puts("\n== 2. Recovery time to near-baseline after 60 s vs 3600 s of that run ==");
    for (float T : {60.f, 3600.f})
    {
        FExertion E; Run(E, T, 540, true, false, .52f, .25f);
        float tLegs=-1, tBreath=-1, tLac=-1, tO2=-1;
        for (int I = 0; I < 120*7200; ++I)
        {
            E.Step(H, 0, true, false, 0, 0, 1);
            const float t = (I+1)*H;
            if (tLegs<0 && E.Legs<.05f) tLegs=t;
            if (tBreath<0 && E.Breath<.05f) tBreath=t;
            if (tLac<0 && E.Lactate<.05f) tLac=t;
            if (tO2<0 && E.Oxygen<.05f) tO2=t;
        }
        std::printf("after %5.0f s run: Legs<.05 at %.1f s, Breath<.05 at %.1f s, Lactate<.05 at %.1f s, O2<.05 at %.1f s\n",
            T, tLegs, tBreath, tLac, tO2);
    }

    // 3. All-out (AllOut=true) hold: what limits it?
    std::puts("\n== 3. AllOut drive at 620 cm/s (work .8, core .4) ==");
    for (float T : {5.f, 15.f, 60.f, 600.f})
    {
        FExertion E; Run(E, T, 620, true, true, .8f, .4f);
        char L[64]; std::snprintf(L, sizeof L, "all-out %.0f s", T); Row(L, E);
    }

    // 4. Demand vs steady-state table (grounded, aligned), to locate thresholds.
    std::puts("\n== 4. Steady state after 20 min at fixed speed (work/core guessed proportional) ==");
    for (float S : {0.f, 118.f, 200.f, 300.f, 400.f, 540.f})
    {
        const float W = .52f*S/540.f, C = .25f*S/540.f;
        FExertion E; Run(E, 1200, S, true, false, W, C);
        char L[64]; std::snprintf(L, sizeof L, "speed %.0f", S); Row(L, E);
    }

    // 5. Burst recharge while moving at various speeds after emptying it.
    std::puts("\n== 5. Seconds to refill Burst 0 -> 1 while travelling ==");
    for (float S : {0.f, 118.f, 210.f, 300.f, 400.f, 480.f, 540.f})
    {
        FExertion E; for (int I=0;I<4;++I) E.Dash();
        const float W = .52f*S/540.f, C = .25f*S/540.f;
        float t=-1;
        for (int I = 0; I < 120*600; ++I)
        {
            E.Step(H, S, true, false, W, C, 1);
            if (E.Burst >= 1.f) { t=(I+1)*H; break; }
        }
        std::printf("speed %3.0f: %s%.2f s\n", S, t<0?">":"", t<0?600.f:t);
    }

    // 6. Repeated-sprint style protocol: dash every 1.5 s for 12 reps, travelling at 300 between.
    std::puts("\n== 6. Dash attempt every 1.5 s while travelling at 300 cm/s ==");
    {
        FExertion E;
        for (int R = 0; R < 12; ++R)
        {
            const bool Paid = E.Dash();
            std::printf("rep %2d %s  Burst %.3f Legs %.3f Form %.3f Breath %.3f Lac %.3f\n", R+1, Paid?"paid  ":"denied", E.Burst, E.Legs, E.Form, E.Breath, E.Lactate);
            Run(E, 1.5f, 300, true, false, .3f, .15f);
        }
    }

    // 7. Local fatigue: steady state, time constant, vs activation level (isometric, force=activation).
    std::puts("\n== 7. FLocalFatigue isometric hold: Load at 5/15/60/300/1800 s, by activation (fast share .46) ==");
    {
        FExertion Rest;
        for (float A : {.05f,.10f,.15f,.20f,.30f,.50f,.70f,.90f,1.f})
        {
            FLocalFatigue L; float Out[5]; const float Marks[5]={5,15,60,300,1800}; int M=0;
            for (int I = 1; I <= 120*1800; ++I)
            {
                L.Step(H, A, A, 0, .46f, Rest);
                if (M<5 && I==int(Marks[M]*120)) Out[M++]=L.Load;
            }
            std::printf("act %.2f: %.3f %.3f %.3f %.3f %.3f   (Fast %.3f Slow %.3f at 30 min)\n", A, Out[0],Out[1],Out[2],Out[3],Out[4], L.Fast, L.Slow);
        }
    }

    // 8. Local recovery from saturated state at rest: time to half and to 5%.
    std::puts("\n== 8. Local recovery after 60 s at activation 1.0 (isometric) ==");
    for (float Share : {.26f, .46f, .57f})
    {
        FExertion Rest; FLocalFatigue L;
        for (int I=0;I<120*60;++I) L.Step(H,1,1,0,Share,Rest);
        const float Start=L.Load; float tHalf=-1,t5=-1;
        for (int I=0;I<120*600;++I)
        {
            L.Step(H,0,0,0,Share,Rest);
            const float t=(I+1)*H;
            if (tHalf<0 && L.Load<.5f*Start) tHalf=t;
            if (t5<0 && L.Load<.05f) t5=t;
        }
        std::printf("fast share %.2f: peak %.3f, half at %.1f s, <.05 at %.1f s\n", Share, Start, tHalf, t5);
    }

    // 9. Intermittent duty cycle: 6 s on at .5 / 4 s off, does it ratchet?
    std::puts("\n== 9. Intermittent 6 s on (act .5) / 4 s off: Load at end of on-phase per minute ==");
    {
        FExertion Rest; FLocalFatigue L;
        for (int Cycle=0; Cycle<180; ++Cycle)
        {
            for (int I=0;I<120*6;++I) L.Step(H,.5f,.5f,0,.46f,Rest);
            if (Cycle==0 || Cycle==5 || Cycle==11 || Cycle==59 || Cycle==179)
                std::printf("cycle %3d (t=%4d s): Load %.3f\n", Cycle+1, Cycle*10+6, L.Load);
            for (int I=0;I<120*4;++I) L.Step(H,0,0,0,.46f,Rest);
        }
    }

    // 10. Eccentric vs concentric vs isometric at equal activation/force.
    std::puts("\n== 10. 30 s at activation .6, force .6: lengthening vs isometric vs shortening (rate +-2 Lo/s) ==");
    {
        FExertion Rest;
        for (float Rate : {2.f, 0.f, -2.f})
        {
            FLocalFatigue L; for (int I=0;I<120*30;++I) L.Step(H,.6f,.6f,Rate,.46f,Rest);
            std::printf("rate %+.1f: Fast %.3f Slow %.3f Load %.3f\n", Rate, L.Fast, L.Slow, L.Load);
        }
    }

    // 11. Thermal: time for Warmth to settle at rest, and to rewarm under work.
    std::puts("\n== 11. Thermal clock ==");
    {
        FExertion E; float t=-1;
        for (int I=0;I<120*600;++I){ E.Exposure(H,0,18); E.Step(H,0,true,false,0,0,1); if(t<0 && E.Warmth<.662f+.01f) t=(I+1)*H; }
        std::printf("dry 18 C rest: Warmth .80 -> within .01 of .662 at %.1f s (final %.3f, Cold %.3f)\n", t, E.Warmth, E.Cold());
        FExertion C; for (int I=0;I<120*120;++I){ C.Exposure(H,1,-5); C.Step(H,0,true,false,0,0,1);}
        std::printf("wet -5 C rest 120 s: Warmth %.3f Cold %.3f\n", C.Warmth, C.Cold());
        t=-1; for (int I=0;I<120*600;++I){ C.Exposure(H,1,-5); C.Step(H,400,true,false,.4f,.2f,1); if(t<0 && C.Cold()<.05f) t=(I+1)*H; }
        std::printf("then jog 400 in the same weather: Cold<.05 at %.1f s (final Warmth %.3f)\n", t, C.Warmth);
        FExertion Hot; for (int I=0;I<120*600;++I){ Hot.Exposure(H,0,40); Hot.Step(H,540,true,false,.52f,.25f,1);}
        std::printf("10 min sprint at 40 C dry: Warmth %.3f Cold %.3f Jump %.3f Heat %.3f\n", Hot.Warmth, Hot.Cold(), Hot.JumpScale(), Hot.HeatStress);
    }

    // 12. Ventilation response to a 10 s hard effort then stop.
    std::puts("\n== 12. Breath after a 10 s sprint, sampled during standing recovery ==");
    {
        FExertion E; Run(E,10,540,true,false,.52f,.25f);
        std::printf("t=0 %.3f", E.Breath);
        for (float T : {1.f,3.f,5.f,10.f,20.f,30.f,60.f,120.f}) { FExertion X=E; Run(X,T,0,true,false,0,0); std::printf("  t=%.0f %.3f", T, X.Breath); }
        std::puts("");
        FExertion L; Run(L,600,540,true,false,.52f,.25f);
        std::printf("after 600 s sprint: t=0 %.3f", L.Breath);
        for (float T : {1.f,3.f,5.f,10.f,20.f,30.f,60.f,120.f}) { FExertion X=L; Run(X,T,0,true,false,0,0); std::printf("  t=%.0f %.3f", T, X.Breath); }
        std::puts("");
    }

    // 13. Worst-case floor of the performance scales.
    std::puts("\n== 13. Floors ==");
    {
        FExertion E; E.Local(1,1,1); Run(E,120,620,true,true,1,1,0);
        for (int I=0;I<120*120;++I){ E.Exposure(H,1,-20); E.Step(H,620,true,true,1,1,0);}
        Row("max everything, wet -20 C", E);
    }
    std::puts("\n== 14. Time to failure at half fresh force in seconds ==");
    FExertion Neutral;
    const char* Joints[]={"general","shoulder","elbow","hand","trunk","hip","knee","ankle"};
    for (int Joint=0;Joint<8;++Joint)
    {
        FLocalFatigue Muscle;
        int I=0;
        for (;I<120*360 && Muscle.CanHold(.5f);++I)
        {
            Muscle.Step(H,.5f,.5f,0.f,.46f,Neutral,static_cast<EFatigueJoint>(Joint));
            if (std::abs(Muscle.Resting+Muscle.Active+Muscle.Fatigued-1.f)>1e-5f) return 1;
        }
        if (Muscle.CanHold(.5f)) return 2;
        std::printf("%s %.2f\n",Joints[Joint],I*H);
    }
    return 0;
}
