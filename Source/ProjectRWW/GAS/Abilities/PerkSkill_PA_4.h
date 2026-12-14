// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "PerkSkillBase.h"
#include "PerkSkill_PA_4.generated.h"

// PA_4: 보호막을 얻는다.
// 보호막 양(ShieldAmount)과 지속 시간(ShieldDuration, 0이면 무한)은 perks.json에서 읽는다.
UCLASS()
class PROJECTRWW_API UGA_PerkSkill_PA_4 : public UGA_PerkSkillBase
{
	GENERATED_BODY()

public:
	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;
};
