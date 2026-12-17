// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"

class AMainPlayerController;

// PP_5: 장착하면 perks.json PP_5 항목의 수치대로 최대체력이 늘거나 줄고(MaxHealthBonus), 이동속도(MoveSpeedMultiplier)와
// 연사속도(FireRateMultiplier)가 배율만큼 곱해진다. 서버 전용.
namespace PerkSkill_PP_5
{
	// PP_5를 장착했으면 효과를 건다. 이미 걸려 있는 효과는 부르는 쪽(PerkPassive::Reload)이 먼저 뗀다.
	void Apply(AMainPlayerController& PC);
}
