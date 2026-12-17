// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"

class AMainPlayerController;

// PP_2: 장착하면 perks.json PP_2 항목의 MaxHealthBonus만큼 최대체력이 늘어난다. 서버 전용.
namespace PerkSkill_PP_2
{
	// PP_2를 장착했으면 최대체력 효과를 건다. 이미 걸려 있는 효과는 부르는 쪽(PerkPassive::Reload)이 먼저 뗀다.
	void Apply(AMainPlayerController& PC);
}
