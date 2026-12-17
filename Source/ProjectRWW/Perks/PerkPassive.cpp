// Copyright Epic Games, Inc. All Rights Reserved.

#include "PerkPassive.h"
#include "AbilitySystemComponent.h"
#include "GameplayEffect.h"
#include "GAS/MainAttributeSet.h"
#include "GAS/MainGameplayTags.h"
#include "Perks/PerkSkill_PP_2.h"
#include "Perks/PerkSkill_PP_3.h"
#include "Perks/PerkSkill_PP_5.h"
#include "Player/MainPlayerController.h"
#include "Player/MainPlayerState.h"

void PerkPassive::ApplyEffect(UAbilitySystemComponent& ASC, TSubclassOf<UGameplayEffect> EffectClass, const TMap<FGameplayTag, float>& Values)
{
	FGameplayEffectSpecHandle Spec = ASC.MakeOutgoingSpec(EffectClass, 1.0f, ASC.MakeEffectContext());
	if (!Spec.IsValid())
	{
		return;
	}

	// 효과 클래스는 모두가 공유하는 고정 설계도라 값을 직접 넣을 수 없다. 이번에 거는 효과의 사본에 담아 태그로 넘긴다.
	for (const TPair<FGameplayTag, float>& Value : Values)
	{
		Spec.Data->SetSetByCallerMagnitude(Value.Key, Value.Value);
	}
	Spec.Data->AddDynamicAssetTag(MainGameplayTags::Effect_Perk_Passive.GetTag());
	ASC.ApplyGameplayEffectSpecToSelf(*Spec.Data);
}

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
	PerkSkill_PP_3::Apply(PC);
	PerkSkill_PP_5::Apply(PC);

	// 최대체력/최대마나가 줄었다면 현재 값을 새 최대치로 자른다. 다 건 뒤에 해야 최종 최대치로 자른다.
	if (AttributeSet->GetHealth() > AttributeSet->GetMaxHealth())
	{
		AttributeSet->SetHealth(AttributeSet->GetMaxHealth());
	}
	if (AttributeSet->GetMana() > AttributeSet->GetMaxMana())
	{
		AttributeSet->SetMana(AttributeSet->GetMaxMana());
	}
}
