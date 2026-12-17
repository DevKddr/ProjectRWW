// Copyright Epic Games, Inc. All Rights Reserved.

#include "PerkSkill_PP_6.h"
#include "AbilitySystemComponent.h"
#include "Engine/GameInstance.h"
#include "GameFramework/Pawn.h"
#include "GAS/GameplayEffects/GE_PerkSkill_PP_6.h"
#include "GAS/HealSystem.h"
#include "GAS/MainGameplayTags.h"
#include "Perks/PerkDataManager.h"
#include "Perks/PerkLoadoutComponent.h"
#include "Player/MainPlayerController.h"
#include "Player/MainPlayerState.h"

void PerkSkill_PP_6::OnKill(AMainPlayerController& Killer)
{
	AMainPlayerState* MainPS = Killer.GetPlayerState<AMainPlayerState>();
	UAbilitySystemComponent* ASC = MainPS ? MainPS->GetAbilitySystemComponent() : nullptr;
	// 동시에 죽어서 폰이 없으면 지급하지 않는다.
	APawn* Pawn = Killer.GetPawn();

	// 어느 패시브 칸에 있든 똑같이 동작한다.
	EPerkSlot Slot;
	if (!ASC || !Pawn || !Killer.PerkLoadoutComponent || !Killer.PerkLoadoutComponent->FindEquippedSlot(TEXT("PP_6"), Slot))
	{
		return;
	}

	const UGameInstance* GameInstance = Killer.GetGameInstance();
	const UPerkDataManager* PerkDataManager = GameInstance ? GameInstance->GetSubsystem<UPerkDataManager>() : nullptr;
	FPerkData PerkData;
	float HealTotal = 0.0f;
	float HealDuration = 0.0f;
	float BuffDuration = 0.0f;
	float FireRateMultiplier = 1.0f;
	float MoveSpeedMultiplier = 1.0f;
	if (!PerkDataManager || !PerkDataManager->GetPerkData(TEXT("PP_6"), PerkData)
		|| !PerkData.TryGetParam(TEXT("HealTotal"), HealTotal) || HealTotal <= 0.0f
		|| !PerkData.TryGetParam(TEXT("HealDuration"), HealDuration) || HealDuration <= 0.0f
		|| !PerkData.TryGetParam(TEXT("BuffDuration"), BuffDuration) || BuffDuration <= 0.0f
		|| !PerkData.TryGetParam(TEXT("FireRateMultiplier"), FireRateMultiplier)
		|| !PerkData.TryGetParam(TEXT("MoveSpeedMultiplier"), MoveSpeedMultiplier))
	{
		return;
	}

	// 연속 처치: 남은 회복과 버프를 지우고 처음부터 다시 건다. 버프가 중첩되지 않는다.
	ASC->RemoveActiveEffectsWithTags(FGameplayTagContainer(MainGameplayTags::Effect_Perk_PP_6.GetTag()));

	// 두 효과 모두 같은 분류 태그(다시 찾기)와 사망 정리 태그(죽으면 사라짐)를 붙인다.
	FGameplayTagContainer EffectTags;
	EffectTags.AddTag(MainGameplayTags::Effect_Perk_PP_6.GetTag());
	EffectTags.AddTag(MainGameplayTags::Effect_ClearOnDeath.GetTag());

	HealSystem::HealOverTime(*ASC, HealTotal, HealDuration, EffectTags);

	FGameplayEffectSpecHandle BuffSpec = ASC->MakeOutgoingSpec(UGE_PerkSkill_PP_6::StaticClass(), 1.0f, ASC->MakeEffectContext());
	BuffSpec.Data->SetSetByCallerMagnitude(MainGameplayTags::Data_PerkBuffDuration.GetTag(), BuffDuration);
	BuffSpec.Data->SetSetByCallerMagnitude(MainGameplayTags::Data_MoveSpeedMultiplier.GetTag(), MoveSpeedMultiplier);
	BuffSpec.Data->SetSetByCallerMagnitude(MainGameplayTags::Data_FireRateMultiplier.GetTag(), FireRateMultiplier);
	for (const FGameplayTag& Tag : EffectTags)
	{
		BuffSpec.Data->AddDynamicAssetTag(Tag);
	}
	// 칸 게이지: 이 칸의 활성화 태그를 버프 지속시간 동안 부여한다. 칸 위젯이 이 효과의 남은 시간으로 게이지를 줄인다.
	BuffSpec.Data->DynamicGrantedTags.AddTag(UPerkLoadoutComponent::GetActiveTag(Slot));
	ASC->ApplyGameplayEffectSpecToSelf(*BuffSpec.Data);

	// 보상을 얻었다는 연출. 소리와 화면 효과는 큐 에셋이 정한다.
	FGameplayCueParameters CueParams;
	CueParams.Instigator = Pawn;
	ASC->ExecuteGameplayCue(MainGameplayTags::GameplayCue_Perk_PP_6.GetTag(), CueParams);

	// 퍽 칸의 발동 연출.
	Killer.PerkLoadoutComponent->Client_NotifyPerkTriggered(Slot);
}
