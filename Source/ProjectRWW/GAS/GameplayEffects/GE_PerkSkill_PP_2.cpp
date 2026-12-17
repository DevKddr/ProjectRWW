// Copyright Epic Games, Inc. All Rights Reserved.

#include "GE_PerkSkill_PP_2.h"
#include "GAS/MainAttributeSet.h"
#include "GAS/MainGameplayTags.h"

UGE_PerkSkill_PP_2::UGE_PerkSkill_PP_2()
{
	DurationPolicy = EGameplayEffectDurationType::Infinite;

	FGameplayModifierInfo Modifier;
	Modifier.Attribute = UMainAttributeSet::GetMaxHealthAttribute();
	Modifier.ModifierOp = EGameplayModOp::Additive;

	FSetByCallerFloat BonusMagnitude;
	BonusMagnitude.DataTag = MainGameplayTags::Data_MaxHealthBonus.GetTag();
	Modifier.ModifierMagnitude = FGameplayEffectModifierMagnitude(BonusMagnitude);
	Modifiers.Add(Modifier);
}
