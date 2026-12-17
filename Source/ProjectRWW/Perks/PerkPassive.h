// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"

class AMainPlayerController;

// 패시브 퍽이 거는 효과를 한 곳에서 다시 맞춘다. 서버 전용.
// 효과를 쓰는 패시브 퍽(PP_2 등)이 늘면 Reload에 한 줄씩 추가한다. 효과 없이 동작하는 퍽(PP_1)은 해당 없다.
namespace PerkPassive
{
	// 걸려 있는 패시브 퍽 효과를 전부 떼고, 지금 장착 상태에 맞게 다시 건다.
	// 여러 번 불러도 효과가 겹치지 않는다. 최대체력이 줄어 현재 체력이 넘치면 최대치로 자른다.
	void Reload(AMainPlayerController& PC);
}
