// Night's fitted leather replaces the entire old glove and its five digits.
// Retain cast's cuff and upper arm. Never replace just one side on a bad read.
bool ReadNightHand(FMemoryReader& In,const FGeo& Arm,FGeo& Out)
{
    int32 Expected=0,Verts=0,Tris=0;
    In<<Expected<<Verts<<Tris;
    if(In.IsError() || Expected!=Arm.P.Num() || Arm.Tags.Num()*3!=Arm.Ind.Num() ||
       !Arm.PortraitUV.IsEmpty() || Verts<=0 || Verts>140000 || Tris<=0 ||
       Tris>280000 || 21LL*Verts+14LL*Tris>In.TotalSize()-In.Tell())return false;

    Out.Part=Arm.Part;
    Out.Ind.Reserve(Arm.Ind.Num()+3*Tris);
    Out.Tags.Reserve(Arm.Tags.Num()+Tris);
    for(int32 FaceIndex=0;FaceIndex<Arm.Tags.Num();++FaceIndex)
    {
        const uint16 Tag=Arm.Tags[FaceIndex];
        if((Tag>>8)!=8 && (Tag>>8)!=9)continue;
        Out.Tags.Add(Tag);
        for(int32 k=0;k<3;++k)
        {
            const int32 Id=Arm.Ind[3*FaceIndex+k];
            Out.Ind.Add(Out.P.Add(Arm.P[Id]));
            Out.N.Add(Arm.N[Id]);
            Out.C.Add(Arm.C[Id]);
        }
    }
    const int32 Offset=Out.P.Num();
    Out.P.Reserve(Offset+Verts);
    Out.N.Reserve(Offset+Verts);
    Out.C.Reserve(Offset+Verts);
    for(int32 k=0;k<Verts;++k)
    {
        float P[3];In.Serialize(P,sizeof(P));
        const FVector Position(P[0],P[1],P[2]);
        if(Position.ContainsNaN() || Position.SizeSquared()>40000.)return false;
        Out.P.Add(Position);
    }
    for(int32 k=0;k<Verts;++k)
    {
        int16 N[3];In.Serialize(N,sizeof(N));
        Out.N.Add(FVector(N[0],N[1],N[2])/32767.);
    }
    for(int32 k=0;k<Verts;++k)
    {
        uint8 C[3];In.Serialize(C,sizeof(C));
        Out.C.Add(FColor(C[0],C[1],C[2],0));
    }
    int32 First=Out.Ind.AddUninitialized(3*Tris);
    Out.FingerCorner=First;
    In.Serialize(Out.Ind.GetData()+First,sizeof(int32)*3*Tris);
    for(int32 k=First;k<Out.Ind.Num();++k)
    {
        if(Out.Ind[k]<0 || Out.Ind[k]>=Verts)return false;
        Out.Ind[k]+=Offset;
    }
    First=Out.Tags.AddUninitialized(Tris);
    In.Serialize(Out.Tags.GetData()+First,sizeof(uint16)*Tris);
    return !In.IsError();
}

// HC01 follows the NH01 triangle order, including all Rest UV seams.
// Reject a chart from a different topology before publishing either arm.
bool ReadHandCharts(FGeo& Left,FGeo& Right)
{
    TArray<uint8> File;
    if(!FFileHelper::LoadFileToArray(File,*(FPaths::ProjectContentDir()/TEXT("Orra/nell_hand_chart.orra"))))return false;
    FMemoryReader In(File);
    uint32 Magic=0;In<<Magic;
    if(Magic!=0x31304348)return false;
    for(FGeo* Arm : {&Left,&Right})
    {
        int32 N=0;In<<N;
        if(In.IsError() || N!=120180 || In.TotalSize()-In.Tell()<36LL*N ||
           Arm->FingerCorner<0 || N>Arm->Ind.Num()-Arm->FingerCorner)return false;
        Arm->Charts.SetNumUninitialized(N);
        for(int32 I=0;I<N;++I)
        {
            FDigitChart& C=Arm->Charts[I];
            uint8 RGBA[4];
            In<<C.Source<<C.UV.X<<C.UV.Y<<C.Flush<<C.Arc.X<<C.Arc.Y<<C.Branch.X<<C.Branch.Y;
            In.Serialize(RGBA,4);
            if(In.IsError() || C.Source<0 || C.Source>=20215 || Arm->Ind[Arm->FingerCorner+I]!=Arm->P.Num()-89465+C.Source ||
               C.UV.ContainsNaN() || C.Arc.ContainsNaN() || C.Branch.ContainsNaN() || !FMath::IsFinite(C.Flush))return false;
            C.Pigment=FColor(RGBA[0],RGBA[1],RGBA[2],RGBA[3]);
        }
    }
    return In.AtEnd();
}

