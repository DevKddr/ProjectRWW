// Copyright Epic Games, Inc. All Rights Reserved.

#include "PerkSkill_PP_2.h"
#include "AbilitySystemComponent.h"
#include "Engine/GameInstance.h"
#include "GAS/GameplayEffects/GE_PerkSkill_PP_2.h"
#include "GAS/MainGameplayTags.h"
#include "Perks/PerkDataManager.h"
#include "Perks/PerkLoadoutComponent.h"
#include "Perks/PerkPassive.h"
#include "Player/MainPlayerController.h"
#include "Player/MainPlayerState.h"

void PerkSkill_PP_2::Apply(AMainPlayerController& PC)
{
	AMainPlayerState* MainPS = PC.GetPlayerState<AMainPlayerState>();
	UAbilitySystemComponent* ASC = MainPS ? MainPS->GetAbilitySystemComponent() : nullptr;

	// 어느 패시브 칸에 있든 똑같이 동작한다.
	EPerkSlot Slot;
	if (!ASC || !PC.PerkLoadoutComponent || !PC.PerkLoadoutComponent->FindEquippedSlot(TEXT("PP_2"), Slot))
	{
		return;
	}

	const UGameInstance* GameInstance = PC.GetGameInstance();
	const UPerkDataManager* PerkDataManager = GameInstance ? GameInstance->GetSubsystem<UPerkDataManager>() : nullptr;
	FPerkData PerkData;
	float Bonus = 0.0f;
	if (!PerkDataManager || !PerkDataManager->GetPerkData(TEXT("PP_2"), PerkData)
		|| !PerkData.TryGetParam(TEXT("MaxHealthBonus"), Bonus))
	{
		return;
	}

	PerkPassive::ApplyEffect(*ASC, UGE_PerkSkill_PP_2::StaticClass(), { { MainGameplayTags::Data_MaxHealthBonus.GetTag(), Bonus } });
}
