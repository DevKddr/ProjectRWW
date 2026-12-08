// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "PerkSkillBase.h"
#include "PerkSkill_PA_2.generated.h"

// PA_2: 위로 솟구친다. 공중에서도 쓸 수 있다. 누른 클라이언트가 먼저 움직이고(예측) 서버가 같은 이동을 계산한다.
// 방향이 항상 위라서 PA_1처럼 방향을 보낼 필요가 없다. 수치(JumpHeight, JumpDuration)는 perks.json에서 읽는다.
UCLASS()
class PROJECTRWW_API UGA_PerkSkill_PA_2 : public UGA_PerkSkillBase
{
	GENERATED_BODY()

public:
	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;

private:
	UFUNCTION()
	void HandleJumpTimeElapsed();
};
