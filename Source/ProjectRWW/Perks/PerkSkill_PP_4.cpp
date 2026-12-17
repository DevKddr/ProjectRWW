// Copyright Epic Games, Inc. All Rights Reserved.

#include "PerkSkill_PP_4.h"
#include "AbilitySystemComponent.h"
#include "Engine/GameInstance.h"
#include "GameFramework/Pawn.h"
#include "GAS/MainGameplayTags.h"
#include "GAS/ShieldSystem.h"
#include "Perks/PerkDataManager.h"
#include "Perks/PerkLoadoutComponent.h"
#include "Player/MainPlayerController.h"
#include "Player/MainPlayerState.h"

void PerkSkill_PP_4::OnKill(AMainPlayerController& Killer)
{
	AMainPlayerState* MainPS = Killer.GetPlayerState<AMainPlayerState>();
	UAbilitySystemComponent* ASC = MainPS ? MainPS->GetAbilitySystemComponent() : nullptr;
	// 동시에 죽어서 폰이 없으면 지급하지 않는다(보호막은 사망 때 어차피 사라진다).
	APawn* Pawn = Killer.GetPawn();

	// 어느 패시브 칸에 있든 똑같이 동작한다.
	EPerkSlot Slot;
	if (!ASC || !Pawn || !Killer.PerkLoadoutComponent || !Killer.PerkLoadoutComponent->FindEquippedSlot(TEXT("PP_4"), Slot))
	{
		return;
	}

	const UGameInstance* GameInstance = Killer.GetGameInstance();
	const UPerkDataManager* PerkDataManager = GameInstance ? GameInstance->GetSubsystem<UPerkDataManager>() : nullptr;
	FPerkData PerkData;
	float Amount = 0.0f;
	float Duration = 0.0f;
	if (!PerkDataManager || !PerkDataManager->GetPerkData(TEXT("PP_4"), PerkData)
		|| !PerkData.TryGetParam(TEXT("ShieldAmount"), Amount) || Amount <= 0.0f
		// ShieldDuration 0은 영구 보호막. 음수는 설정 실수다.
		|| !PerkData.TryGetParam(TEXT("ShieldDuration"), Duration) || Duration < 0.0f)
	{
		return;
	}

	ShieldSystem::Grant(*ASC, Amount, Duration);

	// 보호막을 얻었다는 연출. 소리와 화면 효과는 큐 에셋이 정한다.
	FGameplayCueParameters CueParams;
	CueParams.Instigator = Pawn;
	ASC->ExecuteGameplayCue(MainGameplayTags::GameplayCue_Perk_PP_4.GetTag(), CueParams);

	// 퍽 칸의 발동 연출. 쿨타임과 지속시간이 없는 퍽은 이 알림으로 칸이 반응한다.
	Killer.PerkLoadoutComponent->Client_NotifyPerkTriggered(Slot);
}
