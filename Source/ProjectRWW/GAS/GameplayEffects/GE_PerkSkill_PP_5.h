// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameplayEffect.h"
#include "GE_PerkSkill_PP_5.generated.h"

// PP_5: 최대체력을 깎고 이동속도와 연사속도를 올리는 영구 효과. 수치는 SetByCaller로 받는다.
// 이동속도 배율은 걷기와 달리기에 같이 곱한다(I_2 속도 버프와 같은 방식).
UCLASS()
class PROJECTRWW_API UGE_PerkSkill_PP_5 : public UGameplayEffect
{
	GENERATED_BODY()
public:
	UGE_PerkSkill_PP_5();
};
