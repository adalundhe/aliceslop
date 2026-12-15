#pragma once

#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/Compression.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "ProceduralMeshComponent.h"
#include "Serialization/MemoryReader.h"

// This is called only for Nell's head in the yard. Keep the original
// section order and material slot shared with the live wetness controller.
struct FOrraGroom
{
    struct FFit
    {
        int32 Slot=INDEX_NONE;
        TArray<int16> Delta,Normal,Axis;
        static FVector Triple(const TArray<int16>& Field,int32 I)
        {
            return FVector(Field[3*I],Field[3*I+1],Field[3*I+2]);
        }
        bool Read(FMemoryReader& In,UProceduralMeshComponent* Mesh)
        {
            int32 Count=0,Corners=0;
            In<<Count<<Corners;
            if(In.IsError() || Count<1 || Count>500000 || In.TotalSize()-In.Tell()<30LL*Count)return false;
            for(int I=0;I<Mesh->GetNumSections();++I)
            {
                const auto* S=Mesh->GetProcMeshSection(I);
                if(S && S->ProcVertexBuffer.Num()==Count && S->ProcIndexBuffer.Num()==Corners)
                    Slot=I;
            }
            if(Slot==INDEX_NONE)return false;
            const auto& Vertices=Mesh->GetProcMeshSection(Slot)->ProcVertexBuffer;
            TArray<FVector3f> Original;
            Original.SetNumUninitialized(Count);
            In.Serialize(Original.GetData(),12LL*Count);
            for(int I=0;I<Count;++I)
                if(!FVector(Original[I]).Equals(Vertices[I].Position,.0001))return false;
            for(auto* F:{&Delta,&Normal,&Axis})
            {
                F->SetNumUninitialized(3*Count);
                In.Serialize(F->GetData(),6LL*Count);
            }
            return !In.IsError();
        }

        void Apply(UProceduralMeshComponent* Mesh,FOrraFlex& Flex) const
        {
            auto& Section=*Mesh->GetProcMeshSection(Slot);
            auto& Points=Section.ProcVertexBuffer;
            Section.SectionLocalBox.Init();
            for(int I=0;I<Points.Num();++I)
            {
                auto& V=Points[I];
                V.Position+=Triple(Delta,I)*.0001;
                Section.SectionLocalBox+=V.Position;
                const FVector N=Triple(Normal,I).GetSafeNormal();
                if(!N.IsNearlyZero())V.Normal=N;
                FVector T=Triple(Axis,I);
                if(T.IsNearlyZero())T=V.Tangent.TangentX;
                T=(T-V.Normal*(T|V.Normal)).GetSafeNormal();
                if(!T.IsNearlyZero())V.Tangent.TangentX=T;
            }
            for(auto& Strip:Flex.Strips)if(Strip.Slot==Slot)
            {
                for(int I=0;I<Points.Num();++I)
                {
                    Strip.Points[I]=Points[I].Position;
                    Strip.Normal[I]=Points[I].Normal;
                    Strip.Tangent[I]=Points[I].Tangent;
                }
                for(auto& B:Strip.Bind)
                {
                    const auto& V=Points[B.Index];
                    B.P=V.Position; B.N=V.Normal; B.T=V.Tangent.TangentX;
                    if(Flex.Drapery)B.Sample=Flex.Drapery->Bind(B.P+FVector(0,0,FOrraFace::HeadDrop),B.Motion);
                }
                for(auto& B:Strip.Neck)
                {
                    const auto& V=Points[B.Index];
                    B.P=V.Position; B.N=V.Normal; B.T=V.Tangent.TangentX;
                }
                // The tissue sidecar must first see its original cast bind.
                // Rebase its rest areas too or every new frame would treat
                // the permanent fit as a fresh expression.
                auto& Face=Strip.Face;
                for(auto& C:Face.Controls)
                {
                    const auto& V=Points[C.Vertex];
                    C.Rest=FVector3f(V.Position);
                    C.Normal=FVector3f(V.Normal);
                    C.Tangent=FVector3f(V.Tangent.TangentX);
                }
                if(Face.Patches.IsEmpty())continue;
                FMemory::Memzero(Face.NormalChange.GetData(),Face.NormalChange.Num()*sizeof(FVector3f));
                for(auto& P:Face.Patches)
                {
                    const FVector& A=Points[P.A].Position;
                    P.Rest=FVector3f((Points[P.B].Position-A)^(Points[P.C].Position-A));
                    Face.NormalChange[P.A]+=P.Rest;
                    Face.NormalChange[P.B]+=P.Rest;
                    Face.NormalChange[P.C]+=P.Rest;
                }
                for(auto& C:Face.Controls)
                {
                    const FVector3f Area=Face.NormalChange[C.Vertex];
                    const float Size=Area.Size();
                    C.Scale=Size>1.e-9f?FMath::Sign(C.Normal|Area)/Size:0;
                }
            }
        }
    };

