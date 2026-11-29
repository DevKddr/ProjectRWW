// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameplayEffect.h"
#include "GE_Shield.generated.h"

// 영구 보호막 하나. 남은 양은 SetByCaller(Data.Shield.Amount)에 있고, 피해를 받으면 이 값을 줄인다.
UCLASS()
class PROJECTRWW_API UGE_Shield : public UGameplayEffect
{
	GENERATED_BODY()
public:
	UGE_Shield();
};

// 시간제 보호막. SetByCaller(Data.Shield.Duration)초가 지나면 남은 양이 사라진다.
UCLASS()
class PROJECTRWW_API UGE_ShieldTimed : public UGE_Shield
{
	GENERATED_BODY()
public:
	UGE_ShieldTimed();
};
