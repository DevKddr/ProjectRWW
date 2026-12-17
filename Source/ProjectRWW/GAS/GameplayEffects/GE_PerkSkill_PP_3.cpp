// Copyright Epic Games, Inc. All Rights Reserved.

#include "GE_PerkSkill_PP_3.h"
#include "GAS/MainAttributeSet.h"
#include "GAS/MainGameplayTags.h"

UGE_PerkSkill_PP_3::UGE_PerkSkill_PP_3()
{
	DurationPolicy = EGameplayEffectDurationType::Infinite;

	FGameplayModifierInfo Modifier;
	Modifier.Attribute = UMainAttributeSet::GetMaxManaAttribute();
	Modifier.ModifierOp = EGameplayModOp::Additive;

	FSetByCallerFloat BonusMagnitude;
	BonusMagnitude.DataTag = MainGameplayTags::Data_MaxManaBonus.GetTag();
	Modifier.ModifierMagnitude = FGameplayEffectModifierMagnitude(BonusMagnitude);
	Modifiers.Add(Modifier);
}
