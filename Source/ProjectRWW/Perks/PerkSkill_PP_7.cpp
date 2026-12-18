// Copyright Epic Games, Inc. All Rights Reserved.

#include "PerkSkill_PP_7.h"
#include "Engine/GameInstance.h"
#include "GAS/MainAttributeSet.h"
#include "Perks/PerkDataManager.h"
#include "Perks/PerkLoadoutComponent.h"
#include "Player/MainCharacter.h"
#include "Player/MainPlayerController.h"

float PerkSkill_PP_7::GetDamageMultiplier(AController* Shooter, const AActor* Victim)
{
	AMainPlayerController* ShooterPC = Cast<AMainPlayerController>(Shooter);
	const AMainCharacter* VictimCharacter = Cast<AMainCharacter>(Victim);
	const UMainAttributeSet* VictimAttributes = VictimCharacter ? VictimCharacter->GetMainAttributeSet() : nullptr;

	// 보호막 없는 적이 대부분이라 싼 검사를 먼저 해서 대부분 여기서 끝낸다.
	if (!ShooterPC || !ShooterPC->PerkLoadoutComponent || !VictimAttributes || VictimAttributes->GetShield() <= 0.0f)
	{
		return 1.0f;
	}

	// 자기 자신이 낸 피해(디버그 명령 등)에는 적용하지 않는다.
	if (ShooterPC->GetPawn() == Victim)
	{
		return 1.0f;
	}

	// 어느 패시브 칸에 있든 똑같이 동작한다. 칸 번호는 쓰지 않는다.
	EPerkSlot Slot;
	if (!ShooterPC->PerkLoadoutComponent->FindEquippedSlot(TEXT("PP_7"), Slot))
	{
		return 1.0f;
	}

	const UGameInstance* GameInstance = ShooterPC->GetGameInstance();
	const UPerkDataManager* PerkDataManager = GameInstance ? GameInstance->GetSubsystem<UPerkDataManager>() : nullptr;
	float Multiplier = 0.0f;
	if (!PerkDataManager || !PerkDataManager->TryGetPerkParam(TEXT("PP_7"), TEXT("ShieldedDamageMultiplier"), Multiplier) || Multiplier <= 0.0f)
	{
		return 1.0f;
	}

	return Multiplier;
}
