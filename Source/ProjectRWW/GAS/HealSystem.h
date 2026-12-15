// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"

class UAbilitySystemComponent;

// 즉시 회복의 공용 입구. 서버에서만 동작하고, 최대 체력 초과분은 AttributeSet이 자른다.
namespace HealSystem
{
	void Heal(UAbilitySystemComponent& ASC, float Amount);
}
