// Copyright Epic Games, Inc. All Rights Reserved.

#include "MainLobbyWidget.h"
#include "MainLobbyPlayerController.h"
#include "Perks/PerkDataManager.h"
#include "Engine/GameInstance.h"
#include "Engine/Texture2D.h"

void UMainLobbyWidget::NativeConstruct()
{
	Super::NativeConstruct();

	if (AMainLobbyPlayerController* PC = Cast<AMainLobbyPlayerController>(GetOwningPlayer()))
	{
		PC->OnPlayerRecordUpdated.AddDynamic(this, &UMainLobbyWidget::HandlePlayerRecordUpdated);
		HandlePlayerRecordUpdated(); // 위젯이 뜨기 전에 이미 도착해있던 값을 즉시 반영

		PC->OnSessionListUpdated.AddDynamic(this, &UMainLobbyWidget::HandleSessionListUpdated);

		if (PC->PerkLoadoutComponent)
		{
			PC->PerkLoadoutComponent->OnLoadoutChanged.AddDynamic(this, &UMainLobbyWidget::HandlePerkLoadoutChanged);
		}
	}
}

void UMainLobbyWidget::HandlePerkLoadoutChanged()
{
	OnPerkListChanged.Broadcast();
}

void UMainLobbyWidget::SetSelectedPerkSlot(EPerkSlot NewSlot)
{
	SelectedPerkSlot = NewSlot;

	// 퍽의 상태가 칸 기준으로 계산되므로, 칸이 바뀌면 설명창의 선택도 푼다.
	SelectedPerkIndex = NAME_None;
	OnPerkSelectionChanged.Broadcast();
}

void UMainLobbyWidget::SelectPerk(FName PerkIndex)
{
	SelectedPerkIndex = (SelectedPerkIndex == PerkIndex) ? FName() : PerkIndex;
	OnPerkSelectionChanged.Broadcast();
}

bool UMainLobbyWidget::FindPerkEntry(FName PerkIndex, EPerkType Type, FPerkListEntry& OutEntry) const
{
	for (const FPerkListEntry& Entry : GetPerkEntries(Type))
	{
		if (Entry.Index == PerkIndex)
		{
			OutEntry = Entry;
			return true;
		}
	}
	return false;
}

bool UMainLobbyWidget::GetSelectedPerkEntry(FPerkListEntry& OutEntry) const
{
	return !SelectedPerkIndex.IsNone() && FindPerkEntry(SelectedPerkIndex, GetSelectedPerkType(), OutEntry);
}

bool UMainLobbyWidget::GetSlotPerkEntry(EPerkSlot PerkSlot, FPerkListEntry& OutEntry) const
{
	const AMainLobbyPlayerController* PC = Cast<AMainLobbyPlayerController>(GetOwningPlayer());
	const UPerkLoadoutComponent* Loadout = PC ? PC->PerkLoadoutComponent.Get() : nullptr;
	const FName PerkIndex = Loadout ? Loadout->GetEquippedPerk(PerkSlot) : NAME_None;

	// 칸 3개를 한꺼번에 그리므로 선택한 칸이 아니라 그 칸의 종류로 찾는다.
	return !PerkIndex.IsNone() && FindPerkEntry(PerkIndex, GetSlotType(PerkSlot), OutEntry);
}

