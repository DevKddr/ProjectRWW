// Copyright Epic Games, Inc. All Rights Reserved.

#include "PerkSkill_PA_4.h"
#include "AbilitySystemComponent.h"
#include "GAS/MainGameplayTags.h"
#include "GAS/ShieldSystem.h"
#include "Perks/PerkData.h"

void UGA_PerkSkill_PA_4::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	if (!ActorInfo || !CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	FPerkData PerkData;
	float Amount = 0.0f;
	float Duration = 0.0f;
	if (!FindPerkData(ActorInfo, PerkData)
		|| !PerkData.TryGetParam(TEXT("ShieldAmount"), Amount) || Amount <= 0.0f
		// ShieldDuration 0은 영구 보호막. 음수는 설정 실수다.
		|| !PerkData.TryGetParam(TEXT("ShieldDuration"), Duration) || Duration < 0.0f)
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	// 보호막은 서버만 준다. 화면 연출은 값이 복제된 뒤 HUD가 보인다.
	if (HasAuthority(&ActivationInfo))
	{
		ShieldSystem::Grant(*GetAbilitySystemComponentFromActorInfo(), Amount, Duration);
	}

	// 이 스킬의 시전 소리. 누구에게 들릴지는 큐 에셋이 정한다.
	FGameplayCueParameters CueParams;
	CueParams.Instigator = GetAvatarActorFromActorInfo();
	GetAbilitySystemComponentFromActorInfo()->ExecuteGameplayCue(MainGameplayTags::GameplayCue_Perk_PA_4.GetTag(), CueParams);

	// 서버와 클라이언트가 각자 끝낸다.
	EndAbility(Handle, ActorInfo, ActivationInfo, false, false);
}
