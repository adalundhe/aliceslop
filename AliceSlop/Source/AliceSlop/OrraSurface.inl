// Projection into rest-space keeps the weave and patina on moving limbs.
// Tangent axes match the dominant plane chosen for each triangle.
enum EOrraFinish : uint8 { Default, Street, Wood, Slate, Brick, Castle, Cloth, Hide, Metal, Skin, Hair, Wool, Silk, Cotton, NellFace, Lip, Tress, Eye, Cabochon, HandSkin, Nail, Glove, Total };
struct FOrraSkin
{
    FGeo Geo;
    TArray<FVector2D> UV,MotionUV,ArcUV,BranchUV;
    TArray<FProcMeshTangent> Tangent;
    // Index the cast by position, split normal, colour and projection plane.
    // Never weld the opposite faces of a lapel or a UV seam.
    struct FCorner
    {
        FVector3f P,N;
        FColor Tint;
        uint8 Plane,Motion;
        FVector2f RestUV,Arc,Branch;
        bool operator==(const FCorner& B) const
        {
            return P==B.P && N==B.N && Tint==B.Tint && Plane==B.Plane && Motion==B.Motion &&
                RestUV==B.RestUV && Arc==B.Arc && Branch==B.Branch;
        }
        friend uint32 GetTypeHash(const FCorner& V)
        {
            return HashCombineFast(GetTypeHash(V.P),HashCombineFast(GetTypeHash(V.N),GetTypeHash(V.Tint)^GetTypeHash(V.RestUV)^V.Plane^(uint32(V.Motion)<<8)));
        }
    };
    TMap<FCorner,int32> Shared;
    // UV1.x is rig ownership. UV1.y is a material coordinate at the same
    // vertex, attached to the rest pose through hand, face and cloth motion.
    static float ExposureAt(const FGeo& Source,EOrraFinish Style,const FVector& P)
    {
        if(Style==NellFace || Style==Lip)
        {
            // Dust settles at the outer cheeks and temples. Keep the mouth,
            // tear ducts and moving lid margins clear, even at maximum grime.
            const double W=FMath::Abs(P.Y), Z=P.Z+FOrraFace::HeadDrop;
            const double Outside=FMath::SmoothStep(2.85,5.15,W);
            const double Lid=FMath::SmoothStep(.70,1.65,FMath::Abs(Z-158.1));
            const double Jaw=FMath::SmoothStep(149.8,153.2,Z);
            return float(Outside*Lid*Jaw);
        }
        if(Style!=Wool && Style!=Silk && Style!=Cotton && Style!=Cloth && Style!=Hide)return 0;
        // 0 upper body, 1 waist, 2 middle, 3 hem, 4 boots. Interpolate the
        // same drop coordinate as FOrraMoisture::Skirt, including seam easing.
        if(Source.Part==TEXT("skirt"))
        {
            const float Drop=float((100.-P.Z)/66.);
            return Drop<.54f ? 1.f+FMath::SmoothStep(0.f,.54f,Drop)
                             : 2.f+FMath::SmoothStep(.54f,1.f,Drop);
        }
        if(Source.Part.StartsWith(TEXT("leg")))return 4.f;
        return 0.f;
    }
    void Add(const FGeo& Source,int Index,EOrraFinish Style,float Dim,bool IndexCast,uint8 Motion)
    {
        int Id[3]={Source.Ind[Index],Source.Ind[Index+1],Source.Ind[Index+2]};
        const FVector Nr=(Source.N[Id[0]]+Source.N[Id[1]]+Source.N[Id[2]]).GetSafeNormal();
        static constexpr float Span[]={175,269,278,345,194,223,48,37,98,13,14,28,31,15,1,1,14,11,6,1,1,37};
        static_assert(UE_ARRAY_COUNT(Span)==EOrraFinish::Total);
        const bool Mapped=(Style==NellFace || Style==Lip || Style==Eye || (Style==Tress && !Source.Tags.IsEmpty() && (Source.Tags[Index/3]&255)==10)) && !Source.PortraitUV.IsEmpty();
        const bool Pleated=(Style==Wool || Style==Silk) &&
            (Motion==FOrraFlex::Skirt || Motion==FOrraFlex::Panel || Motion==FOrraFlex::Sleeve);
        const bool Floor=FMath::Abs(Nr.Z)>.59;
        FVector Along=Mapped?FVector(0,-1,0):Floor || FMath::Abs(Nr.Y)>FMath::Abs(Nr.X)?FVector(1,0,0):FVector(0,1,0);
        FVector Down=Floor && !Mapped?FVector(0,1,0):FVector(0,0,-1);
        const FDigitChart* Chart=(Style==HandSkin || Style==Nail)?
            Source.Charts.GetData()+(Index-Source.FingerCorner):nullptr;
        const FVector2f* LeatherUV=Style==Glove?
            Source.GloveUV.GetData()+(Index-Source.FingerCorner-Source.Charts.Num()):nullptr;
        if(Chart || LeatherUV)
        {
            const FVector2f A=Chart?Chart[1].UV-Chart[0].UV:LeatherUV[1]-LeatherUV[0];
            const FVector2f B=Chart?Chart[2].UV-Chart[0].UV:LeatherUV[2]-LeatherUV[0];
            const double Det=A.X*B.Y-A.Y*B.X;
            if(FMath::Abs(Det)>1.e-14)
            {
                const FVector U=Source.P[Id[1]]-Source.P[Id[0]],V=Source.P[Id[2]]-Source.P[Id[0]];
                Along=((U*B.Y-V*A.Y)/Det).GetSafeNormal();
                Down=((V*A.X-U*B.X)/Det).GetSafeNormal();
            }
        }
        for(int CornerId=0;CornerId<3;++CornerId)
        {
            const int i=Id[CornerId];
            const auto* D=Chart?Chart+CornerId:nullptr;
            FVector P=Source.P[i], N=Source.N[i];
            if(IndexCast)
            {
                FCorner Corner{FVector3f(P),FVector3f(N),D?D->Pigment:Source.C[i],uint8((D || LeatherUV)?6:Mapped?3:Pleated?4+(Source.P[Id[0]].Y>0):Floor?0:Along.X>0?1:2),Motion,
                    D?D->UV:LeatherUV?LeatherUV[CornerId]:FVector2f::ZeroVector,D?D->Arc:FVector2f::ZeroVector,D?D->Branch:FVector2f::ZeroVector};
                if(const int32* Existing=Shared.Find(Corner)){Geo.Ind.Add(*Existing);continue;}
                Shared.Add(Corner,Geo.P.Num());
            }
            FVector T=(Along-N*(Along|N)).GetSafeNormal();
            if (T.IsNearlyZero())T=(N^Down).GetSafeNormal();
            Tangent.Emplace(T,((N^T)|Down)<0);
            if(!Source.Tags.IsEmpty())MotionUV.Emplace(Motion,D?D->Flush:ExposureAt(Source,Style,P));
            if(D)
            {
                UV.Emplace(D->UV);
                ArcUV.Emplace(D->Arc);
                BranchUV.Emplace(D->Branch);
            }
            else if(Style==Glove)
            {
                // Carry the undeformed leather through the wrist and digit
                // solvers. Centre XYZ near the palm for half-precision UVs.
                // Half-float packing collapses fine triangles at the seams.
                // UV1.y survives strain updates and UV3.y survives bending.
                const FVector2f Rest=LeatherUV[CornerId];
                UV.Emplace(Rest);
                MotionUV.Last().Y=1024.f*(Rest.X-FFloat16(Rest.X).GetFloat());
                ArcUV.Emplace(P.X-12.,P.Y-FMath::Sign(P.Y)*25.);
                BranchUV.Emplace(P.Z-84.,1024.f*(Rest.Y-FFloat16(Rest.Y).GetFloat()));
            }
            else if(Pleated)
            {
                // Unroll each bolt of fabric in the rest pose, around the
                // sleeve or skirt centre. Only the inside seam wraps.
                const bool Arm=Motion==FOrraFlex::Sleeve;
                const double CentreY=Arm?FMath::Sign(P.Y)*(17.8+.185*(132-P.Z)):0.;
                double Angle=FMath::Atan2(P.Y-CentreY,P.X+(Arm?2.5:6.));
                const double Reference=FMath::Atan2(Source.P[Id[0]].Y-CentreY,Source.P[Id[0]].X+(Arm?2.5:6.));
                Angle=Reference+FMath::UnwindRadians(Angle-Reference);
                UV.Emplace(Angle*(Arm?1.:3.)/UE_TWO_PI,-P.Z/(Arm?37.:58.));
            }
            else if(Mapped)UV.Emplace(Source.PortraitUV[i]);
            else UV.Emplace((P|Along)/Span[Style],(P|Down)/Span[Style]);
            if(Style==Wool || Style==Silk || Style==Cotton)
            {
                // ProcMesh's render buffer packs UVs as FVector2DHalf.
                // Rest V reaches -10 on the placket, where one half step
                // spans several threads. Keep CPU UV0 intact for SavePortrait
                // and carry its packing error in the unused fabric UV2.
                const FVector2f ChartUV(UV.Last());
                const float LowU=ChartUV.X-FFloat16(ChartUV.X).GetFloat();
                const float LowV=ChartUV.Y-FFloat16(ChartUV.Y).GetFloat();
                ArcUV.Emplace(1024.f*LowU,1024.f*LowV);
                checkSlow(ArcUV.Num()==UV.Num());
            }
            FColor Tint=D?D->Pigment:Source.C[i];
            if(Tint.A==0 && Dim!=1)
            {
                auto Shade=[Dim](uint8 B){return uint8(FMath::Clamp(int(B*Dim+.5f),0,255));};
                Tint=FColor(Shade(Tint.R),Shade(Tint.G),Shade(Tint.B),0);
            }
            Geo.Ind.Add(Geo.P.Num());
            Geo.P.Add(P);Geo.N.Add(N);Geo.C.Add(Tint);
        }
    }
};
struct FFinishes
{
    UMaterialInterface* Materials[EOrraFinish::Total]{};
    static void YardFinish(int32 Style,UMaterialInstanceDynamic* Mat,const FOrraMoisture& Fabric,
        float SurfaceFilm,float BootWater,float Winded,float Grime)
    {
        const bool Weave=Style==Wool || Style==Silk || Style==Cotton || Style==Cloth || Style==Hide;
        // Retained water in the bodice cannot re-wet dry skin or hair.
        if(Mat && (Style==Tress || Style==NellFace || Style==Lip || Style==Skin ||
            Style==HandSkin || Style==Nail || Style==Glove))
            Mat->SetScalarParameterValue(TEXT("Soak"),SurfaceFilm);
        if(!Mat || !(Weave || Style==NellFace || Style==Lip || Style==Skin || Style==HandSkin || Style==Nail || Style==Glove))return;
        Mat->SetVectorParameterValue(TEXT("YardExposure"),FLinearColor(SurfaceFilm,Winded,Grime,1));
        // Incremental form permits the ordinary Soak scalar to drive all
        // zones outside the yard, with zero offsets on other characters.
        if(Weave)Mat->SetVectorParameterValue(TEXT("MoistureSteps"),FLinearColor(
            Fabric.Waist-Fabric.Upper,Fabric.Middle-Fabric.Waist,Fabric.Hem-Fabric.Middle,
            BootWater-Fabric.Hem));
    }
    FFinishes()
    {
        const TCHAR* Styles[]={TEXT("Orra"),TEXT("Street"),TEXT("Wood"),TEXT("Slate"),TEXT("Brick"),TEXT("Castle"),TEXT("Cloth"),TEXT("Hide"),TEXT("Metal"),TEXT("Skin"),TEXT("Hair"),
            TEXT("Wool"),TEXT("Silk"),TEXT("Cotton"),TEXT("NellFace"),TEXT("Lip"),TEXT("Tress"),TEXT("Eye"),TEXT("Cabochon"),TEXT("HandSkin"),TEXT("Nail"),TEXT("Glove")};
        static_assert(UE_ARRAY_COUNT(Styles)==EOrraFinish::Total);
        for(int k=0;k<EOrraFinish::Total;k++)
            Materials[k]=LoadObject<UMaterialInterface>(nullptr,*FString::Printf(TEXT("/Game/Orra/M_%s.M_%s"),Styles[k],Styles[k]));
    }
    void Surface(const FGeo& G,FMesh* Mesh,const FString& Key,EOrraFinish Override=EOrraFinish::Default,FOrraRig* Rig=nullptr,bool NightBody=false)
    {
        const bool Facade=Key==TEXT("house") || Key==TEXT("ruin");
        const bool Theatre=Key==TEXT("opera");
        const bool Arch=Key==TEXT("arch");
        const bool Curtain=Key==TEXT("pall");
        const bool Dress=G.Part==TEXT("skirt") || G.Part==TEXT("body");
        const bool Tailored=Key==TEXT("nell") || Key==TEXT("vesper") || Key==TEXT("vale") || Key==TEXT("caller") || Key==TEXT("knell") || Key==TEXT("plate");
        const bool Human=Key==TEXT("nell") || Key==TEXT("vesper");
        const bool Nell=Rig && Key==TEXT("nell");
        const bool Portrait=Human && G.Part==TEXT("head");
        auto Finish=[&](FColor C)->EOrraFinish
        {
            if(C.A>0)return EOrraFinish::Default;
            if(Override!=EOrraFinish::Default)return Override;
            const int R=C.R,Gn=C.G,B=C.B;
            if(Portrait)
            {
                if(R>=48 && Gn>=15 && B>=12 && R>B && B>Gn*.38f)return EOrraFinish::Skin;
                if(R<54 && Gn<30 && B<36)return EOrraFinish::Hair;
            }
            if(Rig && R>71 && Gn>=31 && B>=23 && R>B && Gn<1.88f*B && R<2.8f*Gn && Key!=TEXT("paper"))
                return EOrraFinish::Skin;
            if((R>=48 && Gn>=18 && Gn>B*2 && R>Gn && R<Gn*3) || (B>=36 && B>R+6 && Gn>R+4))
                return EOrraFinish::Metal;
            if(Rig)
            {
                if((Key==TEXT("hearse") || Key==TEXT("watch") || Key==TEXT("widow") || Key==TEXT("warden"))
                    && (B>R || (R<24 && Gn<32)))return EOrraFinish::Metal;
                if(Human && !Portrait && (R<32 || Gn*3<R))return EOrraFinish::Cloth;
                if(Key==TEXT("paper"))return EOrraFinish::Wood;
                if(Key==TEXT("gutter"))return EOrraFinish::Castle;
                if(Tailored && Dress && (R<27 || Gn*3<R))return EOrraFinish::Cloth;
                return EOrraFinish::Hide;
            }
            if(Arch)return EOrraFinish::Castle;
            if((Theatre && R>Gn*3 && R>10) || Curtain)return EOrraFinish::Cloth;
            if(Facade && R>Gn*1.6 && R>11 && Gn<=B*1.75)return EOrraFinish::Brick;
            if(Facade && R>11 && Gn>9 && R>=B && Gn>R*.65)return EOrraFinish::Castle;
            if(R>Gn*1.35 && Gn>B && R>8)return EOrraFinish::Wood;
            return EOrraFinish::Metal;
        };
        TMap<int,FOrraSkin> Sections;
        int32 CottonTriangle=0;
        for(int k=0;k<G.Ind.Num();k+=3)
        {
            // Blender face attributes override the palette classifier for authored parts.
            static constexpr EOrraFinish Authored[]={Default,Cloth,Wool,Silk,Cotton,Skin,Hide,Metal,
                Cabochon,Skin,Tress,NellFace,Eye,Lip,Tress};
            const uint16 Tag=G.Tags.IsEmpty()?0:G.Tags[k/3];
            const int Kind=Tag&255;
            EOrraFinish Style=(Kind>0 && Kind<int(UE_ARRAY_COUNT(Authored)))?Authored[Kind]:Finish(G.C[G.Ind[k]]);
            if(G.FingerCorner>=0 && k>=G.FingerCorner)
            {
                if(Kind==6)Style=Glove;
                if(G.Charts.IsValidIndex(k+2-G.FingerCorner))
                {
                    if(Kind==5)Style=HandSkin;
                    if(Kind==9)Style=Nail;
                }
            }
            const float Gain=Nell?1.f:(Style==Wool || Style==Silk)?1.31f:(Style==EOrraFinish::Cloth && Rig)?1.52f:
                   (Style==EOrraFinish::Brick?1.38f:Style==EOrraFinish::Metal?.86f:Style==EOrraFinish::Hide?1.14f:1.f);
            // Splitting out pinned fibres avoids uploading the crown every frame.
            // Material assignment comes from the saved Standing lace attribute.
            // The placket and gathered threads have different transmission.
            const bool Lace=NightBody && Kind==4 && OrraNightLace::At(CottonTriangle++)>.5f;
            const int Group=Lace?2*int(Total):(Kind==10 && (Tag>>8)==FOrraFlex::Root)?int(Total):0;
            Sections.FindOrAdd(int(Style)+Group).Add(G,k,Style,Gain,Rig!=nullptr,uint8(Tag>>8));
        }
        if(NightBody && CottonTriangle!=OrraNightLace::Count)
        {
            UE_LOG(LogTemp,Error,TEXT("ORRA lace chart mismatch %d"),CottonTriangle);
            FPlatformMisc::RequestExitWithStatus(false,1);
            return;
        }
        int Slot=0;
        for(auto& Pair:Sections)
        {
            auto& Data=Pair.Value;
            const int MaterialIndex=Pair.Key%int(Total);
            const bool Lace=Pair.Key==2*int(Total)+Cotton;
            // Night shares these finishes across all seven parts. Keep the
            // original section order and motion tags for the fitted solvers.
            const bool Brass=Nell && MaterialIndex==Metal;
            const bool Stone=Nell && MaterialIndex==Cabochon;
            const bool Leather=Nell && MaterialIndex==Hide;
            const bool Mouth=Nell && Portrait && MaterialIndex==Skin;
            const TCHAR* FinishPath=Brass?TEXT("/Game/Orra/M_NellBrass.M_NellBrass"):
                Stone?TEXT("/Game/Orra/M_NellStone.M_NellStone"):
                Leather?TEXT("/Game/Orra/M_NellLeather.M_NellLeather"):
                Mouth?TEXT("/Game/Orra/M_NellMouth.M_NellMouth"):
                Lace?TEXT("/Game/Orra/M_Lace.M_Lace"):nullptr;
            auto* Mat=FinishPath?LoadObject<UMaterialInterface>(nullptr,FinishPath):Materials[MaterialIndex];
            if(FinishPath && !Mat)
            {
                UE_LOG(LogTemp,Error,TEXT("ORRA missing Night garment material %s"),FinishPath);
                FPlatformMisc::RequestExitWithStatus(false,1);
                return;
            }
            if(Brass || Leather)
            {
                // Preserve the Rest scan on UV0. The second, solid patina
                // field uses local cm across chart seams. Centre for half UVs.
                check(Data.ArcUV.IsEmpty() && Data.BranchUV.IsEmpty());
                Data.ArcUV.Reserve(Data.Geo.P.Num());
                Data.BranchUV.Reserve(Data.Geo.P.Num());
                for(const auto& P:Data.Geo.P)
                {
                    Data.ArcUV.Emplace(P.X,-P.Y);
                    Data.BranchUV.Emplace(P.Z-130.,0.);
                }
            }
            if(Rig)
            {
                const int PaintKey=(Brass || Stone || Leather || Mouth)?3*int(Total)+MaterialIndex:
                    Lace?Pair.Key:MaterialIndex==HandSkin && G.Part==TEXT("armR")?int(Total)+HandSkin:MaterialIndex;
                if(Nell && (MaterialIndex==Skin || MaterialIndex==NellFace))
                    UE_LOG(LogTemp,Display,TEXT("YARD_SKIN_BIND %s %d %s %d"),*G.Part,PaintKey,*Mat->GetName(),Data.Geo.Ind.Num()/3);
                auto*& Instance=Rig->Paints.FindOrAdd(PaintKey);
                if(!Instance)Instance=UMaterialInstanceDynamic::Create(Mat,Mesh);
                Mat=Instance;
            }
            Mesh->SetMaterial(Slot,Mat);
            Mesh->CreateMeshSection(Slot++,Data.Geo.P,Data.Geo.Ind,Data.Geo.N,Data.UV,Data.MotionUV,Data.ArcUV,Data.BranchUV,Data.Geo.C,Data.Tangent,false);
        }
        if(Nell)UE_LOG(LogTemp,Display,TEXT("ORRA NIGHT MATERIALS %s sections=%d"),*G.Part,Slot);
    }
};
