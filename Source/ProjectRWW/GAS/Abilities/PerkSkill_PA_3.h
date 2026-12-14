// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "PerkSkillBase.h"
#include "PerkSkill_PA_3.generated.h"

// PA_3: 파장을 보내고, 범위 안의 적을 쓴 사람에게만 붉게 보여 준다.
// 범위(ScanRange)와 표시 시간(RevealDuration)은 perks.json에서 읽는다.
UCLASS()
class PROJECTRWW_API UGA_PerkSkill_PA_3 : public UGA_PerkSkillBase
{
	GENERATED_BODY()

public:
	// 파장이 1초에 가는 거리 = 탐지 범위 x 이 값. 큐의 파장과 붉은 표시 시점이 같은 값을 쓴다.
	static constexpr float WaveReachScale = 1.25f;

	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;

private:
	// 서버: 범위 안의 다른 캐릭터를 찾아 시전자에게 보여 준다.
	void RevealEnemies(AActor* Caster, float Range, float Duration) const;
};
