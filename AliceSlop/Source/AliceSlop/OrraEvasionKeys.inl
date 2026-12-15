// Actor frame in cm. Freeze the lane at commitment so a change of input
// or the camera crossing the heading cannot switch the receiving boot.
const FVector ActionForward=Evading?S.DodgeFacing.GetSafeNormal2D(1.e-6,Orra::Forward(N.Yaw)):Orra::Forward(N.Yaw);
const FVector ActionRight(-ActionForward.Y,ActionForward.X,0);
const auto EvasionLane=Orra::FEvasionLane::Project(Evading?S.SlipDir:FVector::ZeroVector,ActionForward,ActionRight);
const float SideTravel=EvasionLane.Side;
const float ForeTravel=EvasionLane.Fore;
const float LateralTravel=FMath::Abs(SideTravel);
const float BackTravel=FMath::Max(0.f,-ForeTravel);
const float WorkingSide=EvasionLane.Lead();
const bool FirstFoot=WorkingSide==F;
const float RollSide=WorkingSide;
// The shoulder that meets the deck in a roll, +1 left. The buckler rides the
// left forearm and leaves that palm free, and the sword stays in the right
// hand, so she offers the left shoulder and comes up over the right hip. Only
// a gripped buckler with the sword put away turns it round.
const float RollShoulder=S.YardShieldHeld && !S.YardSwordHeld?-1.f:1.f;
// How much of the roll runs along her own facing, forward or back. A roll
// thrown square to the side turns about her forward axis and has no diagonal.
const float RollDiagonal=ActionRolling?Ease(.2f,.7f,FMath::Abs(ForeTravel)):0.f;
const float EvasionWeight=ActionBound?Ease(0,.115f,EvadeT)*(1-Ease(.86f,1.f,EvadeT)):Evading?Slip:0;
struct FEvasionKey
{
    float Phase, Height, Lead, Transfer, Lean, Twist, Arm, Elbow, Focus;
};
// Height, lead and inter-foot weight transfer in cm. Lean along travel,
// axial turn, arm opposition, forearm bend and gaze lead in degrees.
// First contact precedes peak compression. A turn continues through a
// reversing arm swing, and the head checks the new line before either.
// The loaded leg carries the pelvis until the free leg opens. Counterturn
// checks the arrival while the far elbow still travels through. The vertical
// channel is solved from support duration and launch velocity below.
// The lean is the tilt of the whole column toward travel, pelvis included.
// It peaks as the far leg drives, passes through upright in the air and
// tips the other way as the landing leg reaches out ahead of the hips.
static constexpr FEvasionKey ShortBound[]={
    {0,                         0,   0,   0,  0,  0,   0,15, 0},
    {.065f,                     0,-1.1f, 2.6f,  3, -4,  -7,21,12},
    {Orra::FShortBound::Load,   0,-1.8f, 4.1f, 10,-11, -16,36,18},
    {Orra::FShortBound::Low,    0,-1.3f, 3.2f, 16, -8,  -6,33,17},
    {Orra::FShortBound::Release,0,-.65f,    2, 15, -2,  10,28,15},
    {.46f,                      0, 1.5f, -.6f,  8,  6,  27,24,12},
    {.59f,                      0, 3.2f,-2.8f,  1, 10,  24,22, 8},
    {Orra::FShortBound::Catch,  0, 3.7f,-4.5f, -6, 12,  13,28, 6},
    {Orra::FShortBound::Absorb, 0, 1.4f,-5.7f, -8,  8,  -7,38, 4},
    {.89f,                      0, -.7f,-2.8f, -3, -2, -12,31, 2},
    {.955f,                     0, -.3f, -.6f,  1, -3,  -4,19, 0},
    {1,                         0,   0,   0,  0,  0,   0,15, 0}
};
static constexpr FEvasionKey DoubleDrive[]={
    {0,      0,  0, 0, 0,  0,  0,12, 0},
    {.09f, -10,  0, 4,15, -7, -5,38,14},
    {.19f,  -8,  5, 2,23,-12, 22,48,22},
    {.30f,  -2,  8,-1,18, -5, 35,42,21},
    {.42f,  -8,  5,-4,12,  6,  8,36,17},
    {.49f, -11,  4,-5,16, 10,-13,39,16},
    {.61f,  -5,  6,-2,15,  4,-31,45,15},
    {.71f,  -4,  4, 2, 7, -3,-25,31,11},
    {.774f, -8, -1, 4,-1, -9,-10,36, 8},
    {.831f,-11, -3, 5,-6, -7,  9,42, 4},
    {.934f, -4, -2, 2,-1,  1,  6,25, 1},
    {1,      0,  0, 0, 0,  0,  0,12, 0}
};
// The rolling body stays curled through inversion. The left and right
// boot arcs separate as the leading shoulder unloads and one knee opens.
static constexpr FEvasionKey ShoulderRoll[]={
    {0,      0, 0, 0, 0,  0, 0,12, 0},
    {.09f, -11, 2, 3,14,  7,15,31, 9},
    {.17f, -26, 4,-2,34, 12,25,51,15},
    {.27f, -37, 5,-5,55, 15,16,73,23},
    {.42f, -39, 1,-3,62,  6, 4,87,25},
    {.57f, -38, 0, 2,58, -6,-7,78,19},
    {.66f, -37, 3, 5,49,-14,-9,61,12},
    {.78f, -32, 4, 4,38,-10,-7,40, 7},
    {.85f, -28, 3, 2,28, -5, 6,32, 4},
    {.95f, -22, 1, 1, 7,  3, 4,19, 1},
    {1,    -20, 0, 0, 0,  0, 0,12, 0}
};
// The roll ends in a crouch. She stands through the settle that follows.
// Cubic Hermite. Preserve a continuous velocity between breakdowns,
// with zero slope at reversals and the first and last sample.
auto SampleEvasion=[](const auto& Keys,float Phase)
{
    int K=0;
    const int End=int(sizeof(Keys)/sizeof(Keys[0]))-1;
    while(K+1<End && Keys[K+1].Phase<Phase)++K;
    const auto& A=Keys[K];
    const auto& B=Keys[K+1];
    const float DtKey=B.Phase-A.Phase;
    const float U=FMath::Clamp((Phase-A.Phase)/DtKey,0.f,1.f);
    auto Read=[&](float FEvasionKey::*Member)
    {
        auto Slope=[&](int J)
        {
            if(J==0 || J==End)return 0.f;
            const float D0=(Keys[J].*Member-Keys[J-1].*Member)/(Keys[J].Phase-Keys[J-1].Phase);
            const float D1=(Keys[J+1].*Member-Keys[J].*Member)/(Keys[J+1].Phase-Keys[J].Phase);
            return D0*D1<=0?0.f:2*D0*D1/(D0+D1);
        };
        return FMath::Lerp(A.*Member,B.*Member,U*U*(3-2*U))+
            DtKey*U*(1-U)*((1-U)*Slope(K)-U*Slope(K+1));
    };
    return FEvasionKey{Phase,Read(&FEvasionKey::Height),Read(&FEvasionKey::Lead),
        Read(&FEvasionKey::Transfer),Read(&FEvasionKey::Lean),Read(&FEvasionKey::Twist),
        Read(&FEvasionKey::Arm),Read(&FEvasionKey::Elbow),Read(&FEvasionKey::Focus)};
};
FEvasionKey Evasion=!Evading?FEvasionKey{}:ActionRolling?SampleEvasion(ShoulderRoll,EvadeT):
    ActionBurst?SampleEvasion(DoubleDrive,EvadeT):SampleEvasion(ShortBound,EvadeT);
