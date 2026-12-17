// Copyright Epic Games, Inc. All Rights Reserved.

#include "PerkSkill_PP_2.h"
#include "AbilitySystemComponent.h"
#include "Engine/GameInstance.h"
#include "GAS/GameplayEffects/GE_PerkSkill_PP_2.h"
#include "GAS/MainGameplayTags.h"
#include "Perks/PerkDataManager.h"
#include "Perks/PerkLoadoutComponent.h"
#include "Player/MainPlayerController.h"
#include "Player/MainPlayerState.h"

void PerkSkill_PP_2::Apply(AMainPlayerController& PC)
{
	AMainPlayerState* MainPS = PC.GetPlayerState<AMainPlayerState>();
	UAbilitySystemComponent* ASC = MainPS ? MainPS->GetAbilitySystemComponent() : nullptr;

	// 어느 패시브 칸에 있든 똑같이 동작한다.
	EPerkSlot Slot;
	if (!ASC || !PC.PerkLoadoutComponent || !PC.PerkLoadoutComponent->FindEquippedSlot(TEXT("PP_2"), Slot))
	{
		return;
	}

	const UGameInstance* GameInstance = PC.GetGameInstance();
	const UPerkDataManager* PerkDataManager = GameInstance ? GameInstance->GetSubsystem<UPerkDataManager>() : nullptr;
	FPerkData PerkData;
	float Bonus = 0.0f;
	if (!PerkDataManager || !PerkDataManager->GetPerkData(TEXT("PP_2"), PerkData)
		|| !PerkData.TryGetParam(TEXT("MaxHealthBonus"), Bonus))
	{
		return;
	}

	// 효과 클래스는 모두가 공유하는 고정 설계도라 JSON 값을 직접 넣을 수 없다. 이번에 거는 효과의
	// 사본(Spec)에 값을 담아 태그(칸 이름)로 넘기고, 나중에 찾아서 뗄 수 있게 분류 태그를 붙인다.
	FGameplayEffectSpecHandle Spec = ASC->MakeOutgoingSpec(UGE_PerkSkill_PP_2::StaticClass(), 1.0f, ASC->MakeEffectContext());
	Spec.Data->SetSetByCallerMagnitude(MainGameplayTags::Data_MaxHealthBonus.GetTag(), Bonus);
	Spec.Data->AddDynamicAssetTag(MainGameplayTags::Effect_Perk_Passive.GetTag());
	ASC->ApplyGameplayEffectSpecToSelf(*Spec.Data);
}
