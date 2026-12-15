// Copyright Epic Games, Inc. All Rights Reserved.

#include "PerkSkill_PA_5.h"
#include "AbilitySystemComponent.h"
#include "GAS/HealSystem.h"
#include "GAS/MainAttributeSet.h"
#include "GAS/MainGameplayTags.h"
#include "Perks/PerkData.h"

bool UGA_PerkSkill_PA_5::CanActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayTagContainer* SourceTags, const FGameplayTagContainer* TargetTags, FGameplayTagContainer* OptionalRelevantTags) const
{
	if (!Super::CanActivateAbility(Handle, ActorInfo, SourceTags, TargetTags, OptionalRelevantTags))
	{
		return false;
	}

	// 체력이 가득하면 시전하지 않는다. 쿨타임을 아끼고 실패를 알린다.
	const UAbilitySystemComponent* ASC = ActorInfo->AbilitySystemComponent.Get();
	if (!ASC || ASC->GetNumericAttribute(UMainAttributeSet::GetHealthAttribute()) >= ASC->GetNumericAttribute(UMainAttributeSet::GetMaxHealthAttribute()))
	{
		NotifyPerkFailed(ActorInfo, false);
		return false;
	}
	return true;
}

void UGA_PerkSkill_PA_5::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	if (!ActorInfo || !CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	FPerkData PerkData;
	float HealAmount = 0.0f;
	if (!FindPerkData(ActorInfo, PerkData) || !PerkData.TryGetParam(TEXT("HealAmount"), HealAmount) || HealAmount <= 0.0f)
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	// 체력은 서버만 바꾼다.
	if (HasAuthority(&ActivationInfo))
	{
		HealSystem::Heal(*GetAbilitySystemComponentFromActorInfo(), HealAmount);
	}

	// 시전 소리와 화면 효과. 누구에게 보이고 들릴지는 큐 에셋이 정한다.
	ExecutePerkCue(MainGameplayTags::GameplayCue_Perk_PA_5.GetTag());

	// 서버와 클라이언트가 각자 끝낸다.
	EndAbility(Handle, ActorInfo, ActivationInfo, false, false);
}
