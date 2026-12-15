// Copyright Epic Games, Inc. All Rights Reserved.

#include "PerkSkillBase.h"
#include "AbilitySystemComponent.h"
#include "Engine/GameInstance.h"
#include "GameFramework/Pawn.h"
#include "GAS/GameplayEffects/GE_Cooldown.h"
#include "GAS/GameplayEffects/GE_ManaCost.h"
#include "GAS/MainAttributeSet.h"
#include "GAS/MainGameplayTags.h"
#include "Perks/PerkData.h"
#include "Perks/PerkDataManager.h"
#include "Perks/PerkLoadoutComponent.h"
#include "Player/MainPlayerController.h"

namespace
{
	// 액티브 퍽 칸은 하나다.
	constexpr EPerkSlot ActivePerkSlot = EPerkSlot::Active_1;
}

UGA_PerkSkillBase::UGA_PerkSkillBase()
{
	InstancingPolicy = EGameplayAbilityInstancingPolicy::InstancedPerActor;
	NetExecutionPolicy = EGameplayAbilityNetExecutionPolicy::LocalPredicted;
	// 서버에 이전 발동이 남아 있어도 다음 사용이 막히지 않게 한다.
	bRetriggerInstancedAbility = true;
	CooldownTags.AddTag(UPerkLoadoutComponent::GetCooldownTag(ActivePerkSlot));
}

bool UGA_PerkSkillBase::CanActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayTagContainer* SourceTags, const FGameplayTagContainer* TargetTags, FGameplayTagContainer* OptionalRelevantTags) const
{
	// 쿨타임(GetCooldownTags)과 마나(CheckCost)는 부모가 확인한다.
	if (!Super::CanActivateAbility(Handle, ActorInfo, SourceTags, TargetTags, OptionalRelevantTags))
	{
		// 쿨타임이 아닌데 비용이 모자라면 마나 부족이다.
		NotifyPerkFailed(ActorInfo, CheckCooldown(Handle, ActorInfo) && !CheckCost(Handle, ActorInfo));
		return false;
	}
	// bIsDead/bHasExtracted는 서버만 안다. 클라이언트가 먼저 움직였어도 서버가 거절하면 되돌려진다.
	const APawn* Pawn = ActorInfo ? Cast<APawn>(ActorInfo->AvatarActor.Get()) : nullptr;
	const AMainPlayerController* PC = Pawn ? Cast<AMainPlayerController>(Pawn->GetController()) : nullptr;
	return PC && !PC->bIsDead && !PC->bHasExtracted;
}

const FGameplayTagContainer* UGA_PerkSkillBase::GetCooldownTags() const
{
	return &CooldownTags;
}

void UGA_PerkSkillBase::ApplyCooldown(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo) const
{
	FPerkData PerkData;
	if (!FindPerkData(ActorInfo, PerkData) || PerkData.Cooldown <= 0.0f)
	{
		return;
	}
	const FGameplayEffectSpecHandle Spec = MakeOutgoingGameplayEffectSpec(UGE_Cooldown::StaticClass(), GetAbilityLevel(Handle, ActorInfo));
	if (Spec.IsValid())
	{
		Spec.Data->SetSetByCallerMagnitude(MainGameplayTags::Data_Cooldown_Duration.GetTag(), PerkData.Cooldown);
		Spec.Data->DynamicGrantedTags.AddTag(UPerkLoadoutComponent::GetCooldownTag(ActivePerkSlot));
		ApplyGameplayEffectSpecToOwner(Handle, ActorInfo, ActivationInfo, Spec);
	}
}

bool UGA_PerkSkillBase::CheckCost(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	FGameplayTagContainer* OptionalRelevantTags) const
{
	const UAbilitySystemComponent* ASC = ActorInfo ? ActorInfo->AbilitySystemComponent.Get() : nullptr;
	const UMainAttributeSet* Attributes = ASC ? ASC->GetSet<UMainAttributeSet>() : nullptr;
	FPerkData PerkData;
	return Attributes && FindPerkData(ActorInfo, PerkData) && Attributes->GetMana() >= PerkData.ManaCost;
}

void UGA_PerkSkillBase::ApplyCost(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo) const
{
	FPerkData PerkData;
	if (!FindPerkData(ActorInfo, PerkData) || PerkData.ManaCost <= 0.0f)
	{
		return;
	}
	const FGameplayEffectSpecHandle Spec = MakeOutgoingGameplayEffectSpec(UGE_ManaCost::StaticClass(), GetAbilityLevel(Handle, ActorInfo));
	if (Spec.IsValid())
	{
		Spec.Data->SetSetByCallerMagnitude(MainGameplayTags::Data_ManaCost.GetTag(), -PerkData.ManaCost);
		ApplyGameplayEffectSpecToOwner(Handle, ActorInfo, ActivationInfo, Spec);
	}
}

bool UGA_PerkSkillBase::FindPerkData(const FGameplayAbilityActorInfo* ActorInfo, FPerkData& OutData) const
{
	const APawn* Pawn = ActorInfo ? Cast<APawn>(ActorInfo->AvatarActor.Get()) : nullptr;
	const AController* Controller = Pawn ? Pawn->GetController() : nullptr;
	const UPerkLoadoutComponent* Loadout = Controller ? Controller->FindComponentByClass<UPerkLoadoutComponent>() : nullptr;
	const UGameInstance* GameInstance = Pawn ? Pawn->GetGameInstance() : nullptr;
	const UPerkDataManager* Manager = GameInstance ? GameInstance->GetSubsystem<UPerkDataManager>() : nullptr;
	return Loadout && Manager && Manager->GetPerkData(Loadout->GetEquippedPerk(ActivePerkSlot), OutData);
}

void UGA_PerkSkillBase::NotifyPerkFailed(const FGameplayAbilityActorInfo* ActorInfo, bool bNotEnoughMana) const
{
	const APawn* Pawn = ActorInfo ? Cast<APawn>(ActorInfo->AvatarActor.Get()) : nullptr;
	if (AMainPlayerController* PC = Pawn && Pawn->IsLocallyControlled() ? Cast<AMainPlayerController>(Pawn->GetController()) : nullptr)
	{
		PC->NotifySkillFailed(bNotEnoughMana, true);
	}
}

void UGA_PerkSkillBase::ExecutePerkCue(const FGameplayTag& CueTag, float RawMagnitude) const
{
	FGameplayCueParameters CueParams;
	CueParams.Instigator = GetAvatarActorFromActorInfo();
	CueParams.RawMagnitude = RawMagnitude;
	GetAbilitySystemComponentFromActorInfo()->ExecuteGameplayCue(CueTag, CueParams);
}
