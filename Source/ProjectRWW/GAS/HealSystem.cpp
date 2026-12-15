// Copyright Epic Games, Inc. All Rights Reserved.

#include "HealSystem.h"
#include "AbilitySystemComponent.h"
#include "GAS/GameplayEffects/GE_Heal.h"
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
