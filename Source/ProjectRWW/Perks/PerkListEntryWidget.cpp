// Copyright Epic Games, Inc. All Rights Reserved.

#include "PerkListEntryWidget.h"
#include "Lobby/MainLobbyWidget.h"

void UPerkListEntryWidget::Setup(const FPerkListEntry& InEntry, UMainLobbyWidget* InOwner)
{
	CurrentEntry = InEntry;
	Owner = InOwner;

	if (InOwner)
	{
		// 장착이 바뀌거나 선택이 바뀌어도 목록을 다시 만들지 않고 타일이 스스로 갱신한다(스크롤 위치 유지).
		InOwner->OnPerkListChanged.AddUniqueDynamic(this, &UPerkListEntryWidget::HandleLoadoutChanged);
		InOwner->OnPerkSelectionChanged.AddUniqueDynamic(this, &UPerkListEntryWidget::HandleSelectionChanged);
	}

	ReceiveEntry(CurrentEntry);
	HandleSelectionChanged();
}

void UPerkListEntryWidget::NativeDestruct()
{
	if (UMainLobbyWidget* OwnerWidget = Owner.Get())
	{
		OwnerWidget->OnPerkListChanged.RemoveDynamic(this, &UPerkListEntryWidget::HandleLoadoutChanged);
		OwnerWidget->OnPerkSelectionChanged.RemoveDynamic(this, &UPerkListEntryWidget::HandleSelectionChanged);
	}
	Super::NativeDestruct();
}

void UPerkListEntryWidget::HandleLoadoutChanged()
{
	const UMainLobbyWidget* OwnerWidget = Owner.Get();
	FPerkListEntry NewEntry;
	if (OwnerWidget && OwnerWidget->FindPerkEntry(CurrentEntry.Index, OwnerWidget->GetSelectedPerkType(), NewEntry))
	{
		CurrentEntry = NewEntry;
		ReceiveEntry(CurrentEntry);
	}
}

void UPerkListEntryWidget::HandleSelectionChanged()
{
	const UMainLobbyWidget* OwnerWidget = Owner.Get();
	ReceiveSelected(OwnerWidget && OwnerWidget->GetSelectedPerkIndex() == CurrentEntry.Index);
}

void UPerkListEntryWidget::NotifyClicked()
{
	// 눌러도 바로 장착하지 않는다. 설명창에 보여줄 퍽으로 고르고, 장착은 설명창 버튼이 한다.
	if (UMainLobbyWidget* OwnerWidget = Owner.Get())
	{
		OwnerWidget->SelectPerk(CurrentEntry.Index);
	}
}
