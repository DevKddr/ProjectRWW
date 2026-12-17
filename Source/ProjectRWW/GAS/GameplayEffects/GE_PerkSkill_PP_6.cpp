// Copyright Epic Games, Inc. All Rights Reserved.

#include "GE_PerkSkill_PP_6.h"
#include "GAS/MainAttributeSet.h"
#include "GAS/MainGameplayTags.h"

UGE_PerkSkill_PP_6::UGE_PerkSkill_PP_6()
{
	DurationPolicy = EGameplayEffectDurationType::HasDuration;

	FSetByCallerFloat BuffDuration;
	BuffDuration.DataTag = MainGameplayTags::Data_PerkBuffDuration.GetTag();
	DurationMagnitude = FGameplayEffectModifierMagnitude(BuffDuration);

	// 이동속도: 걷기와 달리기에 같은 배율을 곱한다.
	FSetByCallerFloat MoveSpeedMultiplier;
	MoveSpeedMultiplier.DataTag = MainGameplayTags::Data_MoveSpeedMultiplier.GetTag();

	FGameplayModifierInfo WalkModifier;
	WalkModifier.Attribute = UMainAttributeSet::GetWalkSpeedAttribute();
	WalkModifier.ModifierOp = EGameplayModOp::Multiplicitive;
	WalkModifier.ModifierMagnitude = FGameplayEffectModifierMagnitude(MoveSpeedMultiplier);
	Modifiers.Add(WalkModifier);

	FGameplayModifierInfo RunModifier = WalkModifier;
	RunModifier.Attribute = UMainAttributeSet::GetRunSpeedAttribute();
	Modifiers.Add(RunModifier);

	// 연사속도: 곱하기.
	FGameplayModifierInfo FireRateModifier;
	FireRateModifier.Attribute = UMainAttributeSet::GetFireRateMultiplierAttribute();
	FireRateModifier.ModifierOp = EGameplayModOp::Multiplicitive;
	FSetByCallerFloat FireRateMultiplier;
	FireRateMultiplier.DataTag = MainGameplayTags::Data_FireRateMultiplier.GetTag();
	FireRateModifier.ModifierMagnitude = FGameplayEffectModifierMagnitude(FireRateMultiplier);
	Modifiers.Add(FireRateModifier);
}