TArray<FPerkListEntry> UMainLobbyWidget::GetPerkEntries(EPerkType Type) const
{
	TArray<FPerkListEntry> Result;

	const AMainLobbyPlayerController* PC = Cast<AMainLobbyPlayerController>(GetOwningPlayer());
	const UPerkLoadoutComponent* Loadout = PC ? PC->PerkLoadoutComponent.Get() : nullptr;
	const UGameInstance* GameInstance = GetGameInstance();
	const UPerkDataManager* Manager = GameInstance ? GameInstance->GetSubsystem<UPerkDataManager>() : nullptr;
	if (!Loadout || !Manager)
	{
		return Result;
	}

	TArray<FPerkData> Perks;
	Manager->GetPerksOfType(Type, Perks);

	// 선택한 칸을 바꿀 때 쓸 수 있는 남은 포인트(그 칸의 지금 퍽 비용은 되돌려 받는다).
	const int32 Remaining = Loadout->GetEquipCostLimit() - Loadout->GetEquippedCostExcluding(SelectedPerkSlot);

	for (const FPerkData& Data : Perks)
	{
#if UE_BUILD_SHIPPING
		// 테스트 퍽은 출시 빌드 목록에서 숨긴다.
		if (Data.Index.ToString().Contains(TEXT("TEST")))
		{
			continue;
		}
#endif
		FPerkListEntry& Entry = Result.AddDefaulted_GetRef();
		Entry.Index = Data.Index;
		Entry.Name = Manager->GetPerkNameText(Data.Index);
		Entry.Description = Manager->GetPerkDescriptionText(Data.Index);
		Entry.Icon = Cast<UTexture2D>(Data.IconPath.TryLoad());

		// 데이터의 색은 화면에서 보는 값(sRGB)이라 FColor를 거쳐 바꾼다(PerkSlotWidget과 같은 방식).
		Entry.IconColor = (Data.IconColor.Len() == 7 && Data.IconColor.StartsWith(TEXT("#")))
			? FLinearColor(FColor::FromHex(Data.IconColor)) : FLinearColor::White;

		Entry.EquipCost = Data.EquipCost;
		Entry.RemainingPoints = Remaining;
		Entry.State = Loadout->GetEntryState(SelectedPerkSlot, Data.Index);
	}
	return Result;
}

int32 UMainLobbyWidget::GetPerkCostUsed() const
{
	const AMainLobbyPlayerController* PC = Cast<AMainLobbyPlayerController>(GetOwningPlayer());
	return (PC && PC->PerkLoadoutComponent) ? PC->PerkLoadoutComponent->GetEquippedCostTotal() : 0;
}

int32 UMainLobbyWidget::GetPerkCostLimit() const
{
	const AMainLobbyPlayerController* PC = Cast<AMainLobbyPlayerController>(GetOwningPlayer());
	return (PC && PC->PerkLoadoutComponent) ? PC->PerkLoadoutComponent->GetEquipCostLimit() : 0;
}

void UMainLobbyWidget::ToggleSelectedPerk()
{
	AMainLobbyPlayerController* PC = Cast<AMainLobbyPlayerController>(GetOwningPlayer());
	UPerkLoadoutComponent* Loadout = PC ? PC->PerkLoadoutComponent.Get() : nullptr;
	if (!Loadout || SelectedPerkIndex.IsNone())
	{
		return;
	}

	switch (Loadout->GetEntryState(SelectedPerkSlot, SelectedPerkIndex))
	{
	case EPerkEntryState::Available:
		Loadout->Server_EquipPerk(SelectedPerkSlot, SelectedPerkIndex);
		break;
	case EPerkEntryState::Equipped:
		Loadout->Server_UnequipPerk(SelectedPerkSlot);
		break;
	default:
		// 포인트 부족, 다른 칸에 장착 중, 잠김은 눌러도 아무 일 없다(서버도 같은 규칙으로 거절한다).
		break;
	}
}

void UMainLobbyWidget::HandlePlayerRecordUpdated()
{
	if (const AMainLobbyPlayerController* PC = Cast<AMainLobbyPlayerController>(GetOwningPlayer()))
	{
		PlayerRecord = PC->GetPlayerRecord();
	}
}

void UMainLobbyWidget::HandleSessionListUpdated()
{
	if (const AMainLobbyPlayerController* PC = Cast<AMainLobbyPlayerController>(GetOwningPlayer()))
	{
		SessionList = PC->GetCachedSessionList();
	}
	OnSessionListRefreshed.Broadcast();
}

void UMainLobbyWidget::OnSetNameClicked(const FString& NewName)
{
	if (AMainLobbyPlayerController* PC = Cast<AMainLobbyPlayerController>(GetOwningPlayer()))
	{
		PC->Server_SetPlayerName(NewName);
	}
}

void UMainLobbyWidget::OnSearchSessionClicked()
{
	if (AMainLobbyPlayerController* PC = Cast<AMainLobbyPlayerController>(GetOwningPlayer()))
	{
		PC->Server_SearchSession();
	}
}

void UMainLobbyWidget::OnRefreshSessionListClicked()
{
	if (AMainLobbyPlayerController* PC = Cast<AMainLobbyPlayerController>(GetOwningPlayer()))
	{
		PC->Server_RequestSessionList();
	}
}
