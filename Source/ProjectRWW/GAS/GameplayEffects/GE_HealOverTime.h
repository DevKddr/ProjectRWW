// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameplayEffect.h"
#include "GE_HealOverTime.generated.h"

// 시간제 회복: 지속시간 동안 1초마다 틱당 회복량(SetByCaller Data.Heal)을 체력에 더한다.
// 지속시간은 SetByCaller(Data.Heal.Duration). 체력 재생(GE_HealthRegen)과 달리 피격 직후에도 멈추지 않는다.
UCLASS()
class PROJECTRWW_API UGE_HealOverTime : public UGameplayEffect
{
	GENERATED_BODY()
public:
	// 틱 간격(초). HealSystem이 총 회복량을 틱 수로 나눌 때도 이 값을 쓴다.
	static constexpr float PeriodSeconds = 1.0f;

	UGE_HealOverTime();
};
