// Copyright Epic Games, Inc. All Rights Reserved.

#include "PerkSkill_PP_1.h"
#include "AbilitySystemComponent.h"
#include "Engine/DamageEvents.h"
#include "GAS/MainGameplayTags.h"
#include "Perks/PerkLoadoutComponent.h"
#include "Player/MainCharacter.h"
#include "Player/MainPlayerController.h"
#include "Player/MainPlayerState.h"

bool PerkSkill_PP_1::TryBlock(AMainCharacter& Victim, const FDamageEvent& DamageEvent, const AActor* DamageCauser)
{
	const AMainPlayerController* PC = Cast<AMainPlayerController>(Victim.GetController());
	UPerkLoadoutComponent* Loadout = PC ? PC->FindComponentByClass<UPerkLoadoutComponent>() : nullptr;
	AMainPlayerState* MainPS = Victim.GetPlayerState<AMainPlayerState>();
	UAbilitySystemComponent* ASC = MainPS ? MainPS->GetAbilitySystemComponent() : nullptr;

	// 어느 패시브 칸에 있든 똑같이 동작한다.
	EPerkSlot Slot;
	if (!Loadout || !ASC || !Loadout->FindEquippedSlot(TEXT("PP_1"), Slot))
	{
		return false;
	}
	// 쿨타임 중이면 막지 않는다. StartPerkCooldown은 도는 중이면 경고를 남기므로 먼저 확인한다.
	if (ASC->HasMatchingGameplayTag(UPerkLoadoutComponent::GetCooldownTag(Slot)) || !Loadout->StartPerkCooldown(Slot))
	{
		return false;
	}

	// 맞은 지점과 총알이 온 쪽. 총알이 아닌 피해(디버그 등)는 캐릭터 위치와 가해자 쪽으로 대신한다.
	FVector HitLocation = Victim.GetActorLocation();
	FVector HitNormal = FVector::ZeroVector;
	if (DamageEvent.IsOfType(FPointDamageEvent::ClassID))
	{
		const FPointDamageEvent& PointEvent = static_cast<const FPointDamageEvent&>(DamageEvent);
		HitLocation = PointEvent.HitInfo.ImpactPoint;
		HitNormal = -PointEvent.ShotDirection.GetSafeNormal();
	}
	else if (Victim.DebugDamageSource.IsSet())
	{
		HitNormal = (Victim.DebugDamageSource.GetValue() - Victim.GetActorLocation()).GetSafeNormal();
	}
	else if (DamageCauser)
	{
		HitNormal = (DamageCauser->GetActorLocation() - Victim.GetActorLocation()).GetSafeNormal();
	}
	if (HitNormal.IsNearlyZero())
	{
		HitNormal = Victim.GetActorForwardVector();
	}

	// 막았다는 연출. 소리와 화면 효과는 큐 에셋이 정한다.
	FGameplayCueParameters CueParams;
	CueParams.Instigator = &Victim;
	CueParams.Location = HitLocation;
	CueParams.Normal = HitNormal;
	ASC->ExecuteGameplayCue(MainGameplayTags::GameplayCue_Perk_PP_1.GetTag(), CueParams);
	return true;
}
