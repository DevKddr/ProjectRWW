// Copyright Epic Games, Inc. All Rights Reserved.

#include "PerkSlotWidget.h"
#include "PerkDataManager.h"
#include "Engine/GameInstance.h"
#include "Engine/Texture2D.h"
#include "GameFramework/PlayerController.h"

void UPerkSlotWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);

	// 특정 컨트롤러 클래스에 묶이지 않도록 컴포넌트로 찾는다(로비에서도 그대로 쓸 수 있다).
	const APlayerController* PC = GetOwningPlayer();
	const UPerkLoadoutComponent* Loadout = PC ? PC->FindComponentByClass<UPerkLoadoutComponent>() : nullptr;
	if (!Loadout)
	{
		return;
	}

	// 복제 값이 언제 도착할지 알 수 없어 매 프레임 확인하고, 바뀐 순간에만 아래를 실행한다.
	const FName PerkIndex = Loadout->GetEquippedPerk(PerkSlot);
	if (bHasShown && PerkIndex == ShownPerkIndex)
	{
		return;
	}
	bHasShown = true;
	ShownPerkIndex = PerkIndex;

	UTexture2D* Icon = nullptr;
	if (!PerkIndex.IsNone())
	{
		const UGameInstance* GameInstance = GetGameInstance();
		const UPerkDataManager* PerkDataManager = GameInstance ? GameInstance->GetSubsystem<UPerkDataManager>() : nullptr;
		FPerkData PerkData;
		if (PerkDataManager && PerkDataManager->GetPerkData(PerkIndex, PerkData))
		{
			Icon = Cast<UTexture2D>(PerkData.IconPath.TryLoad());
		}

		if (!Icon)
		{
			UE_LOG(LogTemp, Warning, TEXT("[ProjectRWW][Perk] 아이콘을 불러오지 못함: %s"), *PerkIndex.ToString());
		}
	}

	ReceivePerkChanged(Icon);
}
