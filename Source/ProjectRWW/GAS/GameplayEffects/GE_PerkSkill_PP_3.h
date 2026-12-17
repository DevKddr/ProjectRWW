// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameplayEffect.h"
#include "GE_PerkSkill_PP_3.generated.h"

// PP_3: 최대마나를 올리는 영구 효과. 올리는 양은 SetByCaller(Data.MaxManaBonus)로 받는다.
// 마나 재생 증가는 이 효과가 아니라 기존 UGE_ManaRegen을 한 번 더 거는 별도 효과다 -
// 주기 효과의 수정자는 매 주기 값을 더하는 방식이라 영구 수정자와 한 효과에 같이 넣을 수 없다.
UCLASS()
class PROJECTRWW_API UGE_PerkSkill_PP_3 : public UGameplayEffect
{
	GENERATED_BODY()
public:
	UGE_PerkSkill_PP_3();
};
