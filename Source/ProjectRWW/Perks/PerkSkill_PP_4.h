// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"

class AMainPlayerController;

// PP_4: 다른 플레이어를 처치하면 보호막을 얻는다. 양과 지속시간은 perks.json PP_4의 ShieldAmount, ShieldDuration
// (PA_4와 같은 이름, ShieldDuration 0은 영구). 쿨타임 없이 처치할 때마다 지급하며 상한은 MaxShield가 정한다. 서버 전용.
namespace PerkSkill_PP_4
{
	// 처치한 쪽이 PP_4를 장착했으면 보호막 지급, 연출 큐 실행, 퍽 칸 발동 알림을 보낸다.
	void OnKill(AMainPlayerController& Killer);
}
