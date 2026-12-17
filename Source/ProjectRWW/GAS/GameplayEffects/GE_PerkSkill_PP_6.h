// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameplayEffect.h"
#include "GE_PerkSkill_PP_6.generated.h"

// PP_6: 처치 보상 버프. 지속시간 동안 이동속도와 연사속도에 배율을 곱한다. 수치는 SetByCaller로 받는다.
UCLASS()
class PROJECTRWW_API UGE_PerkSkill_PP_6 : public UGameplayEffect
{
	GENERATED_BODY()
public:
	UGE_PerkSkill_PP_6();
};