    static bool Read(UProceduralMeshComponent* Mesh,FFit (&Fits)[6],FOrraFibres::FInput& Fibres)
    {
        TArray<uint8> File,Raw;
        if(!FFileHelper::LoadFileToArray(File,*(FPaths::ProjectContentDir()/TEXT("Orra/nell_groom.orra"))) ||
            File.Num()<5)return false;
        int32 Size=0;
        FMemory::Memcpy(&Size,File.GetData(),4);
        if(Size<8 || Size>180000000)return false;
        Raw.SetNumUninitialized(Size);
        if(!FCompression::UncompressMemory(NAME_Zlib,Raw.GetData(),Size,File.GetData()+4,File.Num()-4))return false;
        FMemoryReader In(Raw);
        uint32 Magic=0,Count=0;
        In<<Magic<<Count;
        if(Magic!=0x3330474E || Count!=6)return false;
        for(auto& F:Fits)if(!F.Read(In,Mesh))return false;
        if(Mesh->GetProcMeshSection(Fits[4].Slot)->ProcVertexBuffer.Num()!=180487 ||
           Mesh->GetProcMeshSection(Fits[5].Slot)->ProcVertexBuffer.Num()!=416322)return false;
        return Fibres.Read(In);
    }

    // Preserve the cylindrical coordinates of the solid Chestnut layers.
    // Extraction copies the entire vertex to the moving section afterwards.
    static bool LockCoordinates(UProceduralMeshComponent* Mesh,const FFit (&Fits)[6])
    {
        TArray<uint8> Raw;
        if(!FOrraNightSurface::Fetch(TEXT("Orra/nell_lock_field.orra"),Raw) ||
           Raw.Num()!=12+12*(180487+416322))return false;
        FMemoryReader In(Raw);
        uint32 Magic=0;
        In<<Magic;
        if(Magic!=0x31304c4e)return false;
        int32 Locks=0,Face=0;
        for(int32 Layer=0;Layer<2;++Layer)
        {
            auto& Points=Mesh->GetProcMeshSection(Fits[4+Layer].Slot)->ProcVertexBuffer;
            int32 Count=0;
            In<<Count;
            if(Count!=Points.Num() || FCrc::MemCrc32(Raw.GetData()+In.Tell(),Count*12)!=
               (Layer?0xabc5c0a3u:0x1c6f482fu))return false;
            for(auto& V:Points)
            {
                FVector3f Flow;
                In.Serialize(&Flow,12);
                if(Flow.IsZero())
                {
                    if(Layer!=0 || V.UV2.X!=1.)return false;
                    ++Face;
                    continue;
                }
                if(V.UV2.X!=0. || Flow.ContainsNaN())return false;
                V.UV2=FVector2D(2.,Flow.Z);
                V.UV3=FVector2D(Flow.X,Flow.Y);
                ++Locks;
            }
        }
        if(In.IsError() || !In.AtEnd() || Face!=34234 || Locks!=562575)return false;
        UE_LOG(LogTemp,Display,TEXT("ORRA GROOM NL01 %d lock rows, %d facial rows"),Locks,Face);
        return true;
    }

