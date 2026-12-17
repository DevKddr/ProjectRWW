// Copyright Epic Games, Inc. All Rights Reserved.

#include "PerkSkill_PP_5.h"
#include "AbilitySystemComponent.h"
#include "Engine/GameInstance.h"
#include "GAS/GameplayEffects/GE_PerkSkill_PP_5.h"
#include "GAS/MainGameplayTags.h"
#include "Perks/PerkDataManager.h"
#include "Perks/PerkLoadoutComponent.h"
#include "Perks/PerkPassive.h"
#include "Player/MainPlayerController.h"
#include "Player/MainPlayerState.h"

void PerkSkill_PP_5::Apply(AMainPlayerController& PC)
{
	AMainPlayerState* MainPS = PC.GetPlayerState<AMainPlayerState>();
	UAbilitySystemComponent* ASC = MainPS ? MainPS->GetAbilitySystemComponent() : nullptr;

	// 어느 패시브 칸에 있든 똑같이 동작한다.
	EPerkSlot Slot;
	if (!ASC || !PC.PerkLoadoutComponent || !PC.PerkLoadoutComponent->FindEquippedSlot(TEXT("PP_5"), Slot))
	{
		return;
	}

	const UGameInstance* GameInstance = PC.GetGameInstance();
	const UPerkDataManager* PerkDataManager = GameInstance ? GameInstance->GetSubsystem<UPerkDataManager>() : nullptr;
	FPerkData PerkData;
	float MaxHealthBonus = 0.0f;
	float MoveSpeedMultiplier = 1.0f;
	float FireRateMultiplier = 1.0f;
	// 효과의 수정자 셋은 값이 하나라도 빠지면 오류가 나므로 셋 다 있을 때만 건다.
	if (!PerkDataManager || !PerkDataManager->GetPerkData(TEXT("PP_5"), PerkData)
		|| !PerkData.TryGetParam(TEXT("MaxHealthBonus"), MaxHealthBonus)
		|| !PerkData.TryGetParam(TEXT("MoveSpeedMultiplier"), MoveSpeedMultiplier)
		|| !PerkData.TryGetParam(TEXT("FireRateMultiplier"), FireRateMultiplier))
	{
		return;
	}

	PerkPassive::ApplyEffect(*ASC, UGE_PerkSkill_PP_5::StaticClass(), {
		{ MainGameplayTags::Data_MaxHealthBonus.GetTag(), MaxHealthBonus },
		{ MainGameplayTags::Data_MoveSpeedMultiplier.GetTag(), MoveSpeedMultiplier },
		{ MainGameplayTags::Data_FireRateMultiplier.GetTag(), FireRateMultiplier } });
}
