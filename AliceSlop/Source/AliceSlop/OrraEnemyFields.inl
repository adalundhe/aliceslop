// One memory per witness. A report gives a location, never a live target.
float LastSight=-100, SearchUntil=-100, InspectAt=0;
int64 HeardThrough=0;
TArray<FVector> Investigated;
FVector Origin{}, Recoil{}, Approach{};
float LastWalk=-1, TravelStep=.01f;
float Resistance() const
{
    switch(Kind)
    {
        case EKind::Hearse: return 9.f;
        case EKind::Vale: return 6.f;
        case EKind::Widow: return 2.8f;
        case EKind::Warden: return 2.24f;
        case EKind::Gutter: case EKind::Mimic: case EKind::Knell: return 1.65f;
        case EKind::Shade: case EKind::Veil: case EKind::Paper: case EKind::Moth: return .58f;
        case EKind::Crawler: case EKind::Drowned: case EKind::Choir: return .77f;
        default: return 1;
    }
}
int32 Pattern=0;
float ReadyAt=0, RevealUntil=0, CopiedThrough=-100, MimicUntil=0;
bool Connected=false, Guarding=false;
bool BrushPending=false;
EMove Mimic=EMove::Walk;
FVector CopiedStride{};
float BellReadyAt=0, FlankUntil=0;
int32 FlankedAt=-1;
const TCHAR* MoveName() const;
