// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"

class AMainPlayerController;

// PP_3: 장착하면 perks.json PP_3 항목의 MaxManaBonus만큼 최대마나가, ManaRegenBonus만큼 마나 재생(초당)이 늘어난다. 서버 전용.
namespace PerkSkill_PP_3
{
	// PP_3를 장착했으면 효과 두 개를 건다. 이미 걸려 있는 효과는 부르는 쪽(PerkPassive::Reload)이 먼저 뗀다.
	void Apply(AMainPlayerController& PC);
}
