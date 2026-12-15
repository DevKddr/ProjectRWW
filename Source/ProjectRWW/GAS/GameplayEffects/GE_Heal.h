// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameplayEffect.h"
#include "GE_Heal.generated.h"

// 체력을 바로 올리는 효과. 회복량은 SetByCaller(Data.Heal)로 받는다. 직접 쓰지 말고 HealSystem::Heal을 부른다.
UCLASS()
class PROJECTRWW_API UGE_Heal : public UGameplayEffect
{
	GENERATED_BODY()

public:
	UGE_Heal();
};