    // UV2 is unused by head · Skin. Its mesh contains six incisors,
    // an oral backing, two inner eye corners and unrelated small details.
    // Chart the verified NP01 rest positions once, before jaw/lid motion.
    // See Art/nell_oral_maps.py for the corresponding atlas in centimetres.
    static bool OralChart(FProcMeshSection& Section,const FOrraNightSurface& Face)
    {
        int32 Enamel=0,Oral=0,Corners=0;
        for(int32 I=0;I<Face.Index.Num();++I)
        {
            auto& V=Section.ProcVertexBuffer[Face.Index[I]];
            const auto& P=Face.Rest[I];
            const double W=FMath::Abs(P.Y);
            if(P.Z>154.5 && P.Z<154.9 && W>1.5 && W<2.)
            {
                V.UV2=FVector2D((P.Y<0.?.625:.875)+(W-1.79)*.55,.75+(154.70-P.Z)*1.6);
                ++Corners;
            }
            else if(P.Z<150.1 && W<2.5)
            {
                if(V.UV1.X==1.)
                {
                    V.UV2=FVector2D(.5+P.Y*.24,.25+(149.5-P.Z)*.39);
                    ++Enamel;
                }
                else
                {
                    V.UV2=FVector2D(.25+P.Y*.09,.75+(149.-P.Z)*.21);
                    ++Oral;
                }
            }
            else V.UV2=FVector2D::ZeroVector;
        }
        UE_LOG(LogTemp,Display,TEXT("ORRA ORAL UV2 enamel %d oral %d corners %d"),Enamel,Oral,Corners);
        return Enamel>0 && Oral>0 && Corners==484;
    }
    // NP01 has split, tapered tubes and no station coordinates. Their
    // shortest incident edge estimates the transverse chord. Share it
    // across coincident shading splits so a cap cannot flare independently.
    // The lower wet margin stays at authored width, including at distance.
    static bool FacialWidths(FProcMeshSection& Section,const TArray<int32>& Rows)
    {
        auto& V=Section.ProcVertexBuffer;
        const auto& Id=Section.ProcIndexBuffer;
        TMap<FVector,double> Chords;
        Chords.Reserve(Rows.Num());
        for(int32 I=0;I<Id.Num();I+=3)
        {
            if(V[Id[I]].UV2.X!=1.)continue;
            for(int32 J=0;J<3;++J)
            {
                const auto& A=V[Id[I+J]];
                const auto& B=V[Id[I+(J+1)%3]];
                if(A.UV2.X!=1. || B.UV2.X!=1.)return false;
                const double Edge=(A.Position-B.Position).SizeSquared();
                if(Edge<=1.e-14)continue;
                double& First=Chords.FindOrAdd(A.Position,Edge);
                First=FMath::Min(First,Edge);
                double& Next=Chords.FindOrAdd(B.Position,Edge);
                Next=FMath::Min(Next,Edge);
            }
        }
        for(const int32 I:Rows)
        {
            const double* D=Chords.Find(V[I].Position);
            if(!D)return false;
            // Estimate the mean projected span from a four-sided section.
            V[I].UV2.Y=V[I].Color.R>=77 ? 0. : (4./UE_DOUBLE_PI)*FMath::Sqrt(*D);
        }
        return true;
    }
    // The visible NL01 remnants are triangular tubes. As in
    // nell_lock_guides._sections, Rest V labels the station. Each corner
    // has exactly two same-station neighbours, even on split end caps.
    // Resolve those rings before Extract separates pinned and moving faces.
    static bool FilamentWidths(FProcMeshSection& Section,const TArray<uint8>& Visible)
    {
        auto& V=Section.ProcVertexBuffer;
        const auto& Id=Section.ProcIndexBuffer;
        if(Visible.Num()!=V.Num() || Id.Num()%3)return false;
        TArray<FIntPoint> Adjacent;
        Adjacent.Init(FIntPoint(INDEX_NONE,INDEX_NONE),V.Num());
        auto Add=[&](int32 A,int32 B)
        {
            auto& Pair=Adjacent[A];
            if(Pair.X==B || Pair.Y==B)return true;
            if(Pair.X==INDEX_NONE)Pair.X=B;
            else if(Pair.Y==INDEX_NONE)Pair.Y=B;
            else return false;
            return true;
        };
        for(int32 I=0;I<Id.Num();I+=3)
        {
            if(!Visible[Id[I]] || V[Id[I]].UV2.X!=2.)continue;
            for(int32 J=0;J<3;++J)
            {
                const int32 A=Id[I+J],B=Id[I+(J+1)%3];
                if(!Visible[B] || V[B].UV2.X!=2. || A==B)return false;
                if(FMath::Abs(V[A].UV0.Y-V[B].UV0.Y)<1.e-6 && (!Add(A,B) || !Add(B,A)))return false;
            }
        }
        auto Joined=[&](int32 A,int32 B){return Adjacent[A].X==B || Adjacent[A].Y==B;};
        for(int32 I=0;I<V.Num();++I)
        {
            if(!Visible[I] || V[I].UV2.X!=2.)continue;
            const int32 J=Adjacent[I].X,K=Adjacent[I].Y;
            if(J==INDEX_NONE || K==INDEX_NONE || !Joined(J,K))return false;
            if(I>J || I>K)continue;
            const FVector& A=V[I].Position;
            const FVector& B=V[J].Position;
            const FVector& C=V[K].Position;
            // Mean projected span of a convex cross section, in cm.
            const double D=((A-B).Size()+(B-C).Size()+(C-A).Size())/UE_DOUBLE_PI;
            if(!FMath::IsFinite(D) || D<=0.)return false;
            V[I].UV1=V[J].UV1=V[K].UV1=FVector2D(D,1.);
        }
        return true;
    }

