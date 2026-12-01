// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Abilities/GameplayAbility.h"
#include "PerkSkill_PA_1.generated.h"

struct FPerkData;

// PA_1: 바라보는 방향(수평)으로 즉시 돌진한다. 누른 클라이언트가 먼저 움직이고(예측) 서버가 같은 이동을 계산한다.
// 수치(cooldown, manaCost, DashDistance, DashDuration)는 장착한 퍽의 perks.json에서 읽는다.
UCLASS()
class PROJECTRWW_API UGA_PerkSkill_PA_1 : public UGameplayAbility
{
	GENERATED_BODY()

public:
	UGA_PerkSkill_PA_1();

	virtual bool CanActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayTagContainer* SourceTags = nullptr, const FGameplayTagContainer* TargetTags = nullptr,
		FGameplayTagContainer* OptionalRelevantTags = nullptr) const override;
	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;
	virtual void EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled) override;

	virtual const FGameplayTagContainer* GetCooldownTags() const override;
	virtual void ApplyCooldown(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo) const override;
	virtual bool CheckCost(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		FGameplayTagContainer* OptionalRelevantTags = nullptr) const override;
	virtual void ApplyCost(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo) const override;

private:
	bool FindPerkData(const FGameplayAbilityActorInfo* ActorInfo, FPerkData& OutData) const;

	// 서버: 원격 클라이언트가 보낸 방향을 받았을 때.
	void HandleDirectionReceived(const FGameplayAbilityTargetDataHandle& Data, FGameplayTag ApplicationTag);

	void StartDash(const FVector& Direction);

	UFUNCTION()
	void HandleDashTimeElapsed();

	FDelegateHandle DirectionDelegateHandle;
	FGameplayTagContainer CooldownTags;
};
