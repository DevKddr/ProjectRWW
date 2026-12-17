// Copyright Epic Games, Inc. All Rights Reserved.

#include "GE_HealOverTime.h"
#include "GAS/MainAttributeSet.h"
#include "GAS/MainGameplayTags.h"

UGE_HealOverTime::UGE_HealOverTime()
{
	DurationPolicy = EGameplayEffectDurationType::HasDuration;
	Period = PeriodSeconds;
	bExecutePeriodicEffectOnApplication = false;

	FSetByCallerFloat HealDuration;
	HealDuration.DataTag = MainGameplayTags::Data_Heal_Duration.GetTag();
	DurationMagnitude = FGameplayEffectModifierMagnitude(HealDuration);

	FGameplayModifierInfo Modifier;
	Modifier.Attribute = UMainAttributeSet::GetHealthAttribute();
	Modifier.ModifierOp = EGameplayModOp::Additive;

	FSetByCallerFloat HealPerTick;
	HealPerTick.DataTag = MainGameplayTags::Data_Heal.GetTag();
	Modifier.ModifierMagnitude = FGameplayEffectModifierMagnitude(HealPerTick);
	Modifiers.Add(Modifier);
}
