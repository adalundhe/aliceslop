TArray<FOrraPiece> Set;
TArray<FVector> Lamps;
TArray<FOrraProp> Props;
TArray<FAnchor> Anchors;
TArray<FOrraEvent> Events;
FVector Checkpoint{}, HookStart{}, HookEnd{}, SlipDir{}, TargetDir{};
int32 Pall=0, Target=-1, TonicCount=4, Caches=0, At=-1, Hook=-1, Combo=0, Deaths=0;
bool Reel=false, GardenWon=false, Filled=false, Valve=false, TrainWon=false, Victory=false;
bool PrevGuard=false, StrikeHeavy=false, StrikeDone=false, Plunge=false, LastWet=false;
float HookLeft=0, HookTime=0, Dash=0, IFrames=0, Parry=0, Stun=0, HurtFlash=0, Strike=0, StrikeTime=0, Held=0, Death=0;
bool Mantle=false;
FVector MantleEntryVelocity{};
float MantleEntryYaw=0, MantleEntryMove=0, MantleEntryTurn=0, MantleRoom=0;
float StepTime=0, Drink=0, Distraction=0, MessageTime=0, ComboLeft=0, LastHit=0;
float StopRate=0;
float Breath=12, Gait=0, AirTime=0, LastNotice=0;
float MaxHealth() const {return 100.f+10.f*Caches;}
bool Irrigated() const {return Filled && Valve;}
bool Arrived() const {return Irrigated() && (Pall==2 || TrainWon);}
FString Message, Area;
void Layout();
bool On(int32 Gate) const;
bool Done(EKind Kind) const;
void Step(FOrraInput I,float Dt);
void MoveHero(const FOrraInput& I,float Dt);
void Refresh(const FOrraInput& I);
void Battle(const FOrraInput& I,float Dt);
void Interact();
void Remember(EMove Type,FVector Dir);
void Burst(FVector P,FLinearColor Tint,const TCHAR* Text);
void Check(FVector P);
void Return();
void Pick(float Yaw,int StepDir);
FMark Objective() const;
FString District(FVector P) const;
int32 Nearest(EKind Kind) const;
float BodyRadius(const FOrraEnemy& E) const;
void Grapple(FVector Where);
FVector RoofCenter() const;
FString UseLabel() const;
int Destination() const;
int32 Arrivals=0;
bool Letter=false;
void Testimony();
float Night=103.f;
float Landing=0, LandingSpeed=0, MoveDrive=0, TurnDrive=0;
float ImpactLeft=0, ImpactForce=0, HitPause=0;
int32 ImpactEnemy=-1, ImpactId=0, ImpactType=0;
FVector Recoil{};
FOrraInput Buffered{};
float EvadeQueue=0;
void Impact(int32 Id, int32 Type, float Force);
void BeginFrame(FOrraInput& I,float& Dt);
int Watch() const {return int(Night/90.f)%4;}
bool Storm() const {return Watch()==1 || Watch()==3;}
float RainStrength() const;
float Sleet(FVector P) const;
float FogBank(FVector P) const;
FVector Breeze(FVector P) const;
float SoundCarry(FVector Source, FVector Listener) const;
FString ClockFace() const;
bool Manifest(const FOrraEnemy& E) const;
bool ShadowTaken() const;
float SplashUntil=0;
FVector SplashAt{};
bool AdvanceWatch=false;

