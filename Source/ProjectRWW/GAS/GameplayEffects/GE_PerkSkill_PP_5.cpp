// Copyright Epic Games, Inc. All Rights Reserved.

#include "GE_PerkSkill_PP_5.h"
#include "GAS/MainAttributeSet.h"
#include "GAS/MainGameplayTags.h"

UGE_PerkSkill_PP_5::UGE_PerkSkill_PP_5()
{
	DurationPolicy = EGameplayEffectDurationType::Infinite;

	// 최대체력: 더하기(감소는 음수 값).
	FGameplayModifierInfo MaxHealthModifier;
	MaxHealthModifier.Attribute = UMainAttributeSet::GetMaxHealthAttribute();
	MaxHealthModifier.ModifierOp = EGameplayModOp::Additive;
	FSetByCallerFloat MaxHealthBonus;
	MaxHealthBonus.DataTag = MainGameplayTags::Data_MaxHealthBonus.GetTag();
	MaxHealthModifier.ModifierMagnitude = FGameplayEffectModifierMagnitude(MaxHealthBonus);
	Modifiers.Add(MaxHealthModifier);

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

	// 연사속도: 곱하기. 무기가 GetFireRateRPS()에서 이 속성을 곱해 쓴다.
	FGameplayModifierInfo FireRateModifier;
	FireRateModifier.Attribute = UMainAttributeSet::GetFireRateMultiplierAttribute();
	FireRateModifier.ModifierOp = EGameplayModOp::Multiplicitive;
	FSetByCallerFloat FireRateMultiplier;
	FireRateMultiplier.DataTag = MainGameplayTags::Data_FireRateMultiplier.GetTag();
	FireRateModifier.ModifierMagnitude = FGameplayEffectModifierMagnitude(FireRateMultiplier);
	Modifiers.Add(FireRateModifier);
}