if(ActionBound)
{
    Evasion.Height=Orra::FShortBound::Compression(EvadeT,S.DodgeTime,FOrraSim::YardGravity,DressLoad);
    // In a retreat the pushing boot is left a stride ahead of the hips.
    // Sit lower through toe-off so that leg can still reach the floor.
    Evasion.Height-=9.f*BackTravel*Ease(Orra::FShortBound::Low-.06f,Orra::FShortBound::Release,EvadeT)*
        (1.f-Ease(Orra::FShortBound::Release,.5f,EvadeT));
}
// She throws herself into a sideways bound from the ribs. Degrees of
// side-bend between pelvis and sternum, toward travel positive, on top of
// the lean. A small wind-up away, the head and ribs leading through the
// push, straight in the air, the pelvis ahead into the landing, then the
// trunk swinging over the landing hip and back.
const float BoundBend=ActionBound?EvasionWeight*Orra::Phrase(EvadeT,{{0,0},{.065f,-3},{.15f,9},{.245f,17},{.335f,16},
    {.46f,7},{.59f,0},{.71f,-4},{.82f,3},{.89f,1},{.955f,-1},{1,0}}):0.f;
const float Gather=ActionRolling?Ease(.10f,.294f,EvadeT)*(1-Ease(.615f,.866f,EvadeT)):0.f;
// Trunk turn toward the leading shoulder, in degrees. It is in place before
// the hand reaches, holds across the back and unwinds over the far hip.
const float RollTwist=RollShoulder*(30.f*Ease(.06f,.24f,EvadeT)*(1.f-Ease(.52f,.70f,EvadeT))-
    7.f*BeatAt(EvadeT,.62f,.76f,.93f));
// The head turns and tips toward the far shoulder while she is gathered.
const float RollTuck=RollShoulder*RollDiagonal*Gather;
// Tucking precedes ground contact. Keep the tread responsible for height
// until turnover has carried the weight onto the folded upper body.
const float RollSupport=ActionRolling?Ease(.20f,.299f,EvadeT)*(1-Ease(.62f,.724f,EvadeT)):0.f;
const float RollUnload=ActionRolling?Ease(.275f,.326f,EvadeT)*(1-Ease(.626f,.712f,EvadeT)):0.f;
const float EvasionLoad=FMath::Clamp(-Evasion.Height/(ActionRolling?39.f:14.f),0.f,1.f);
