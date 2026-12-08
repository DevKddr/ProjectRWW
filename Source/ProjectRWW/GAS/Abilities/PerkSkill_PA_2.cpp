// Copyright Epic Games, Inc. All Rights Reserved.

#include "PerkSkill_PA_2.h"
#include "AbilitySystemComponent.h"
#include "Abilities/Tasks/AbilityTask_ApplyRootMotionConstantForce.h"
#include "Abilities/Tasks/AbilityTask_WaitDelay.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GAS/MainGameplayTags.h"
#include "Perks/PerkData.h"

void UGA_PerkSkill_PA_2::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	if (!ActorInfo || !CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	const ACharacter* Character = Cast<ACharacter>(ActorInfo->AvatarActor.Get());
	FPerkData PerkData;
	float Height = 0.0f;
	float Duration = 0.0f;
	if (!Character || !FindPerkData(ActorInfo, PerkData)
		|| !PerkData.TryGetParam(TEXT("JumpHeight"), Height) || Height <= 0.0f
		|| !PerkData.TryGetParam(TEXT("JumpDuration"), Duration) || Duration <= 0.0f)
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	// 미는 동안 오르는 높이(v*t)와 이후 관성으로 오르는 높이(v*v/2g)의 합이 Height가 되는 속도 v를 구한다.
	const float Gravity = -Character->GetCharacterMovement()->GetGravityZ();
	const float GravityTime = Gravity * Duration;
	const float Speed = FMath::Sqrt(GravityTime * GravityTime + 2.0f * Gravity * Height) - GravityTime;

	// 미는 동안은 중력을 끄고, 끝난 뒤에는 그 속도를 유지해 중력으로 자연스럽게 느려지게 한다.
	// 달리던 수평 속도는 그대로 두고 위쪽 속도만 새로 준다. 위쪽은 덮어쓰므로 낙하 중에 써도 높이가 같다.
	const FVector HorizontalVelocity(Character->GetVelocity().X, Character->GetVelocity().Y, 0.0f);
	const FVector LaunchVelocity = HorizontalVelocity + FVector(0.0f, 0.0f, Speed);

	UAbilityTask_ApplyRootMotionConstantForce* Force = UAbilityTask_ApplyRootMotionConstantForce::ApplyRootMotionConstantForce(
		this, TEXT("PerkUpJump"), LaunchVelocity.GetSafeNormal(), LaunchVelocity.Size(), Duration, false, nullptr,
		ERootMotionFinishVelocityMode::MaintainLastRootMotionVelocity, FVector::ZeroVector, 0.0f, false);
	Force->ReadyForActivation();

	// 여유 0.1초는 서버가 마지막 이동을 처리할 시간이다.
	UAbilityTask_WaitDelay* Wait = UAbilityTask_WaitDelay::WaitDelay(this, Duration + 0.1f);
	Wait->OnFinish.AddDynamic(this, &UGA_PerkSkill_PA_2::HandleJumpTimeElapsed);
	Wait->ReadyForActivation();

	// 한 번 터지는 연출이라 알리기만 한다. 길이는 큐 블루프린트와 나이아가라가 정한다.
	FGameplayCueParameters CueParams;
	CueParams.Instigator = GetAvatarActorFromActorInfo();
	GetAbilitySystemComponentFromActorInfo()->ExecuteGameplayCue(MainGameplayTags::GameplayCue_Perk_PA_2.GetTag(), CueParams);
}

void UGA_PerkSkill_PA_2::HandleJumpTimeElapsed()
{
	// 서버와 클라이언트가 각자 끝낸다.
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, false, false);
}
