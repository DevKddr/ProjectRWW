// Copyright Epic Games, Inc. All Rights Reserved.

#include "HealSystem.h"
#include "AbilitySystemComponent.h"
#include "GAS/GameplayEffects/GE_Heal.h"
#include "GAS/GameplayEffects/GE_HealOverTime.h"
#include "GAS/MainGameplayTags.h"

void HealSystem::Heal(UAbilitySystemComponent& ASC, float Amount)
{
	if (Amount <= 0.0f || !ASC.IsOwnerActorAuthoritative())
	{
		return;
	}

	const FGameplayEffectSpecHandle Spec = ASC.MakeOutgoingSpec(UGE_Heal::StaticClass(), 1.0f, ASC.MakeEffectContext());
	Spec.Data->SetSetByCallerMagnitude(MainGameplayTags::Data_Heal.GetTag(), Amount);
	ASC.ApplyGameplayEffectSpecToSelf(*Spec.Data);
}

void HealSystem::HealOverTime(UAbilitySystemComponent& ASC, float TotalAmount, float Duration, const FGameplayTagContainer& AssetTags)
{
	if (TotalAmount <= 0.0f || Duration <= 0.0f || !ASC.IsOwnerActorAuthoritative())
	{
		return;
	}

	// 총 회복량을 틱 수로 나눠서 틱마다 같은 양을 회복한다.
	const float Ticks = FMath::Max(1.0f, FMath::RoundToFloat(Duration / UGE_HealOverTime::PeriodSeconds));

	const FGameplayEffectSpecHandle Spec = ASC.MakeOutgoingSpec(UGE_HealOverTime::StaticClass(), 1.0f, ASC.MakeEffectContext());
	Spec.Data->SetSetByCallerMagnitude(MainGameplayTags::Data_Heal.GetTag(), TotalAmount / Ticks);
	// 마지막 틱이 만료와 겹쳐 빠지지 않도록 지속시간에 여유를 조금 둔다.
	Spec.Data->SetSetByCallerMagnitude(MainGameplayTags::Data_Heal_Duration.GetTag(), Duration + 0.1f);
	for (const FGameplayTag& Tag : AssetTags)
	{
		Spec.Data->AddDynamicAssetTag(Tag);
	}
	ASC.ApplyGameplayEffectSpecToSelf(*Spec.Data);
}