// Blender triangulates the fitted palm and digit sheaths after the skin
// and nails. Keep every loop, including splits at the leather seams.
bool ReadGloveRest(FGeo& Left,FGeo& Right)
{
    TArray<uint8> Raw;
    if(!FOrraNightSurface::Fetch(TEXT("Orra/nell_glove_rest.orra"),Raw))return false;
    FMemoryReader In(Raw);
    uint32 Magic=0;
    In<<Magic;
    if(Magic!=0x31305247)return false; // GR01
    for(FGeo* Arm : {&Left,&Right})
    {
        int32 Count=0;
        uint32 IndexCRC=0,UVCRC=0;
        In<<Count<<IndexCRC<<UVCRC;
        const int32 Base=Arm->FingerCorner+Arm->Charts.Num();
        if(In.IsError() || Count!=411960 || Base<0 || Arm->Ind.Num()!=Base+Count ||
           In.TotalSize()-In.Tell()<8LL*Count)return false;
        TArray<int32> Local;
        Local.Reserve(Count);
        for(int32 I=Base;I<Arm->Ind.Num();++I)Local.Add(Arm->Ind[I]-(Arm->P.Num()-89465));
        if(FCrc::MemCrc32(Local.GetData(),Count*4)!=IndexCRC)return false;
        Arm->GloveUV.SetNumUninitialized(Count);
        In.Serialize(Arm->GloveUV.GetData(),Count*8);
        if(In.IsError() || FCrc::MemCrc32(Arm->GloveUV.GetData(),Count*8)!=UVCRC)return false;
        for(FVector2f P:Arm->GloveUV)
            if(!(P.X>=0.f && P.X<=1.f && P.Y>=0.f && P.Y<=1.f))return false;
        UE_LOG(LogTemp,Display,TEXT("ORRA HANDS GR01 %s %d corners %08x %08x"),*Arm->Part,Count,IndexCRC,UVCRC);
    }
    return In.AtEnd();
}

bool FitHands(TArray<FGeo>& Nell)
{
    FGeo* Left=Nell.FindByPredicate([](const FGeo& G){return G.Part==TEXT("armL");});
    FGeo* Right=Nell.FindByPredicate([](const FGeo& G){return G.Part==TEXT("armR");});
    TArray<uint8> File,Raw;
    const auto Path=FPaths::ProjectContentDir()/TEXT("Orra/nell_hands.orra");
    int32 Size=0;
    if(Left && Right && FFileHelper::LoadFileToArray(File,*Path) && File.Num()>4)
        FMemory::Memcpy(&Size,File.GetData(),4);
    if(Size>=32 && Size<=12000000)
    {
        Raw.SetNumUninitialized(Size);
        if(FCompression::UncompressMemory(NAME_Zlib,Raw.GetData(),Size,File.GetData()+4,File.Num()-4))
        {
            FMemoryReader In(Raw);
            uint32 Magic=0;In<<Magic;
            FGeo L,R;
            if(Magic==0x3130484e && ReadNightHand(In,*Left,L) &&
                ReadNightHand(In,*Right,R) && In.Tell()==In.TotalSize())
            {
                if(!ReadHandCharts(L,R) || !ReadGloveRest(L,R))return false;
                UE_LOG(LogTemp,Display,TEXT("ORRA HANDS: two HC01 Rest charts, %d corners"),L.Charts.Num()+R.Charts.Num());
                *Left=MoveTemp(L);
                *Right=MoveTemp(R);
                UE_LOG(LogTemp,Display,TEXT("ORRA HANDS: fitted Night arms L=%d R=%d"),Left->P.Num(),Right->P.Num());
                return true;
            }
        }
    }
    return false;
}