    static TSharedPtr<FOrraFlex> Bind(FOrraLimb& Limb,UMaterialInstanceDynamic*& Hair)
    {
        auto* Mesh=Limb.Mesh;
        FFit Fits[6];
        FOrraFibres::FInput Input;
        if(!Read(Mesh,Fits,Input))
        {
            UE_LOG(LogTemp,Error,TEXT("Nell requires the Night groom and matching bind"));
            return nullptr;
        }
        if(auto* Surface=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Orra/M_YardHair.M_YardHair")))
        {
            auto* Film=UMaterialInstanceDynamic::Create(Surface,Mesh);
            for(int I=0;I<Mesh->GetNumSections();++I)
                if(Mesh->GetMaterial(I)==Hair)Mesh->SetMaterial(I,Film);
            Hair=Film;
        }
        else return nullptr;
        auto Flex=FOrraFlex::BindLimb(TEXT("nell"),Limb);
        for(auto& F:Fits)F.Apply(Mesh,*Flex);
        if(!FOrraNightSurface::Attach(Mesh,*Flex))
            return nullptr;
        const auto* Mouth=Flex->Strips.FindByPredicate([](const auto& Strip)
            { return Strip.Night && Strip.Night->Count==4242; });
        if(!Mouth || !OralChart(*Mesh->GetProcMeshSection(Mouth->Slot),*Mouth->Night))
        {
            UE_LOG(LogTemp,Error,TEXT("Nell requires the NP01 oral and inner corner atlas"));
            return nullptr;
        }
        // The Chestnut mesh contains the original brow and lash geometry.
        // NP01 owns those rows exclusively. Mark them before Extract divides
        // the index buffer. A zero motion channel alone also matches every
        // generated follower, whose unused texture coordinates start at zero.
        const auto* Facial=Flex->Strips.FindByPredicate([&](const auto& Strip)
            { return Strip.Slot==Fits[4].Slot; });
        if(!Facial || !Facial->Night || Facial->Night->Index.Num()!=34234)return nullptr;
        auto& Chestnut=Mesh->GetProcMeshSection(Fits[4].Slot)->ProcVertexBuffer;
        for(const int32 I:Facial->Night->Index)
        {
            if(!Chestnut.IsValidIndex(I) || !Input.Source[0].Visible[I])return nullptr;
            Chestnut[I].UV2.X=1.;
        }
        if(!FacialWidths(*Mesh->GetProcMeshSection(Fits[4].Slot),Facial->Night->Index))
        {
            UE_LOG(LogTemp,Error,TEXT("Nell NP01 facial tube widths require the matching face topology"));
            return nullptr;
        }
        if(!LockCoordinates(Mesh,Fits))
        {
            UE_LOG(LogTemp,Error,TEXT("Nell requires the matching NL01 Chestnut field"));
            return nullptr;
        }
        // BindLimb has consumed UV1.x motion ownership. NP01 brow/lash
        // corners and hidden carriers retain both original coordinates.
        for(int32 L=0;L<2;++L)
            if(!FilamentWidths(*Mesh->GetProcMeshSection(Fits[4+L].Slot),Input.Source[L].Visible))
            {
                UE_LOG(LogTemp,Error,TEXT("ORRA GROOM invalid NL01 ring topology in layer %d"),L);
                return nullptr;
            }
        // The face binding must see the complete original index buffers.
        // Only after that can we hide cage triangles and detach mobile hairs.
        if(Flex->Drapery && Flex->Drapery->InitNight())
        {
            for(auto& Strip:Flex->Strips)
                if(Strip.Slot==Fits[4].Slot || Strip.Slot==Fits[5].Slot)
                    Strip.Bind.Reset(); // only the Night solver moves these vertices
            Flex->Fibres=MakeUnique<FOrraFibres>();
            Flex->Fibres->Install(Mesh,Hair,Input,Fits[4].Slot,Fits[5].Slot,*Flex->Drapery->Night,Fits[0].Slot);
            UE_LOG(LogTemp,Display,TEXT("ORRA GROOM fitted six sections with Night Turn curves"));
        }
        else return nullptr;
        Flex->Tongue=MakeUnique<FOrraTongue>();
        if(!Flex->Tongue->Install(Mesh,LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Orra/M_Tongue.M_Tongue"))))return nullptr;
        Mesh->MarkRenderStateDirty();
        return Flex;
    }
};
