// Copyright Epic Games, Inc. All Rights Reserved.

#include "PerkSkill_PA_3.h"
#include "AbilitySystemComponent.h"
#include "GAS/MainGameplayTags.h"
#include "Perks/PerkData.h"

void UGA_PerkSkill_PA_3::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	if (!ActorInfo || !CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	FPerkData PerkData;
	float Range = 0.0f;
	if (!FindPerkData(ActorInfo, PerkData) || !PerkData.TryGetParam(TEXT("ScanRange"), Range) || Range <= 0.0f)
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	// 범위를 큐에 실어 보낸다. 서버 탐지도 같은 값을 써서 보이는 범위와 판정 범위를 맞출 예정이다.
	FGameplayCueParameters CueParams;
	CueParams.Instigator = GetAvatarActorFromActorInfo();
	CueParams.RawMagnitude = Range;
	GetAbilitySystemComponentFromActorInfo()->ExecuteGameplayCue(MainGameplayTags::GameplayCue_Perk_PA_3.GetTag(), CueParams);

	// 서버와 클라이언트가 각자 끝낸다.
	EndAbility(Handle, ActorInfo, ActivationInfo, false, false);
}
