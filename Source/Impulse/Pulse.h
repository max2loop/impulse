#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/HUD.h"
#include "MatchRules.h"
#include "Pulse.generated.h"

UCLASS()
class APulseState : public AGameStateBase {
 GENERATED_BODY()
public:
 UPROPERTY(Replicated) int32 Blue=0;
 UPROPERTY(Replicated) int32 Orange=0;
 UPROPERTY(Replicated) int32 Rule=0;
 UPROPERTY(Replicated) int32 Result=-1;
 UPROPERTY(Replicated) int32 Site=-1;
 UPROPERTY(Replicated) float Remaining=75;
 UPROPERTY(Replicated) float Progress=0;
 virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& Out) const override;
};

UCLASS()
class APulse : public ACharacter {
 GENERATED_BODY()
public:
 APulse();
 UPROPERTY(VisibleAnywhere) class UCameraComponent* Eye;
 UPROPERTY() TArray<class UStaticMeshComponent*> Pieces;
 UPROPERTY(Replicated) int32 Slot=0;
 UPROPERTY(Replicated) int32 Health=100;
 UPROPERTY(Replicated) int32 Weapon=4;
 UPROPERTY(Replicated) uint32 ShotSerial=0;
 UPROPERTY() USceneComponent* WeaponRoot;
 UPROPERTY() TArray<UStaticMeshComponent*> WeaponParts;
 uint32 SeenShot=0;
 int32 ShownWeapon=-1,TargetWeapon=-1;
 float ShotAge=2.f,EquipAge=.36f;
 bool MovingWeapon=false;
 void AnimateWeapon(float Dt);
 UPROPERTY(Replicated) int32 Money=1000;
 UPROPERTY(Replicated) int32 Owned=48;
 UPROPERTY(Replicated) int32 Ammo=0;
 UPROPERTY(Replicated) int32 Spare=0;
 UPROPERTY(Replicated) float Loading=0;
 UPROPERTY(Replicated) float Shopping=8;
 UPROPERTY(Replicated) int32 LastHit=0;
 UPROPERTY(Replicated) float HitTime=0;
 UPROPERTY(Replicated) bool Bot=false;
 UPROPERTY(Replicated) int32 Frags=0;
 PulseRules::Loadout Kit;
 float DeadTime=0,Phase=0,Think=0;
 FVector Goal=FVector::ZeroVector;
 bool Firing=false,Interacting=false;
 int32 LastSkin=-1;
 virtual void Tick(float Dt) override;
 virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& Out) const override;
 UFUNCTION(Server,Reliable) void Command(int32 Action);
 void Mirror();
 void Fire();
 void Brain(float Dt);
 void ResetAt(bool Fresh);
};

UCLASS()
class APulseMode : public AGameModeBase {
 GENERATED_BODY()
public:
 APulseMode();
 virtual void BeginPlay() override;
 virtual void Tick(float Dt) override;
 virtual void RestartPlayer(AController* Player) override;
 void NewMatch(int32 Rule);
 void Balance();
 float Delay=0;
 bool Started=false;
};

UCLASS()
class APulseHUD : public AHUD {
 GENERATED_BODY()
public:
 virtual void DrawHUD() override;
 FVector2D Origins[10]{},Previous[10]{};
 bool Down[10]{},WasFire=false,WasUse=false;
 float LookSpeed=.15f; // Default touch camera sensitivity.
 bool MenuOpen=true, MenuTouchDown=false;
 bool ShopOpen=false, SettingsOpen=false, HasPlayed=false;
};
