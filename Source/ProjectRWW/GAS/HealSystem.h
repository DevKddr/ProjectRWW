// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"

class UAbilitySystemComponent;

// 회복의 공용 입구. 서버에서만 동작하고, 최대 체력 초과분은 AttributeSet이 자른다.
namespace HealSystem
{
	// 즉시 회복.
	void Heal(UAbilitySystemComponent& ASC, float Amount);

	// 시간제 회복: Duration초 동안 1초마다 나눠서 총 TotalAmount를 회복한다. AssetTags는 이 효과에 붙여서
	// 호출한 쪽이 나중에 찾아 지울 수 있게 한다(예: 연속 처치 때 다시 시작, 사망 정리 태그).
	void HealOverTime(UAbilitySystemComponent& ASC, float TotalAmount, float Duration, const FGameplayTagContainer& AssetTags = FGameplayTagContainer());
}
