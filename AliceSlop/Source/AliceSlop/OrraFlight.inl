// Distribute compression between ankle, hip and ribs. The sternum starts
// opening while the ankle is still driving off the supporting surface.
const float DriveAhead=Leap.Reach*Leap.Along;
const float BraceDepth=FMath::Lerp(21.f,11.f,Leap.Long)+4.f*WallLoad;
const float CatchWeight=AirPhrase.Absorb*Ease(80.f,595.f,S.LandingSpeed);
const float FollowThrough=AirPhrase.Settle*Ease(80.f,595.f,S.LandingSpeed);
Shift.X+=-5.6f*AirPhrase.Hinge+1.7f*ExtendOff+2.f*DriveAhead*AirPhrase.Suspend-3.2f*CatchWeight;
Shift.Y+=Leap.Across*(2.7f*Preload+3.3f*AirPhrase.Suspend)+1.6f*Leap.Lead*FollowThrough;
Shift.Z+=-BraceDepth*Preload+ToeDrive*(2.6f+5.6f*PairWeight+3.4f*RunningReach)-14.f*CatchWeight;
Shift.Z-=3.f*StandingLaunch*Preload;
// A pointed foot is longer than a flat one. Carry the hips on it, so the
// knees stay long through the rise instead of folding to make room.
Shift.Z+=7.f*PairWeight*PointHold;
// Keep the push leg loaded through the last roll of the foot. Fold into
// the reach before contact, then take the load on the first support.
// Waiting for the ordinary two-foot recovery bottoms out in running flight.
const float GatherRun=RunningReach*(JumpRecovery?0.f:N.Grounded?
    Orra::Phrase(BendT,{{0,0},{.58f,1},{.84f,.58f},{1,.24f}}):
    .24f*(1.f-Ease(0,.14f,FlightPhase)));
const float ReceiveRun=RunningReach*(JumpRecovery?
    Orra::Phrase(LandT,{{0,.72f},{.085f,1.11f},{.145f,1.f},{.25f,.44f},{.43f,0}}):
    .72f*Ease(.56f,1.f,FlightPhase));
Shift.Z-=6.f*GatherRun+17.f*ReceiveRun-13.f*RunningReach*CatchWeight;
Shift.X-=3.f*ReceiveRun+3.f*LongArc.Receive;
Shift.Z-=(LongLeap?4.f*GatherRun:0.f)+6.f*LongArc.Receive;
if(LongLeap && JumpRecovery)
    Shift.Z-=5.f*Orra::Phrase(LandT,{{0,0},{.14f,1},{.32f,.46f},{.55f,0}});
// Leave room for the planted ankle as the hips move past the toes.
// Carry this last bit of extension into the first airborne samples.
if(OpenJump)Shift.Z-=3.2f*S.RestLaunch*Leap.Reach*ToeDrive;
// Separate the whole-body inclination from abdominal flexion. Retain
// forward momentum when the final approach stride leaves the ground.
// Bend from the incoming inclination. A runner already has a forward
// lean, so the supported step must yield to the load instead of adding
// a second full hinge. Retreat still needs the ribs over the pelvis.
// Stride support falls away before takeoff. Keep the inclination from
// carrying speed through that transition, strongest in a forward run.
const double ApproachLean=SupportColumn.Run.Carry.Value*FMath::Max(0.f,DriveAhead);
const double LoadPitch=-18.-6.*FMath::Max(0.f,DriveAhead)-4.*WallLoad-6.5*ApproachLean;
const double CarryPitch=FMath::Max(0.f,DriveAhead)*10.+Leap.Reach*3.;
Torso.Pitch=FMath::Lerp(Torso.Pitch,FMath::Min(LoadPitch,Torso.Pitch-4.),double(AirPhrase.Hinge));
Torso.Pitch-=CarryPitch*(ExtendOff+.72*AirPhrase.Suspend+.39*AirPhrase.Open)+(11.-5.*RunningReach)*FollowThrough;
Torso.Pitch-=4.*GatherRun+15.*ReceiveRun+15.*LongArc.Fold+5.*LongArc.Receive;
Torso.Roll+=Leap.Across*(6.4f*Preload+4.2f*AirPhrase.Suspend-2.3f*AirPhrase.Open);
Torso.Yaw+=(1.f-StandingLaunch)*Leap.Lead*Leap.Reach*(4.7f*Preload-6.1f*AirPhrase.Suspend+3.5f*AirPhrase.Open);
Shift+=FVector(JumpTravel.OffsetX,JumpTravel.OffsetY,0);
Torso+=FRotator(JumpTravel.Pitch,JumpTravel.Twist,JumpTravel.Bank);

// Let the loaded knee keep its depth. Take a little height out of the
// rebound between supports, fading with the stride before the next jump.
const float LegWear=S.Effort.Heavy();
const float UnloadedStride=FMath::Max(0.f,StepWeight-GroundMotion.Compression);
Shift.Z-=1.05f*LegWear*Sprint*(1.f-Sneak)*(1.f-RollCurl)*UnloadedStride;

// Keep the prescribed vault, wall and long-jump contact paths intact.
// During free travel the torso trails the pelvis slightly when tired.
// Yield into the landing first, then return the ribs over the support.
if(!LongLeap && !S.WallSpring && !S.VaultArrival && !DashLanding)
{
    const float Drift=S.Effort.Imbalance()*AirPhrase.Suspend;
    Torso.Roll+=Drift*(2.4f*Leap.Across+.85f*Leap.Lead*Leap.Reach);
    Torso.Yaw-=1.8f*Drift*Leap.Lead*Leap.Reach;
    Shift.Z-=LegWear*(1.85f*CatchWeight+1.15f*FollowThrough);
    Torso.Pitch-=LegWear*(1.3f*CatchWeight+3.1f*FollowThrough);
    Torso.Roll+=1.9f*FollowThrough*S.Effort.Imbalance()*TravelLeg.Lead;
}
