// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"

class AActor;
class AController;

// PP_7: 보호막이 있는 적에게 주는 피해가 늘어난다. 배율은 perks.json PP_7의 ShieldedDamageMultiplier(1.5).
// 쏜 사람이 장착하고 있고 맞은 적의 보호막이 0보다 클 때만 적용한다. 서버 전용(피해 계산이 서버에서만 일어난다).
namespace PerkSkill_PP_7
{
	// 이 피해에 곱할 배율을 돌려준다. 퍽이 적용되지 않으면 1.0(변화 없음).
	float GetDamageMultiplier(AController* Shooter, const AActor* Victim);
}
