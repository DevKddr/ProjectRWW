// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"

class UAbilitySystemComponent;

// 보호막은 받을 때마다 별개의 GameplayEffect가 된다. Shield 값은 그 합이라
// 시간제 보호막이 만료되면 그 보호막의 남은 양만 빠진다. 모두 서버에서만 동작한다.
namespace ShieldSystem
{
	// Duration이 0 이하면 영구 보호막. 합이 MaxShield를 넘으면 곧 만료되는 것부터 초과분을 버린다.
	void Grant(UAbilitySystemComponent& ASC, float Amount, float Duration = 0.0f);

	// 보호막에서 최대 Amount만큼 깎고, 실제로 깎은 양을 돌려준다.
	float Consume(UAbilitySystemComponent& ASC, float Amount);
}
