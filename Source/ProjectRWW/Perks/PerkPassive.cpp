// Copyright Epic Games, Inc. All Rights Reserved.

#include "PerkPassive.h"
#include "AbilitySystemComponent.h"
#include "GAS/MainAttributeSet.h"
#include "GAS/MainGameplayTags.h"
#include "Perks/PerkSkill_PP_2.h"
#include "Player/MainPlayerController.h"
#include "Player/MainPlayerState.h"

void PerkPassive::Reload(AMainPlayerController& PC)
{
	AMainPlayerState* MainPS = PC.GetPlayerState<AMainPlayerState>();
	UAbilitySystemComponent* ASC = MainPS ? MainPS->GetAbilitySystemComponent() : nullptr;
	UMainAttributeSet* AttributeSet = MainPS ? MainPS->GetMainAttributeSet() : nullptr;
	if (!ASC || !AttributeSet || !PC.HasAuthority())
	{
		return;
	}

	// 기존 패시브 퍽 효과를 전부 뗀다.
	ASC->RemoveActiveEffectsWithTags(FGameplayTagContainer(MainGameplayTags::Effect_Perk_Passive.GetTag()));

	// 지금 장착 상태대로 다시 건다. 효과를 쓰는 패시브 퍽이 늘면 여기에 한 줄씩 추가한다.
	PerkSkill_PP_2::Apply(PC);

	// 최대체력이 줄었다면 현재 체력을 새 최대치로 자른다. 다 건 뒤에 해야 최종 최대치로 자른다.
	if (AttributeSet->GetHealth() > AttributeSet->GetMaxHealth())
	{
		AttributeSet->SetHealth(AttributeSet->GetMaxHealth());
	}
}
