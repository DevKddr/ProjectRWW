// Copyright Epic Games, Inc. All Rights Reserved.

#include "PerkSkill_PP_3.h"
#include "AbilitySystemComponent.h"
#include "Engine/GameInstance.h"
#include "GAS/GameplayEffects/GE_ManaRegen.h"
#include "GAS/GameplayEffects/GE_PerkSkill_PP_3.h"
#include "GAS/MainGameplayTags.h"
#include "Perks/PerkDataManager.h"
#include "Perks/PerkLoadoutComponent.h"
#include "Perks/PerkPassive.h"
#include "Player/MainPlayerController.h"
#include "Player/MainPlayerState.h"

void PerkSkill_PP_3::Apply(AMainPlayerController& PC)
{
	AMainPlayerState* MainPS = PC.GetPlayerState<AMainPlayerState>();
	UAbilitySystemComponent* ASC = MainPS ? MainPS->GetAbilitySystemComponent() : nullptr;

	// 어느 패시브 칸에 있든 똑같이 동작한다.
	EPerkSlot Slot;
	if (!ASC || !PC.PerkLoadoutComponent || !PC.PerkLoadoutComponent->FindEquippedSlot(TEXT("PP_3"), Slot))
	{
		return;
	}

	const UGameInstance* GameInstance = PC.GetGameInstance();
	const UPerkDataManager* PerkDataManager = GameInstance ? GameInstance->GetSubsystem<UPerkDataManager>() : nullptr;
	FPerkData PerkData;
	if (!PerkDataManager || !PerkDataManager->GetPerkData(TEXT("PP_3"), PerkData))
	{
		return;
	}

	// 1) 최대마나 증가: 영구 수정자.
	float MaxManaBonus = 0.0f;
	if (PerkData.TryGetParam(TEXT("MaxManaBonus"), MaxManaBonus))
	{
		PerkPassive::ApplyEffect(*ASC, UGE_PerkSkill_PP_3::StaticClass(), { { MainGameplayTags::Data_MaxManaBonus.GetTag(), MaxManaBonus } });
	}

	// 2) 마나 재생 증가: 접속 때 거는 기본 재생 효과와 같은 효과를 한 번 더 건다.
	// 주기 효과는 겹치면 합산되어 기본 재생 + ManaRegenBonus가 된다. 기본 재생에는 분류 태그가 없어 Reload가 건드리지 않는다.
	float ManaRegenBonus = 0.0f;
	if (PerkData.TryGetParam(TEXT("ManaRegenBonus"), ManaRegenBonus))
	{
		PerkPassive::ApplyEffect(*ASC, UGE_ManaRegen::StaticClass(), { { MainGameplayTags::Data_ManaRegen.GetTag(), ManaRegenBonus } });
	}
}
