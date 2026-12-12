// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "PerkSkillBase.h"
#include "PerkSkill_PA_3.generated.h"

// PA_3: 주변을 훑는 탐지 파장. 지금은 연출 큐만 보낸다. 서버의 적 탐지는 다음 단계에서 추가한다.
// 범위(ScanRange)는 perks.json에서 읽는다.
UCLASS()
class PROJECTRWW_API UGA_PerkSkill_PA_3 : public UGA_PerkSkillBase
{
	GENERATED_BODY()

public:
	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;
};
