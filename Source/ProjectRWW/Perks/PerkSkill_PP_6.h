// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"

class AMainPlayerController;

// PP_6: 다른 플레이어를 처치하면 HealDuration초 동안 체력을 나눠서 HealTotal만큼 회복하고, BuffDuration초 동안
// 연사속도(FireRateMultiplier)와 이동속도(MoveSpeedMultiplier)가 배율만큼 곱해진다. 수치는 perks.json PP_6.
// 연속 처치하면 남은 효과를 지우고 처음부터 다시 건다(중첩 없음). 죽으면 둘 다 사라진다. 서버 전용.
namespace PerkSkill_PP_6
{
	// 처치한 쪽이 PP_6를 장착했으면 회복과 버프를 걸고, 연출 큐와 퍽 칸 발동 알림을 보낸다.
	void OnKill(AMainPlayerController& Killer);
}
