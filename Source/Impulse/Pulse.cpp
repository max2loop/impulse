#include "Pulse.h"
#include "WeaponArt.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Net/UnrealNetwork.h"
#include "UObject/ConstructorHelpers.h"
#include "Kismet/GameplayStatics.h"
#include "InputCoreTypes.h"
#include "Modules/ModuleManager.h"

IMPLEMENT_PRIMARY_GAME_MODULE(FDefaultGameModuleImpl, Impulse, "Impulse");

namespace Tower {
#include "Routes.inl"
static_assert(sizeof(Grid)==4625,"unexpected routing data");
const FVector Starts[]={{750,4250,200},{4650,-1450,200},{550,4050,200},{4450,-1550,200}};
const FVector Sites[]={{1165,2155,100},{4235,3825,100}};
const TCHAR* Names[]={TEXT("Пистолет"),TEXT("Дробовик"),TEXT("Автомат"),TEXT("Винтовка"),TEXT("Лук"),TEXT("Нож")};
const TCHAR* Rules[]={TEXT("Дуэль"),TEXT("Закладка"),TEXT("2 на 2"),TEXT("Бой насмерть"),TEXT("Командный бой")};
int Side(const APulse* P,int Rule){return Rule==3?P->Slot:P->Slot%2;}
FVector Next(FVector A,FVector B){
 auto Cell=[](FVector V){return FMath::Clamp(FMath::FloorToInt(V.X/100)+16,1,66)+68*FMath::Clamp(FMath::FloorToInt(V.Y/100)+20,1,66);};
 int Start=Cell(A),End=Cell(B);
 if(Start==End)return B;
 TArray<int32> Prev,Queue;
 Prev.Init(-1,4624);Queue.Add(Start);Prev[Start]=Start;
 int Best=Start,Dist=100000;
 for(int i=0;i<Queue.Num();i++){
    int V=Queue[i],D=FMath::Abs(V%68-End%68)+FMath::Abs(V/68-End/68);
    if(D<Dist){Best=V;Dist=D;}
    if(V==End)break;
    for(int K:{V-68,V+68,V-1,V+1})if(K>=0&&K<4624&&Grid[K]=='.'&&Prev[K]<0){Prev[K]=V;Queue.Add(K);}
 }
 if(Best==Start)return B;
 while(Prev[Best]!=Start)Best=Prev[Best];
 return FVector((Best%68-16)*100+50,(Best/68-20)*100+50,A.Z);
}
}
void APulseState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const{
 Super::GetLifetimeReplicatedProps(OutLifetimeProps);
 DOREPLIFETIME(APulseState,Blue);DOREPLIFETIME(APulseState,Orange);DOREPLIFETIME(APulseState,Rule);
 DOREPLIFETIME(APulseState,Result);DOREPLIFETIME(APulseState,Site);DOREPLIFETIME(APulseState,Remaining);DOREPLIFETIME(APulseState,Progress);
}
void APulse::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const{
 Super::GetLifetimeReplicatedProps(OutLifetimeProps);
 DOREPLIFETIME(APulse,Slot);DOREPLIFETIME(APulse,Health);DOREPLIFETIME(APulse,Weapon);DOREPLIFETIME(APulse,ShotSerial);
 DOREPLIFETIME(APulse,Money);DOREPLIFETIME(APulse,Owned);DOREPLIFETIME(APulse,Ammo);
 DOREPLIFETIME(APulse,Spare);DOREPLIFETIME(APulse,Loading);DOREPLIFETIME(APulse,Shopping);
 DOREPLIFETIME(APulse,LastHit);DOREPLIFETIME(APulse,HitTime);DOREPLIFETIME(APulse,Bot);DOREPLIFETIME(APulse,Frags);
}
APulse::APulse(){
 PrimaryActorTick.bCanEverTick=true;
 bReplicates=true;bUseControllerRotationYaw=true;
 GetCapsuleComponent()->InitCapsuleSize(34,90);
 GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Visibility,ECR_Block);
 auto* Move=GetCharacterMovement();
 Move->MaxWalkSpeed=440;Move->JumpZVelocity=470;Move->AirControl=.48f;Move->bRunPhysicsWithNoController=true;
 Eye=CreateDefaultSubobject<UCameraComponent>(TEXT("Eye"));
 Eye->SetupAttachment(GetCapsuleComponent());Eye->SetRelativeLocation(FVector(0,0,66));Eye->bUsePawnControlRotation=true;
 static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
 auto Part=[&](FVector Pos,FVector Scale,bool Local=false){
    auto* C=CreateDefaultSubobject<UStaticMeshComponent>(*FString::Printf(TEXT("Shell%d"),Pieces.Num()));
    if(Local)C->SetupAttachment(Eye);else C->SetupAttachment(GetCapsuleComponent());
    C->SetRelativeLocation(Pos);C->SetRelativeScale3D(Scale/100);
    C->SetStaticMesh(Cube.Object);C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    C->SetOwnerNoSee(!Local);C->SetOnlyOwnerSee(Local);C->SetCastShadow(!Local);Pieces.Add(C);
 };
 Part({0,0,11},{32,42,62});Part({0,0,64},{35,38,34});Part({18,0,65},{4,32,12});
 for(int S:{-1,1})Part({0,12.*S,-55},{22,18,65});
 for(int S:{-1,1})Part({17,28.*S,16},{52,13,16});
 WeaponRoot=CreateDefaultSubobject<USceneComponent>(TEXT("WeaponPivot"));
 WeaponRoot->SetupAttachment(GetCapsuleComponent());
 for(int32 i=0;i<PulseArt::Capacity;++i){
    auto* C=CreateDefaultSubobject<UStaticMeshComponent>(*FString::Printf(TEXT("WeaponBlock%d"),i));
    C->SetupAttachment(WeaponRoot);
    C->SetStaticMesh(Cube.Object);
    C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    C->SetGenerateOverlapEvents(false);
    C->SetCastShadow(false);
    C->SetVisibility(false);
    WeaponParts.Add(C);
 }
}
void APulse::AnimateWeapon(float Dt){
 using namespace PulseArt;
 if(GetNetMode()==NM_DedicatedServer||!Health||Weapon<0||Weapon>=6)return;
 const bool FirstPerson=IsLocallyControlled()&&!Bot;
 USceneComponent* Parent=FirstPerson?static_cast<USceneComponent*>(Eye):static_cast<USceneComponent*>(GetCapsuleComponent());
 const bool Reattach=WeaponRoot->GetAttachParent()!=Parent;
 if(Reattach)WeaponRoot->AttachToComponent(Parent,FAttachmentTransformRules::SnapToTargetNotIncludingScale);
 bool Changed=ShownWeapon<0;
 if(Changed)ShownWeapon=Weapon;
 if(TargetWeapon!=Weapon){
    TargetWeapon=Weapon;
    EquipAge=Changed?.36f:0.f;
    ShotAge=2.f;
 }
 EquipAge=FMath::Min(.36f,EquipAge+Dt);
 ShotAge=FMath::Min(2.f,ShotAge+Dt);
 if(SeenShot!=ShotSerial){
    SeenShot=ShotSerial;ShotAge=.025f;EquipAge=.36f;
 }
 if(ShownWeapon!=Weapon&&EquipAge>=.18f){ShownWeapon=Weapon;Changed=true;}
 if(!Changed&&!Reattach&&EquipAge>=.36f&&ShotAge>=1.15f&&Loading<=0&&!MovingWeapon)return;
 MovingWeapon=EquipAge<.36f||ShotAge<1.15f||Loading>0;
 const int Id=ShownWeapon;
 const Pose A=Sample(Id,ShotAge,Loading,EquipAge);
 const float Slash=Id==5?A.kick:0.f;
 const float Recoil=Id==5?0.f:A.kick*(Id==2?.48f:Id==1?1.4f:1.f);
 FVector Pos=FirstPerson?FVector(37,14,-15):FVector(38,19,21);
 if(Id==4)Pos+=FVector(6,0,2);
 Pos+=FVector(9*Slash-3*Recoil,-13*Slash-4*A.tilt,4*Slash+2*A.tilt-22*A.drop);
 FRotator Rot((Id==5?19.:0.)+7*Recoil-48*A.drop+13*A.tilt-28*Slash,
              (FirstPerson?-6.:0.)-44*Slash+10*A.tilt,(Id==4?-9.:0.)+39*A.tilt+20*A.drop);
 WeaponRoot->SetRelativeLocationAndRotation(Pos,Rot);
 const Shape& Model=Models[Id];
 const FVector Palette[]={{.085,.14,.21},{.025,.04,.055},{.32,.42,.52},{1,.215,.025},{.02,.92,1},{.8,.92,1},{1,.72,.15}};
 for(int32 i=0;i<WeaponParts.Num();++i){
    auto* C=WeaponParts[i];
    if(i>=Model.count){if(Changed)C->SetVisibility(false);continue;}
    const auto& B=Model.parts[i];
    if(Changed){
       C->SetVectorParameterValueOnMaterials(TEXT("Color"),Palette[B.paint]);
       C->SetRelativeScale3D(FVector(B.length,B.width,B.height)/100.);
       C->SetVisibility(true);
    }
    if(!Changed&&B.motion==Fixed)continue;
    FVector Offset(B.x,B.y,B.z);
    switch(B.motion){
      case Clip: Offset.Z-=12*A.clip;Offset.X-=4*A.clip;break;
      case Pump: Offset.X-=5*A.cycle;break;
      case Slide: Offset.X-=2*A.kick;break;
      case Bolt: Offset.X-=6*A.cycle;break;
      case Spark: C->SetVisibility(ShotAge<.085f);break;
      case Arrow: C->SetVisibility(ShotAge>.48f);Offset.X+=10*A.cycle;break;
      default: break;
    }
    C->SetRelativeLocationAndRotation(Offset,FRotator(B.pitch,0,0));
 }
}
void APulse::Mirror(){
 Health=Kit.hp;Weapon=Kit.active;Owned=Kit.mask;Money=Kit.credits;Loading=Kit.reload;
 Ammo=Weapon<4?Kit.ammo[Weapon]:0;Spare=Weapon<4?Kit.reserve[Weapon]:0;
}
void APulse::ResetAt(bool Fresh){
 if(Fresh){Kit=PulseRules::Loadout{};Frags=0;}
 Kit.Spawn(Kit.hp>0);Mirror();
 Shopping=8;DeadTime=HitTime=Think=0;Firing=Interacting=false;
 SetActorEnableCollision(true);SetActorHiddenInGame(false);GetCharacterMovement()->SetMovementMode(MOVE_Walking);
 GetCharacterMovement()->StopMovementImmediately();
 FVector P=Tower::Starts[Slot%4];FRotator R(0,Slot%2?135:-65,0);
 SetActorLocationAndRotation(P,R,false,nullptr,ETeleportType::TeleportPhysics);
 if(Controller){Controller->SetControlRotation(R);if(auto* LocalPC=Cast<APlayerController>(Controller))LocalPC->ClientSetRotation(R,true);}
 Goal=P;ForceNetUpdate();
}
void APulse::Command_Implementation(int32 Action){
 auto* S=GetWorld()->GetGameState<APulseState>();if(!S)return;
 if(Action>=20&&Action<=24&&Slot==0){
    if(auto* M=GetWorld()->GetAuthGameMode<APulseMode>())M->NewMatch(Action-20);
    return;
 }
 if(!Health||S->Result!=-1)return;
 if(Action>=0&&Action<6)Kit.Select(Action,Shopping>0);
 if(Action==6)Kit.Reload();
 if(Action==7)Firing=true;
 if(Action==8)Firing=false;
 if(Action==9)Interacting=true;
 if(Action==10)Interacting=false;
 Mirror();
}
void APulse::Fire(){
 auto* S=GetWorld()->GetGameState<APulseState>();
 if(!S||!Kit.Use())return;
 ++ShotSerial;ForceNetUpdate();
 const auto Item=PulseRules::Items[Weapon];
 FVector Start=GetActorLocation()+FVector(0,0,66);
 FVector Dir=Controller?Controller->GetControlRotation().Vector():GetActorForwardVector();
 FCollisionQueryParams Query;Query.AddIgnoredActor(this);
 for(int i=0;i<(Weapon==1?7:1);i++){
    FVector Ray=Weapon==1?FMath::VRandCone(Dir,.067f):Dir;
    FHitResult Hit;
    if(!GetWorld()->LineTraceSingleByChannel(Hit,Start,Start+Ray*(Weapon==5?185.:15000.),ECC_Visibility,Query))continue;
    auto* Other=Cast<APulse>(Hit.GetActor());
    if(!Other||!Other->Health||Tower::Side(this,S->Rule)==Tower::Side(Other,S->Rule))continue;
    int Amount=FMath::Min(Other->Health,Item.power*(Hit.ImpactPoint.Z>Other->GetActorLocation().Z+46?2:1));
    Other->Kit.hp-=Amount;Other->Mirror();LastHit=Amount;HitTime=.65f;
    if(!Other->Health){
        ++Frags; Other->DeadTime=2;Other->SetActorEnableCollision(false);
        Other->SetActorHiddenInGame(true);Other->GetCharacterMovement()->DisableMovement();
        if(S->Rule==4){if(Slot%2)++S->Orange;else ++S->Blue;}
    }
 }
 Mirror();
}
void APulse::Brain(float Dt){
 Think-=Dt;
 if(Think<=0){
    Think=.18f;APulse* Target=nullptr;double Best=1.e20;
    auto* S=GetWorld()->GetGameState<APulseState>();if(!S)return;
    const FVector P=GetActorLocation();Firing=Interacting=false;
    for(TActorIterator<APulse> It(GetWorld());It;++It){
        if(!It->Health||Tower::Side(*It,S->Rule)==Tower::Side(this,S->Rule))continue;
        double D=FVector::DistSquared(P,It->GetActorLocation());if(D<Best){Target=*It;Best=D;}
    }
    FVector Dest=Target?Target->GetActorLocation():P;
    if(Target){
        FHitResult H;FCollisionQueryParams Q;Q.AddIgnoredActor(this);
        FVector Offset(0,0,66);
        GetWorld()->LineTraceSingleByChannel(H,P+Offset,Dest+Offset,ECC_Visibility,Q);
        Firing=H.GetActor()==Target&&Best<1800.*1800.;
        if(Firing)SetActorRotation((Dest-P).GetSafeNormal2D().Rotation());
    }
    if(S->Rule==1&&Slot%2==(S->Site<0?0:1)){
        Dest=Tower::Sites[S->Site<0?1:S->Site];
        Interacting=FVector::Dist2D(P,Dest)<155.;
    }
    Goal=Interacting||(Firing&&Best<500.*500.)?P:Tower::Next(P,Dest);
 }
 FVector V=Goal-GetActorLocation();
 if(V.Size2D()>18){
    if(!Firing)SetActorRotation(V.GetSafeNormal2D().Rotation());
    AddMovementInput(V.GetSafeNormal2D(),.55f,true);
 }
}
void APulse::Tick(float Dt){
 Super::Tick(Dt);
 auto* S=GetWorld()->GetGameState<APulseState>();if(!S)return;
 if(HasAuthority()&&S->Result==-1){
    if(!Health){
        if(S->Rule>=3&&(DeadTime-=Dt)<=0)ResetAt(false);
        return;
    }
    Shopping=FMath::Max(0.f,Shopping-Dt);HitTime=FMath::Max(0.f,HitTime-Dt);
    Kit.Tick(Dt);Mirror();if(Bot)Brain(Dt);
    if(Firing)Fire();
    if(GetActorLocation().Z < -500)ResetAt(false);
 }
 if(LastSkin!=Slot){
    LastSkin=Slot;
    for(int i=0;i<Pieces.Num();++i){
        FLinearColor Tint=Slot%2?FLinearColor(1,.19,.04):FLinearColor(.04,.44,1);
        Pieces[i]->SetVectorParameterValueOnMaterials(TEXT("Color"),i==2?FVector(.04,.05,.09):FVector(Tint.R,Tint.G,Tint.B));
    }
 }
 Phase+=Dt*GetVelocity().Size2D()*.026;
 const float Swing=FMath::Sin(Phase)*FMath::Min(30.f,float(GetVelocity().Size2D())*.1f);
 Pieces[3]->SetRelativeRotation(FRotator(Swing,0,0));Pieces[4]->SetRelativeRotation(FRotator(-Swing,0,0));
 AnimateWeapon(Dt);
}
APulseMode::APulseMode(){
 PrimaryActorTick.bCanEverTick=true;PrimaryActorTick.bStartWithTickEnabled=true;
 DefaultPawnClass=APulse::StaticClass();HUDClass=APulseHUD::StaticClass();GameStateClass=APulseState::StaticClass();
}
void APulseMode::RestartPlayer(AController* Player){
 if(!Player||Player->GetPawn())return;
 bool Taken[4]={};
 for(TActorIterator<APulse> P(GetWorld());P;++P)if(!P->Bot)Taken[P->Slot%4]=true;
 int Id=0;while(Id<4&&Taken[Id])++Id;if(Id==4)return;
 for(TActorIterator<APulse> P(GetWorld());P;++P)if(P->Bot&&P->Slot==Id)P->Destroy();
 RestartPlayerAtTransform(Player,FTransform(FRotator::ZeroRotator,Tower::Starts[Id]));
 if(auto* P=Cast<APulse>(Player->GetPawn())){P->Slot=Id;P->ResetAt(true);}
 if(Started&&Id>=2&&GetWorld()->GetGameState<APulseState>()->Rule==0)NewMatch(2);
}
void APulseMode::BeginPlay(){Super::BeginPlay();Started=true;NewMatch(0);}
void APulseMode::Balance(){
 auto* S=GetWorld()->GetGameState<APulseState>();
 bool Used[4]={};int Count=S->Rule==0?2:4;
 for(TActorIterator<APulse> P(GetWorld());P;++P){
    if(P->Bot&&P->Slot>=Count)P->Destroy();
    else Used[P->Slot%4]=true;
 }
 for(int i=0;i<Count;i++)if(!Used[i]){
    FActorSpawnParameters Args;Args.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    if(auto* P=GetWorld()->SpawnActor<APulse>(APulse::StaticClass(),Tower::Starts[i],FRotator::ZeroRotator,Args)){
        P->Bot=true;P->Slot=i;P->ResetAt(true);
    }
 }
}
void APulseMode::NewMatch(int32 Rule){
 auto* S=GetWorld()->GetGameState<APulseState>();if(!S)return;
 if(Rule==0&&GetNumPlayers()>2)Rule=2;
 S->Rule=Rule;S->Blue=S->Orange=0;S->Site=S->Result=-1;S->Progress=0;
 S->Remaining=Rule>=3?120:(Rule==1?65:(Rule==2?90:75));Delay=0;
 Balance();for(TActorIterator<APulse> P(GetWorld());P;++P)P->ResetAt(true);
}
void APulseMode::Tick(float Dt){
 Super::Tick(Dt);auto* S=GetWorld()->GetGameState<APulseState>();if(!Started||!S)return;
 if(S->Result!=-1){
    if((Delay-=Dt)>0)return;
    if(S->Rule>=3||FMath::Max(S->Blue,S->Orange)>=5){NewMatch(S->Rule);return;}
    S->Remaining=S->Rule==1?65:(S->Rule==2?90:75);
    for(TActorIterator<APulse> P(GetWorld());P;++P){
        P->Kit.Result(P->Slot%2==S->Result);P->ResetAt(false);
    }
    S->Result=S->Site=-1;S->Progress=0;return;
 }
 S->Remaining-=Dt;
 int Alive[2]={},Winner=-1,Action=-1,Best=-1,Leader=-1;
 for(TActorIterator<APulse> P(GetWorld());P;++P){
    if(P->Frags>Best){Best=P->Frags;Leader=P->Slot;}else if(P->Frags==Best)Leader=4;
    if(!P->Health)continue;
    ++Alive[P->Slot%2];
    if(S->Rule==1&&P->Interacting&&P->Slot%2==(S->Site<0?0:1))
      for(int i=0;i<2;++i)if((S->Site<0||S->Site==i)&&FVector::Dist(P->GetActorLocation(),Tower::Sites[i])<210.)Action=i;
 }
 if(S->Rule==1){
    S->Progress=Action<0?0:S->Progress+Dt;
    if(S->Progress>=2){
        if(S->Site<0){S->Site=Action;S->Remaining=25;}else Winner=1;
        S->Progress=0;
    }
 }
 if(S->Rule<3){
    if(!Alive[1])Winner=0;
    else if(!Alive[0]&&S->Site<0)Winner=1;
    else if(S->Remaining<=0)Winner=S->Rule==1?(S->Site<0?1:0):(Alive[0]==Alive[1]?4:(Alive[0]>Alive[1]?0:1));
 }else if(S->Remaining<=0)Winner=S->Rule==3?Leader:(S->Blue==S->Orange?4:(S->Blue>S->Orange?0:1));
 if(Winner>=0){
    S->Result=Winner;Delay=4;
    if(S->Rule<3){if(Winner==0)++S->Blue;if(Winner==1)++S->Orange;}
 }
}
void APulseHUD::DrawHUD(){
 Super::DrawHUD();
 auto* PC=GetOwningPlayerController();
 auto* P=PC?Cast<APulse>(PC->GetPawn()):nullptr;
 auto* S=GetWorld()->GetGameState<APulseState>();
 if(!P||!S||!Canvas)return;
 const float W=Canvas->SizeX,H=Canvas->SizeY,K=FMath::Min(W/1280.f,H/720.f);
 const FLinearColor White=FLinearColor::White,Cyan(.1,.92,1),Panel(.01,.025,.06,.82),Amber(1,.38,.06);
 auto Label=[&](FString T,float X,float Y,float Scale,FLinearColor C){
    DrawText(T,C,X*W,Y*H,GEngine->GetMediumFont(),Scale*K);
 };
 auto Button=[&](FString T,float X,float Y,float Width,float Height,FLinearColor C){
    DrawRect(Panel,X*W,Y*H,Width*W,Height*H);
    DrawRect(C,X*W,Y*H,3*K,Height*H);Label(T,X+.009f,Y+.012f,1.15f,C);
 };
 // Menu input is independent of the gameplay HUD.
 bool MenuTouch=false, MenuPressed=false;
 for(int i=0;i<10;i++){
    float X=0,Y=0; bool Press=false;
    PC->GetInputTouchState(static_cast<ETouchIndex::Type>(i),X,Y,Press);
    MenuTouch |= Press;
    if(Press && !MenuTouchDown){
       const float U=X/W,T=Y/H;
       MenuPressed |= MenuOpen ? (U>=.35f&&U<=.65f&&T>=.48f&&T<=.61f) : (U>=.01f&&U<=.13f&&T>=.19f&&T<=.27f);
    }
 }
 MenuTouchDown=MenuTouch;
 if(PC->WasInputKeyJustPressed(EKeys::Escape)||MenuPressed){
    MenuOpen=!MenuOpen;
    for(int i=0;i<10;i++)Down[i]=false;
    return;
 }
 if(MenuOpen){
    DrawRect(FLinearColor(.01f,.025f,.06f,.94f),0,0,W,H);
    Label(TEXT("IMPULSE"),.39f,.30f,3.f,Cyan);
    Button(TEXT("Играть / Продолжить"),.35f,.48f,.30f,.13f,Cyan);
    return;
 }
 Button(TEXT("Меню"),.01f,.19f,.12f,.08f,Cyan);
 DrawRect(Panel,.32*W,.02*H,.36*W,.065*H);
 Label(FString::Printf(TEXT("%s    %d : %d     %02d:%02d"),Tower::Rules[S->Rule],S->Blue,S->Orange,
    FMath::Max(0,int(S->Remaining)/60),FMath::Max(0,int(S->Remaining)%60)),.34,.032,1.55,White);
 Label(FString::Printf(TEXT("HP %d    %d кр.    +%d"),P->Health,P->Money,P->Frags),.035,.035,1.35,White);
 DrawRect(Panel,.035*W,.078*H,.21*W,10*K);
 DrawRect(Cyan,.035*W,.078*H,.0021*W*P->Health,10*K);
 DrawRect(White,W*.5-7*K,H*.5-K,14*K,2*K);DrawRect(White,W*.5-K,H*.5-7*K,2*K,14*K);
 if(P->HitTime>0)Label(FString::Printf(TEXT("−%d"),P->LastHit),.516,.455,1.4,Amber);
 if(GetNetMode()==NM_Standalone)Button(TEXT("LAN"),.75,.115,.09,.062,Cyan);
 if(P->Slot==0)for(int i=0;i<5;i++)Button(Tower::Rules[i],.01+i*.145,.115,.14,.062,i==S->Rule?Cyan:White);
 Button(TEXT("−"),.86,.03,.05,.07,White);Button(TEXT("+"),.92,.03,.05,.07,White);
 Label(FString::Printf(TEXT("%.2f"),LookSpeed),.79,.04,1.1,Cyan);
 if(P->Shopping>0)Label(FString::Printf(TEXT("МАГАЗИН  %.0f"),P->Shopping),.30,.84,1.2,Cyan);
 for(int i=0;i<6;i++){
    bool Have=(P->Owned&(1<<i))!=0;
    if(Have||P->Shopping>0)Button(Have?FString(Tower::Names[i]):FString::Printf(TEXT("%s %d"),Tower::Names[i],PulseRules::Items[i].price),
        .015+i*.16,.90,.155,.078,i==P->Weapon?Cyan:Have?White:Amber);
 }
 if(P->Weapon<4)Label(P->Loading>0?FString::Printf(TEXT("%.1f с"),P->Loading):FString::Printf(TEXT("%d / %d"),P->Ammo,P->Spare),.68,.78,1.5,White);
 Button(TEXT("Прыжок"),.85,.40,.13,.09,White);
 Button(TEXT("Импульс"),.82,.54,.16,.18,Amber);Button(TEXT("Зарядить"),.82,.75,.16,.1,White);
 if(S->Rule==1){
    Button(S->Site<0?TEXT("Заложить"):TEXT("Снять"),.65,.59,.15,.1,Cyan);
    DrawRect(Cyan,.65*W,.69*H,.075*W*FMath::Min(2.f,S->Progress),6*K);
    for(int i=0;i<2;i++){
        FVector Mark=Project(Tower::Sites[i]+FVector(0,0,170));
        if(Mark.Z>0)Label(i?TEXT("B"):TEXT("A"),Mark.X/W,Mark.Y/H,2.1,i?Cyan:Amber);
    }
 }
 if(!P->Health)Label(S->Rule>=3?TEXT("Возрождение…"):TEXT("Ожидание нового раунда"),.38,.36,1.5,White);
 if(S->Result>=0)Button(S->Result==4?TEXT("Ничья"):Tower::Side(P,S->Rule)==S->Result?TEXT("Победа"):TEXT("Поражение"),.4,.24,.2,.1,Cyan);
 auto Key=[&](FKey X){return PC->IsInputKeyDown(X);};
 auto Tap=[&](FKey X){return PC->WasInputKeyJustPressed(X);};
 float DX=0,DY=0;PC->GetInputMouseDelta(DX,DY);
 float Forward=float(Key(EKeys::W))-Key(EKeys::S),Right=float(Key(EKeys::D))-Key(EKeys::A);
 bool FireHeld=Key(EKeys::LeftMouseButton),UseHeld=Key(EKeys::E);
 bool JumpNow=Tap(EKeys::SpaceBar);
 const FKey Numbers[]={EKeys::One,EKeys::Two,EKeys::Three,EKeys::Four,EKeys::Five,EKeys::Six};
 const FKey Modes[]={EKeys::F1,EKeys::F2,EKeys::F3,EKeys::F4,EKeys::F5};
 for(int i=0;i<6;i++)if(Tap(Numbers[i]))P->Command(i);
 if(P->Slot==0)for(int i=0;i<5;i++)if(Tap(Modes[i]))P->Command(20+i);
 bool HostNow=Tap(EKeys::L);
 if(Tap(EKeys::R))P->Command(6);
 float JX=.15f*W,JY=.69f*H;
 for(int i=0;i<10;i++){
    float X=0,Y=0;bool Press=false;
    PC->GetInputTouchState(static_cast<ETouchIndex::Type>(i),X,Y,Press);
    if(!Press){Down[i]=false;continue;}
    const FVector2D V(X,Y);bool First=!Down[i];
    if(First){Origins[i]=Previous[i]=V;Down[i]=true;}
    const float U=Origins[i].X/W,T=Origins[i].Y/H;
    auto Within=[&](float L,float Top,float Width,float Height){return U>=L&&U<L+Width&&T>=Top&&T<Top+Height;};
    if(T>=.9f){if(First&&U>=.015&&U<.975)P->Command(int((U-.015)/.16));}
    else if(P->Slot==0&&Within(.01,.115,.725,.062)){if(First)P->Command(20+FMath::Clamp(int((U-.01)/.145),0,4));}
    else if(Within(.75,.115,.09,.062))HostNow|=First;
    else if(Within(.86,.03,.11,.07)){if(First)LookSpeed=FMath::Clamp(LookSpeed+(U<.92?-.025f:.025f),.025f,.6f);}
    else if(Within(.85,.4,.13,.09))JumpNow|=First;
    else if(Within(.82,.54,.16,.18))FireHeld=true;
    else if(Within(.82,.75,.16,.1)){if(First)P->Command(6);}
    else if(S->Rule==1&&Within(.65,.59,.15,.1))UseHeld=true;
    else if(U<.36&&T>.35){
        FVector2D D=(V-Origins[i])/(100*K);if(D.SizeSquared()>1)D.Normalize();
        Forward-=D.Y;Right+=D.X;JX+=D.X*58*K;JY+=D.Y*58*K;
    }else{DX+=(V.X-Previous[i].X)/K;DY-=(V.Y-Previous[i].Y)/K;}
    Previous[i]=V;
 }
 DrawRect(Panel,.15*W-72*K,.69*H-72*K,144*K,144*K);
 DrawRect(Cyan,JX-16*K,JY-16*K,32*K,32*K);
 if(HostNow&&GetNetMode()==NM_Standalone){UGameplayStatics::OpenLevel(this,FName(TEXT("/Game/Level/proto")),true,TEXT("listen"));return;}
 if(FireHeld!=WasFire){P->Command(FireHeld?7:8);WasFire=FireHeld;}
 if(UseHeld!=WasUse){P->Command(UseHeld?9:10);WasUse=UseHeld;}
 if(!P->Health||S->Result!=-1)return;
 FRotator R=PC->GetControlRotation();
 R.Yaw+=DX*LookSpeed;R.Pitch=FMath::Clamp(FRotator::NormalizeAxis(R.Pitch)+DY*LookSpeed,-86.,86.);
 PC->SetControlRotation(R);
 P->AddMovementInput(FRotator(0,R.Yaw,0).Vector(),Forward);
 P->AddMovementInput(FRotator(0,R.Yaw+90,0).Vector(),Right);
 if(JumpNow)P->Jump();else P->StopJumping();
}
