// Copyright Epic Games, Inc. All Rights Reserved.

#include "PerkSkill_PA_1.h"
#include "AbilitySystemComponent.h"
#include "Abilities/GameplayAbilityTargetTypes.h"
#include "Abilities/Tasks/AbilityTask_ApplyRootMotionConstantForce.h"
#include "Abilities/Tasks/AbilityTask_WaitDelay.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GAS/MainGameplayTags.h"
#include "Perks/PerkData.h"
#include "Player/FovEffectCameraModifier.h"
#include "Player/MainPlayerController.h"

void UGA_PerkSkill_PA_1::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	UAbilitySystemComponent* ASC = ActorInfo ? ActorInfo->AbilitySystemComponent.Get() : nullptr;
	if (!ASC || !CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	if (!ActorInfo->IsLocallyControlled())
	{
		// 서버(원격 플레이어): 방향이 도착하면 돌진한다. 먼저 도착해 있었으면 바로 호출된다.
		const FPredictionKey Key = ActivationInfo.GetActivationPredictionKey();
		DirectionDelegateHandle = ASC->AbilityTargetDataSetDelegate(Handle, Key).AddUObject(this, &UGA_PerkSkill_PA_1::HandleDirectionReceived);
		ASC->CallReplicatedTargetDataDelegatesIfSet(Handle, Key);
		return;
	}

	// 시선의 수평 방향만 쓴다(위아래는 무시).
	const APawn* Pawn = Cast<APawn>(ActorInfo->AvatarActor.Get());
	const FVector Direction = FRotator(0.0f, Pawn->GetControlRotation().Yaw, 0.0f).Vector();

	// 방향 전송과 돌진을 새 예측 키 하나로 묶는다.
	FScopedPredictionWindow PredictionWindow(ASC);
	if (!ActorInfo->IsNetAuthority())
	{
		// 서버가 같은 방향으로 움직이도록 방향을 보낸다. 위치 칸에 방향 벡터를 담는다.
		FGameplayAbilityTargetData_LocationInfo* Data = new FGameplayAbilityTargetData_LocationInfo();
		Data->TargetLocation.LocationType = EGameplayAbilityTargetingLocationType::LiteralTransform;
		Data->TargetLocation.LiteralTransform = FTransform(Direction);
		ASC->CallServerSetReplicatedTargetData(Handle, ActivationInfo.GetActivationPredictionKey(),
			FGameplayAbilityTargetDataHandle(Data), FGameplayTag(), ASC->ScopedPredictionKey);
	}

	StartDash(Direction);
}

void UGA_PerkSkill_PA_1::HandleDirectionReceived(const FGameplayAbilityTargetDataHandle& Data, FGameplayTag ApplicationTag)
{
	// 클라이언트가 보낸 값은 방향으로만 쓴다: 수평으로 만들고 길이를 1로 맞춘다. 거리는 서버 데이터가 정한다.
	const FGameplayAbilityTargetData* First = Data.Get(0);
	const FVector Direction = First ? First->GetEndPoint().GetSafeNormal2D() : FVector::ZeroVector;

	// 받은 데이터는 비워 둔다. 위에서 값을 먼저 읽어야 한다.
	if (UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo())
	{
		ASC->ConsumeClientReplicatedTargetData(CurrentSpecHandle, CurrentActivationInfo.GetActivationPredictionKey());
	}

	if (Direction.IsNearlyZero())
	{
		EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, true);
		return;
	}
	StartDash(Direction);
}

void UGA_PerkSkill_PA_1::StartDash(const FVector& Direction)
{
	const ACharacter* Character = Cast<ACharacter>(GetAvatarActorFromActorInfo());
	FPerkData PerkData;
	float Distance = 0.0f;
	float Duration = 0.0f;
	if (!Character || !FindPerkData(CurrentActorInfo, PerkData)
		|| !PerkData.TryGetParam(TEXT("DashDistance"), Distance)
		|| !PerkData.TryGetParam(TEXT("DashDuration"), Duration) || Duration <= 0.0f)
	{
		EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, true);
		return;
	}

	// 중력을 끄고 일정한 힘으로 밀고, 끝나면 평소 최고 속도로 낮춘다.
	UAbilityTask_ApplyRootMotionConstantForce* Force = UAbilityTask_ApplyRootMotionConstantForce::ApplyRootMotionConstantForce(
		this, TEXT("PerkDash"), Direction, Distance / Duration, Duration, false, nullptr,
		ERootMotionFinishVelocityMode::ClampVelocity, FVector::ZeroVector, Character->GetCharacterMovement()->GetMaxSpeed(), false);
	Force->ReadyForActivation();

	// 캐릭터가 사라져도 어빌리티가 남지 않게 시간으로 끝낸다. 여유 0.1초는 서버가 마지막 이동을 처리할 시간이다.
	UAbilityTask_WaitDelay* Wait = UAbilityTask_WaitDelay::WaitDelay(this, Duration + 0.1f);
	Wait->OnFinish.AddDynamic(this, &UGA_PerkSkill_PA_1::HandleDashTimeElapsed);
	Wait->ReadyForActivation();

	// 한 번 터지는 연출이라 알리기만 한다. 길이는 큐 블루프린트와 나이아가라가 정한다.
	FGameplayCueParameters CueParams;
	CueParams.Instigator = GetAvatarActorFromActorInfo();
	GetAbilitySystemComponentFromActorInfo()->ExecuteGameplayCue(MainGameplayTags::GameplayCue_Perk_PA_1.GetTag(), CueParams);

	// 시야와 화면 연출은 돌진하는 본인에게만 적용한다.
	AMainPlayerController* PC = Cast<AMainPlayerController>(Character->GetController());
	if (!PC || !PC->IsLocalController())
	{
		return;
	}
	PC->PlayDashScreenEffect(Duration);

	float FovAdd = 0.0f;
	if (PerkData.TryGetParam(TEXT("DashFovAdd"), FovAdd))
	{
		UFovEffectCameraModifier::Play(PC, FovAdd, Duration);
	}
}

void UGA_PerkSkill_PA_1::HandleDashTimeElapsed()
{
	// 서버와 클라이언트가 각자 끝낸다(알림을 보내면 먼저 끝난 쪽이 상대의 돌진을 끊을 수 있다).
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, false, false);
}

void UGA_PerkSkill_PA_1::EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled)
{
	UAbilitySystemComponent* ASC = ActorInfo ? ActorInfo->AbilitySystemComponent.Get() : nullptr;
	if (ASC && DirectionDelegateHandle.IsValid())
	{
		ASC->AbilityTargetDataSetDelegate(Handle, ActivationInfo.GetActivationPredictionKey()).Remove(DirectionDelegateHandle);
		DirectionDelegateHandle.Reset();
	}
	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}
