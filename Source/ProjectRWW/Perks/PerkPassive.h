// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "Templates/SubclassOf.h"

class AMainPlayerController;
class UAbilitySystemComponent;
class UGameplayEffect;

// 패시브 퍽이 거는 효과를 한 곳에서 다시 맞춘다. 서버 전용.
// 효과를 쓰는 패시브 퍽(PP_2, PP_3 등)이 늘면 Reload에 한 줄씩 추가한다. 효과 없이 동작하는 퍽(PP_1)은 해당 없다.
namespace PerkPassive
{
	// 걸려 있는 패시브 퍽 효과를 전부 떼고, 지금 장착 상태에 맞게 다시 건다.
	// 여러 번 불러도 효과가 겹치지 않는다. 최대체력/최대마나가 줄어 현재 값이 넘치면 최대치로 자른다.
	void Reload(AMainPlayerController& PC);

	// 패시브 퍽의 효과를 거는 공용 함수. 값은 태그(칸 이름)별로 효과 사본에 담아 넘기고,
	// Reload가 찾아서 뗄 수 있도록 분류 태그를 항상 붙인다. 퍽 코드는 이 함수로만 효과를 걸어서 태그를 빼먹지 않게 한다.
	void ApplyEffect(UAbilitySystemComponent& ASC, TSubclassOf<UGameplayEffect> EffectClass, const TMap<FGameplayTag, float>& Values);
}
