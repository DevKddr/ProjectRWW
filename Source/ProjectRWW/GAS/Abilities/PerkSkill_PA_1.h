// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "PerkSkillBase.h"
#include "PerkSkill_PA_1.generated.h"

// PA_1: 바라보는 방향(수평)으로 즉시 돌진한다. 누른 클라이언트가 먼저 움직이고(예측) 서버가 같은 이동을 계산한다.
// 수치(DashDistance, DashDuration)는 장착한 퍽의 perks.json에서 읽는다.
UCLASS()
class PROJECTRWW_API UGA_PerkSkill_PA_1 : public UGA_PerkSkillBase
{
	GENERATED_BODY()

public:
	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;
	virtual void EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled) override;

private:
	// 서버: 원격 클라이언트가 보낸 방향을 받았을 때.
	void HandleDirectionReceived(const FGameplayAbilityTargetDataHandle& Data, FGameplayTag ApplicationTag);

	void StartDash(const FVector& Direction);

	UFUNCTION()
	void HandleDashTimeElapsed();

	FDelegateHandle DirectionDelegateHandle;
};
