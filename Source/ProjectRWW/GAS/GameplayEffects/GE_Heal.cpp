// Copyright Epic Games, Inc. All Rights Reserved.

#include "GE_Heal.h"
#include "GAS/MainAttributeSet.h"
#include "GAS/MainGameplayTags.h"

UGE_Heal::UGE_Heal()
{
	DurationPolicy = EGameplayEffectDurationType::Instant;

	FGameplayModifierInfo Modifier;
	Modifier.Attribute = UMainAttributeSet::GetHealthAttribute();
	Modifier.ModifierOp = EGameplayModOp::Additive;

	FSetByCallerFloat HealMagnitude;
	HealMagnitude.DataTag = MainGameplayTags::Data_Heal.GetTag();
	Modifier.ModifierMagnitude = FGameplayEffectModifierMagnitude(HealMagnitude);
	Modifiers.Add(Modifier);
}
