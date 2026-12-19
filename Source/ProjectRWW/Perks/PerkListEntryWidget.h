// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "PerkListEntry.h"
#include "PerkListEntryWidget.generated.h"

class UMainLobbyWidget;

// 장비 화면 목록의 항목 하나. 값은 C++가 완성해서 주고, 블루프린트(자식)는 표시만 한다.
UCLASS(Abstract)
class PROJECTRWW_API UPerkListEntryWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	// 목록을 만드는 로비 위젯이 항목을 만든 직후 부른다. InEntry: 표시할 값, InOwner: 클릭을 알릴 로비 위젯.
	UFUNCTION(BlueprintCallable, Category = "Perk")
	void Setup(const FPerkListEntry& InEntry, UMainLobbyWidget* InOwner);

	// 블루프린트의 버튼 OnClicked에 연결한다.
	UFUNCTION(BlueprintCallable, Category = "Perk")
	void NotifyClicked();

protected:
	virtual void NativeDestruct() override;

	// 값이 들어왔을 때(처음, 장착이 바뀐 뒤). 블루프린트는 이름/설명/아이콘/색/비용/상태를 표시만 한다.
	// 같은 위젯이 여러 번 받으므로 상태마다 보이는 모습을 매번 전부 지정해야 한다(이전 상태가 남지 않게).
	UFUNCTION(BlueprintImplementableEvent, Category = "Perk")
	void ReceiveEntry(const FPerkListEntry& Entry);

	// 설명창에 보여줄 퍽이 바뀔 때. 블루프린트는 선택 테두리만 켜고 끈다.
	UFUNCTION(BlueprintImplementableEvent, Category = "Perk")
	void ReceiveSelected(bool bSelected);

private:
	UFUNCTION()
	void HandleLoadoutChanged();

	UFUNCTION()
	void HandleSelectionChanged();

	// 이벤트 매개변수 Entry(ReceiveEntry)와 이름이 겹치지 않게 CurrentEntry로 둔다(겹치면 C4458).
	FPerkListEntry CurrentEntry;
	TWeakObjectPtr<UMainLobbyWidget> Owner;
};
