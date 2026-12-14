// Copyright Epic Games, Inc. All Rights Reserved.

#include "PerkSkill_PA_3.h"
#include "AbilitySystemComponent.h"
#include "EngineUtils.h"
#include "GAS/MainGameplayTags.h"
#include "Perks/EnemyRevealComponent.h"
#include "Perks/PerkData.h"
#include "Player/MainCharacter.h"
#include "TimerManager.h"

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
	float RevealDuration = 0.0f;
	if (!FindPerkData(ActorInfo, PerkData)
		|| !PerkData.TryGetParam(TEXT("ScanRange"), Range) || Range <= 0.0f
		|| !PerkData.TryGetParam(TEXT("RevealDuration"), RevealDuration) || RevealDuration <= 0.0f)
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	// 범위를 큐에 실어 보낸다.
	FGameplayCueParameters CueParams;
	CueParams.Instigator = GetAvatarActorFromActorInfo();
	CueParams.RawMagnitude = Range;
	GetAbilitySystemComponentFromActorInfo()->ExecuteGameplayCue(MainGameplayTags::GameplayCue_Perk_PA_3.GetTag(), CueParams);

	// 누가 탐지됐는지는 서버만 정한다.
	if (HasAuthority(&ActivationInfo))
	{
		RevealEnemies(ActorInfo->AvatarActor.Get(), Range, RevealDuration);
	}

	// 서버와 클라이언트가 각자 끝낸다.
	EndAbility(Handle, ActorInfo, ActivationInfo, false, false);
}

void UGA_PerkSkill_PA_3::RevealEnemies(AActor* Caster, float Range, float Duration) const
{
	if (!Caster)
	{
		return;
	}

	// 죽은 캐릭터는 파괴되므로 남아 있는 것은 모두 살아 있다.
	for (TActorIterator<AMainCharacter> It(Caster->GetWorld()); It; ++It)
	{
		const float Distance = FVector::Dist(It->GetActorLocation(), Caster->GetActorLocation());
		if (*It != Caster && Distance <= Range)
		{
			const float Delay = Distance / (Range * WaveReachScale);
			UEnemyRevealComponent::RevealTo(Caster, *It, Delay, Duration);

			// 파장이 닿을 때 시전자에게 핑을 보낸다. 발동 도중에 바로 실행하면 예측 중인 클라이언트가 건너뛰므로 타이머로 미룬다.
			UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo();
			FTimerHandle PingTimer;
			Caster->GetWorld()->GetTimerManager().SetTimer(PingTimer, FTimerDelegate::CreateWeakLambda(ASC, [ASC]()
			{
				ASC->ExecuteGameplayCue(MainGameplayTags::GameplayCue_Perk_PA_3_Ping.GetTag(), FGameplayCueParameters());
			}), FMath::Max(Delay, 0.01f), false);
		}
	}
}
