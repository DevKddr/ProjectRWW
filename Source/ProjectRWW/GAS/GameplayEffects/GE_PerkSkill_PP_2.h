// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameplayEffect.h"
#include "GE_PerkSkill_PP_2.generated.h"

// PP_2: 최대체력을 올리는 영구 효과. 올리는 양은 SetByCaller(Data.MaxHealthBonus)로 받는다.
// 사망 정리 태그를 붙이지 않는다 - 죽고 리스폰해도 퍽 효과는 유지된다.
UCLASS()
class PROJECTRWW_API UGE_PerkSkill_PP_2 : public UGameplayEffect
{
	GENERATED_BODY()
public:
	UGE_PerkSkill_PP_2();
};
