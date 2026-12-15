// A frame's new sources share one stereo voice and one room response.
// The live device and offline takes use identical sample buffers.
struct FOrraStudio
{
    static constexpr int Rate=48000;
    struct FSample { TArray<int16> PCM; float Gain=1; };
    TMap<FName,FSample> Library;
    TArray<float> Stereo;
    FRandomStream Dice{3271};
    TMap<FName,int32> Last;
    bool Gathering=false;
    float LastAirPhase=0;
    FOrraStudio()
    {
        TArray<uint8> Raw;
        if(!FFileHelper::LoadFileToArray(Raw,*(FPaths::ProjectContentDir()/TEXT("Orra/foley.orra"))))
        {UE_LOG(LogTemp,Warning,TEXT("ORRA missing foley bank")); return;}
        FMemoryReader File(Raw);
        uint32 Magic=0,Count=0;
        File<<Magic<<Count;
        if(Magic!=0x314e534f || Count>256)return;
        for(uint32 Index=0;Index<Count;++Index)
        {
            if(File.TotalSize()-File.Tell()<40)return;
            ANSICHAR Name[33]={};
            File.Serialize(Name,32);
            auto& Sample=Library.Add(FName(UTF8_TO_TCHAR(Name)));
            int32 Length=0; File<<Length<<Sample.Gain;
            if(Length<=0 || Length>1500000 || Length*2>File.TotalSize()-File.Tell())return;
            Sample.PCM.SetNumUninitialized(Length);
            File.Serialize(Sample.PCM.GetData(),Length*2);
        }
        UE_LOG(LogTemp,Display,TEXT("ORRA FOLEY %d recordings, %d Hz stereo"),Library.Num(),Rate);
    }
    void Extend(int Frames)
    {
        if(Frames*2>Stereo.Num())Stereo.AddZeroed(2*Frames-Stereo.Num());
    }
    template<class Func>
    void Layer(int Frames,float Gain,float Pan,float Delay,Func Sample,float Occlusion=0)
    {
        if(Gain<.0003f || Frames<=0)return;
        const float Left=Gain*FMath::Sqrt(1-FMath::Max(Pan,0.f));
        const float Right=Gain*FMath::Sqrt(1+FMath::Min(Pan,0.f));
        const int Start=FMath::Max(0,FMath::RoundToInt(Delay*Rate));
        const int L=Start+FMath::RoundToInt(21*FMath::Max(0.f,Pan));
        const int R=Start+FMath::RoundToInt(21*FMath::Max(0.f,-Pan));
        Extend(FMath::Max(L,R)+Frames);
        float Low=0;
        for(int I=0;I<Frames;++I)
        {
            Low+=(Sample(I)-Low)*(1-.946f*Occlusion);
            const float V=Low*FMath::Min3(1.f,I/24.f,(Frames-I)/762.f);
            Stereo[2*(L+I)]+=V*Left;
            Stereo[2*(R+I)+1]+=V*Right;
        }
    }
    void Take(const TCHAR* Name,float Gain,float Pan=0,float Pitch=1,float Delay=0,int Count=0,float Damping=0,float MaxTime=2.35f)
    {
        FName Key(Name);
        if(Count>1)
        {
            auto& Prior=Last.FindOrAdd(Key);
            int Pick=Dice.RandRange(1,Count);
            if(Pick==Prior)Pick=Pick%Count+1;
            Prior=Pick; Key=FName(*FString::Printf(TEXT("%s%d"),Name,Pick));
        }
        const auto* Source=Library.Find(Key);
        if(!Source){UE_LOG(LogTemp,Warning,TEXT("Missing cue %s"),*Key.ToString());return;}
        const float Speed=Pitch*Dice.FRandRange(.935f,1.043f);
        const int End=FMath::Min(int((Source->PCM.Num()-2)/Speed),int(MaxTime*Rate));
        Layer(End,Gain*Source->Gain,Pan,Delay,[&](int I)
        {
            const float Read=Speed*I;
            const int K=int(Read);
            return FMath::Lerp(float(Source->PCM[K]),float(Source->PCM[K+1]),Read-K)
                *FMath::Min(1.f,(End-I)/2900.f)/32768.f;
        },Damping);
    }
    void Bed(const TCHAR* Name,float Gain,float Pan,float Clock,float Shift=0)
    {
        const auto* Source=Library.Find(FName(Name));
        if(!Source || Source->PCM.Num()<2)return;
        const int Count=Source->PCM.Num();
        const int Offset=int64((Clock+Shift)*Rate)%Count;
        Layer(2*Rate,Gain*Source->Gain,Pan,0,[&](int I)
        {
            const float Window=FMath::Min(I,2*Rate-I)/float(Rate);
            return FMath::SmoothStep(0.f,1.f,Window)*Source->PCM[(Offset+I)%Count]/32768.f;
        });
    }
    void Print(AOrraPawn* Pawn)
    {
        Gathering=false;
        if(Stereo.IsEmpty())return;
        const FVector Pos=Pawn->Sim.Nell.Pos;
        const bool Stage=Pos.X>8590, Hall=Pos.X<1540, Steel=Pos.Y>3100, Glass=Pos.Y< -3000;
        const bool Sub=Pawn->Sim.Nell.Swimming && Pos.Z< -180;
        const float Return=Stage?.39f:Hall?.27f:Steel?.29f:Glass?.31f:.136f;
        const float Feedback=Stage?.77f:Hall?.64f:Steel?.67f:Glass?.72f:.46f;
        const float Size=Stage?1.34f:Hall?.92f:Steel?1.12f:Glass?.87f:.65f;
        const float Bright=Sub?.12f:Glass?.64f:Stage?.31f:.46f;
        const int Original=Stereo.Num()/2;
        const int Frames=Original+int((Stage?1.45f:Hall||Steel||Glass?.98f:.52f)*Rate);
        Extend(Frames);
        // Four incommensurate room paths, damped Householder feedback.
        // Cross-feed only the reflections. Keep the first attack local.
        int Period[4]={int(Size*1163),int(Size*1481),int(Size*1949),int(Size*2593)};
        int Cursor[4]={};
        TArray<float> Delay[4];
        float Damped[4]={},UnderL=0,UnderR=0;
        for(int K=0;K<4;++K)Delay[K].SetNumZeroed(Period[K]);
        for(int I=0;I<Frames;++I)
        {
            float& L=Stereo[I*2];float& R=Stereo[I*2+1];
            float Sum=0;
            for(int K=0;K<4;++K)
            {
                const float Old=Delay[K][Cursor[K]];
                Damped[K]+=Bright*(Old-Damped[K]);
                Sum+=Damped[K]*.5f;
            }
            for(int K=0;K<4;++K)
            {
                Delay[K][Cursor[K]]=(K&1?L:R)*(K==2?-.55f:.66f)+Feedback*(Damped[K]-Sum);
                if(++Cursor[K]==Period[K])Cursor[K]=0;
            }
            L+=Return*(Damped[0]+Damped[3]+.46f*Damped[1]);
            R+=Return*(Damped[1]-Damped[2]+.49f*Damped[0]);
            if(Sub){UnderL+=.073f*(L-UnderL);UnderR+=.073f*(R-UnderR);L=UnderL;R=UnderR;}
            const float EndFade=FMath::Min(1.f,(Frames-I)/2600.f);
            L=FMath::Tanh(L*1.47f)*EndFade;R=FMath::Tanh(R*1.47f)*EndFade;
        }
        if(Pawn->MotionFrame!=-1000)
        {
            const int Start=Pawn->MotionFrame*2*(Rate/(Pawn->YardRecord?60:30));
            if(Start>=0)for(int I=0;I<Stereo.Num() && Start+I<Pawn->Mix.Num();++I)
                Pawn->Mix[Start+I]+=Stereo[I];
        }
        else
        {
            USoundWaveProcedural* Wave=NewObject<USoundWaveProcedural>(Pawn);
            Wave->SetSampleRate(Rate); Wave->NumChannels=2;
            const float Duration=float(Frames)/Rate;
            Wave->Duration=Duration; Wave->bLooping=false;
            TArray<int16> PCM;
            PCM.SetNumUninitialized(Stereo.Num());
            for(int I=0;I<Stereo.Num();++I)PCM[I]=int16(Stereo[I]*30200);
            Wave->QueueAudio(reinterpret_cast<const uint8*>(PCM.GetData()),PCM.Num()*sizeof(int16));
            if(UAudioComponent* Audio=UGameplayStatics::SpawnSound2D(Pawn,Wave))
                Audio->StopDelayed(Duration+.014f);
        }
        Stereo.Reset();
    }
};
