// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"

class AActor;
class AMainCharacter;
struct FDamageEvent;

// PP_1: 10초마다 한 번, 들어오는 피해 하나를 막는다. 쿨타임은 perks.json의 cooldown을 쓴다.
// 서버 전용. AMainCharacter::TakeDamage가 피해를 받는 가장 앞에서 부른다.
namespace PerkSkill_PP_1
{
	// 막았으면 true. 막힌 피해는 부른 쪽이 0으로 처리한다.
	bool TryBlock(AMainCharacter& Victim, const FDamageEvent& DamageEvent, const AActor* DamageCauser);
}
