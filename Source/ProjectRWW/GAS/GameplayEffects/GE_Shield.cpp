// Copyright Epic Games, Inc. All Rights Reserved.

#include "GE_Shield.h"
#include "GAS/MainAttributeSet.h"
#include "GAS/MainGameplayTags.h"

UGE_Shield::UGE_Shield()
{
	DurationPolicy = EGameplayEffectDurationType::Infinite;

	FGameplayModifierInfo Modifier;
	Modifier.Attribute = UMainAttributeSet::GetShieldAttribute();
	Modifier.ModifierOp = EGameplayModOp::Additive;

	FSetByCallerFloat AmountMagnitude;
	AmountMagnitude.DataTag = MainGameplayTags::Data_Shield_Amount.GetTag();
	Modifier.ModifierMagnitude = FGameplayEffectModifierMagnitude(AmountMagnitude);
	Modifiers.Add(Modifier);
}

UGE_ShieldTimed::UGE_ShieldTimed()
{
	DurationPolicy = EGameplayEffectDurationType::HasDuration;

	FSetByCallerFloat ShieldDurationMagnitude;
	ShieldDurationMagnitude.DataTag = MainGameplayTags::Data_Shield_Duration.GetTag();
	DurationMagnitude = FGameplayEffectModifierMagnitude(ShieldDurationMagnitude);
}
