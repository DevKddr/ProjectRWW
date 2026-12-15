// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "HitFeedbackTypes.generated.h"

// 서버가 맞은 사람에게 알리는 피격 종류. 쉴드가 남아 있었는지로 갈린다.
UENUM()
enum class EHitFeedbackKind : uint8
{
	// 쉴드 없이 체력이 줄었다.
	Health,
	// 쉴드가 막았고 쉴드가 남았다.
	ShieldHit,
	// 이 피해로 쉴드가 0이 됐다(넘친 피해가 있으면 체력도 줄었다).
	ShieldBreak
};
