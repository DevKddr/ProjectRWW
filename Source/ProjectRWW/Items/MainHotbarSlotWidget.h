// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "MainInventorySlotWidget.h"
#include "GameplayTagContainer.h"
#include "MainHotbarSlotWidget.generated.h"

// 핫바 전용 슬롯 위젯. 부모(UMainInventorySlotWidget)의 아이콘/드래그앤드랍 로직은
// 그대로 물려받고, 스킬 두 개의 쿨타임과 선택 상태를 BP에 알린다. 순수 로컬 UI다.
UCLASS()
class PROJECTRWW_API UMainHotbarSlotWidget : public UMainInventorySlotWidget
{
	GENERATED_BODY()

public:
	virtual void SetSlotData(int32 InSlotIndex, const FInventorySlot& SlotData) override;

protected:
	virtual void NativeConstruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
	virtual void NativeDestruct() override;

	// 칸의 아이템이 바뀌었을 때(처음 한 번 포함).
	UFUNCTION(BlueprintImplementableEvent, Category = "Hotbar")
	void ReceiveSlotItemChanged(bool bHasItem);

	// 이 칸이 장착 칸이 되었거나 해제되었을 때(처음 한 번 포함).
	UFUNCTION(BlueprintImplementableEvent, Category = "Hotbar")
	void ReceiveSelectedChanged(bool bSelected);

	// 값이 바뀔 때(쿨타임 중에는 매 프레임). Progress: 쿨타임 중이면 0(막 시작)~1(완료), 아니면 -1. Seconds: 남은 초(올림), 아니면 0.
	UFUNCTION(BlueprintImplementableEvent, Category = "Hotbar")
	void ReceiveCooldownChanged(float PrimaryProgress, int32 PrimarySeconds,
		float SecondaryProgress, int32 SecondarySeconds);

	// 스킬을 발동함(쿨타임이 없는 스킬 포함). 장착 칸에만 온다.
	UFUNCTION(BlueprintImplementableEvent, Category = "Hotbar")
	void ReceiveSkillUsed(bool bSecondary);

	// 장착 칸의 스킬 사용이 거부됐을 때.
	UFUNCTION(BlueprintImplementableEvent, Category = "Hotbar")
	void ReceiveSkillFailed();

	// 쿨타임이 끝남. BP는 완료 연출을 재생한다.
	UFUNCTION(BlueprintImplementableEvent, Category = "Hotbar")
	void ReceiveSkillReady(bool bSecondary);

private:
	// 컨트롤러가 실패를 알리면, 이 칸이 장착 칸일 때만 BP에 넘긴다.
	void HandleSkillFailed();
	FDelegateHandle SkillFailedHandle;

	// 지금 쿨타임 상태를 읽어 BP에 알린다.
	void RefreshCooldowns();

	// 이 칸의 SlotIndex가 인벤토리의 장착 칸과 같은지.
	bool IsEquippedSlot() const;

	// 발동 횟수가 늘었으면, 이 칸이 장착 칸일 때 발동 연출을 알린다.
	void CheckSkillUsed();
	int32 SeenUseCounts[2] = { 0, 0 };
	bool bHasSeenUseCounts = false;

	// 0 = 주 스킬, 1 = 보조 스킬. 스킬이 없으면 빈 태그.
	FGameplayTag CooldownTags[2];
	bool bCooling[2] = { false, false };

	// 아이템이 바뀐 직후나 화면에 다시 붙은 직후의 첫 확인에서는 연출하지 않는다.
	bool bHasReadCooldown = false;

	// 마지막으로 BP에 보낸 값.
	float SentProgress[2] = { -1.0f, -1.0f };
	int32 SentSeconds[2] = { 0, 0 };
	bool bHasSentCooldown = false;

	FName ShownItemIndex;
	bool bHasShownItem = false;
	bool bShownSelected = false;
	bool bHasShownSelected = false;
};
