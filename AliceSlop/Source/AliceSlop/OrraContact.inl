enum class EOrraBody : uint8 { Flesh, Bone, Wood, Metal, Glass, Fabric, Water, Stone, Mist, Paper };
enum class EOrraBlow : uint8 { Slice, Hew, Drop, Claw, Slam, Bell, Steam, Film, Thread, Echo, Rake, Wing };
struct FOrraContact
{
    int32 Serial;
    EOrraBody Body;
    EOrraBlow Blow;
    FVector Point;
    float Force,Time;
    int32 Type;
    static EOrraBody Surface(EKind K)
    {
        switch(K)
        {
            case EKind::Hearse:case EKind::Watch:case EKind::Warden:case EKind::Knell:return EOrraBody::Metal;
            case EKind::Gutter:return EOrraBody::Stone;
            case EKind::Caller:case EKind::Choir:return EOrraBody::Bone;
            case EKind::Mimic:case EKind::Penitent:return EOrraBody::Wood;
            case EKind::Widow:case EKind::Plate:return EOrraBody::Glass;
            case EKind::Drowned:case EKind::Veil:return EOrraBody::Water;
            case EKind::Moth:return EOrraBody::Fabric;
            case EKind::Shade:return EOrraBody::Mist;
            case EKind::Paper:return EOrraBody::Paper;
            default:return EOrraBody::Flesh;
        }
    }
    static EOrraBlow Action(const FOrraEnemy& E)
    {
        switch(E.Kind)
        {
            case EKind::Vesper:return E.Shape==EShape::Line?EOrraBlow::Thread:EOrraBlow::Echo;
            case EKind::Plate:return EOrraBlow::Film;
            case EKind::Paper:return E.Mimic==EMove::Heavy?EOrraBlow::Hew:EOrraBlow::Slice;
            case EKind::Caller:case EKind::Knell:case EKind::Watch:return EOrraBlow::Bell;
            case EKind::Moth:case EKind::Choir:return EOrraBlow::Wing;
            case EKind::Hearse:return E.Shape==EShape::Ring?EOrraBlow::Steam:EOrraBlow::Slam;
            case EKind::Vale:case EKind::Warden:case EKind::Mimic:return EOrraBlow::Slam;
            case EKind::Shade:return EOrraBlow::Echo;
            case EKind::Veil:case EKind::Drowned:case EKind::Sweep:return EOrraBlow::Rake;
            default:return EOrraBlow::Claw;
        }
    }
    static float Resistance(EOrraBody Material)
    {
        switch(Material)
        {
            case EOrraBody::Stone:case EOrraBody::Metal:return 1.f;
            case EOrraBody::Wood:return .81f;
            case EOrraBody::Glass:case EOrraBody::Bone:return .51f;
            case EOrraBody::Paper:return .28f;
            case EOrraBody::Mist:return .02f;
            default:return .16f;
        }
    }
};
