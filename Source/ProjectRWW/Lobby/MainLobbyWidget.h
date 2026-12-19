// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Database/MainSessionServerStatusRepository.h"
#include "MainLobbyPlayerController.h"
#include "Perks/PerkData.h"
#include "MainLobbyWidget.generated.h"

UCLASS()
class PROJECTRWW_API UMainLobbyWidget : public UUserWidget
{
	GENERATED_BODY()

protected:
	virtual void NativeConstruct() override;

	UFUNCTION()
	void HandlePlayerRecordUpdated();

	UFUNCTION()
	void HandleSessionListUpdated();

	UFUNCTION()
	void HandlePerkLoadoutChanged();

public:
	// 장비 화면에서 지금 선택한 칸. BP의 EqPick이 부른다(0은 Active_1, 1은 Passive_1, 2는 Passive_2).
	UFUNCTION(BlueprintCallable, Category = "Lobby")
	void SetSelectedPerkSlot(EPerkSlot NewSlot);

	// Type(액티브/패시브)의 퍽 전부를 perks.json 순서대로, 선택한 칸 기준 상태를 계산해서 돌려준다.
	// 테스트 퍽(인덱스에 TEST가 들어간 것)은 출시 빌드에서 뺀다.
	UFUNCTION(BlueprintPure, Category = "Lobby")
	TArray<FPerkListEntry> GetPerkEntries(EPerkType Type) const;

	// 가운데 포인트 표시용: 지금 사용한 포인트와 한도.
	UFUNCTION(BlueprintPure, Category = "Lobby")
	int32 GetPerkCostUsed() const;

	UFUNCTION(BlueprintPure, Category = "Lobby")
	int32 GetPerkCostLimit() const;

	// 타일이 눌렸을 때 부른다. 설명창에 보여줄 퍽을 고른다. 같은 퍽을 다시 누르면 선택이 풀린다.
	UFUNCTION(BlueprintCallable, Category = "Lobby")
	void SelectPerk(FName PerkIndex);

	UFUNCTION(BlueprintPure, Category = "Lobby")
	FName GetSelectedPerkIndex() const { return SelectedPerkIndex; }

	// 선택한 퍽의 표시 값(설명창용). 선택이 없거나 목록에 없으면 false.
	UFUNCTION(BlueprintPure, Category = "Lobby")
	bool GetSelectedPerkEntry(FPerkListEntry& OutEntry) const;

	// 장비 화면 칸 표시용: 그 칸에 장착한 퍽의 표시 값. 빈 칸이면 false.
	UFUNCTION(BlueprintPure, Category = "Lobby")
	bool GetSlotPerkEntry(EPerkSlot PerkSlot, FPerkListEntry& OutEntry) const;

	// 설명창의 체크 원 버튼이 부른다. 선택한 퍽을 장착(Available)하거나 해제(Equipped)한다.
	UFUNCTION(BlueprintCallable, Category = "Lobby")
	void ToggleSelectedPerk();

	// Type 목록에서 퍽 하나의 표시 값을 찾는다. 상태 값은 지금 선택한 칸 기준이다.
	bool FindPerkEntry(FName PerkIndex, EPerkType Type, FPerkListEntry& OutEntry) const;

	// 지금 선택한 칸에 들어갈 퍽 종류(Q 칸이면 액티브, 나머지는 패시브).
	EPerkType GetSelectedPerkType() const { return GetSlotType(SelectedPerkSlot); }

	static EPerkType GetSlotType(EPerkSlot PerkSlot)
	{
		return (PerkSlot == EPerkSlot::Active_1) ? EPerkType::Active : EPerkType::Passive;
	}

	// 장착 목록이 서버에서 바뀌어 도착했다는 신호. 타일과 설명창이 자기 값을 다시 받는다.
	UPROPERTY(BlueprintAssignable, Category = "Lobby")
	FOnPerkLoadoutChanged OnPerkListChanged;

	// 선택한 퍽이 바뀌었다는 신호(선택, 선택 해제, 칸 변경).
	UPROPERTY(BlueprintAssignable, Category = "Lobby")
	FOnPerkLoadoutChanged OnPerkSelectionChanged;

	// 블루프린트에서 "닉네임 변경" 버튼 클릭 시, 입력창 텍스트를 넘겨서 호출한다.
	UFUNCTION(BlueprintCallable, Category = "Lobby")
	void OnSetNameClicked(const FString& NewName);

	// 블루프린트에서 "접속하기" 버튼 클릭 시 호출한다.
	UFUNCTION(BlueprintCallable, Category = "Lobby")
	void OnSearchSessionClicked();

	// 블루프린트에서 "새로고침" 버튼 클릭 시에만 호출한다 — Tick이나 타이머로 자동 호출하지
	// 말 것 (호출할 때마다 서버가 DB 파일을 열고 닫는다).
	UFUNCTION(BlueprintCallable, Category = "Lobby")
	void OnRefreshSessionListClicked();

	// PlayerController의 OnPlayerRecordUpdated가 발생할 때만 갱신된다(매 프레임 갱신 아님).
	// 사망 UI(UMainDeathWidget)와 같은 방식 - 레코드를 통째로 들고 있고, BP는 필드를
	// (PlayerID, PlayerName, Credit, KillCount ...) 꺼내서 텍스트에 바인딩한다.
	UPROPERTY(BlueprintReadOnly, Category = "Lobby")
	FMainPlayerRecord PlayerRecord;

	// 새 세션 목록이 도착하면 자동으로 채워진다. 블루프린트는 캐스트/바인딩 없이
	// 이 배열만 보면 된다.
	UPROPERTY(BlueprintReadOnly, Category = "Lobby")
	TArray<FMainSessionServerStatus> SessionList;

	// 블루프린트가 여기 바인딩해서 "목록이 갱신됐으니 UI 다시 그려라" 신호를 받는다.
	UPROPERTY(BlueprintAssignable, Category = "Lobby")
	FOnSessionListUpdated OnSessionListRefreshed;

private:
	// 장비 화면에서 선택한 칸. 목록 항목의 상태 계산과 클릭 처리의 기준이다.
	EPerkSlot SelectedPerkSlot = EPerkSlot::Active_1;

	// 설명창에 보여줄 퍽. 없으면 NAME_None. 칸을 바꾸면 비운다.
	FName SelectedPerkIndex;
};
