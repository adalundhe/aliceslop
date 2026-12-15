// Freeze the live pose for a relight in Blender. One indexed mesh per draw
// section. Keep UVs and the soft complexion mask, including through a blink.
void SavePortrait(const FOrraRig& Rig, FVector Origin, const FString& File,bool HeadOnly=false)
{
    TArray<uint8> Bytes;
    FMemoryWriter Out(Bytes);
    uint32 Version=1;
    Out<<Version;
    for(const auto& Part:Rig.Parts)
    {
        if(HeadOnly && Part.Key!=TEXT("head"))continue;
        const FTransform World=Part.Mesh->GetRelativeTransform();
        for(int Slot=0;Slot<Part.Mesh->GetNumSections();Slot++)
        {
            auto* Section=Part.Mesh->GetProcMeshSection(Slot);
            if(!Section || Section->ProcIndexBuffer.IsEmpty()) continue;
            uint32 Paint=0;
            for(const auto& Entry:Rig.Paints)
                if(Entry.Value==Part.Mesh->GetMaterial(Slot)) Paint=Entry.Key;
            // Night's dedicated material instances are alternate renderings of
            // the same source materials. Preserve Blender's original IDs.
            if(Paint>=3*uint32(Total) && Paint<4*uint32(Total))
                Paint%=uint32(Total);
            uint32 Points=Section->ProcVertexBuffer.Num(), Indices=Section->ProcIndexBuffer.Num();
            ANSICHAR Name[16]={};
            FCStringAnsi::Strncpy(Name,TCHAR_TO_UTF8(*Part.Key),16);
            Out.Serialize(Name,16);
            Out<<Paint<<Points<<Indices;
            for(const auto& Vertex:Section->ProcVertexBuffer)
            {
                const FVector P=(World.TransformPosition(Vertex.Position)-Origin)*.01;
                const FVector N=World.TransformVectorNoScale(Vertex.Normal);
                const FColor C=Vertex.Color;
                float Data[]={float(P.X),float(-P.Y),float(P.Z),float(N.X),float(-N.Y),float(N.Z),
                    float(Vertex.UV0.X),float(1-Vertex.UV0.Y),C.R/255.f,C.G/255.f,C.B/255.f,C.A/255.f};
                Out.Serialize(Data,sizeof(Data));
            }
            Out.Serialize(Section->ProcIndexBuffer.GetData(),Indices*sizeof(uint32));
        }
    }
    if(!FFileHelper::SaveArrayToFile(Bytes,*File))
        UE_LOG(LogTemp,Error,TEXT("Could not save Nell pose to %s"),*File);
}
