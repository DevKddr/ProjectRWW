// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "PerkLoadoutComponent.h"
#include "PerkSlotWidget.generated.h"

class UTexture2D;

// HUD의 퍽 칸 하나. 위젯 하나가 슬롯 하나를 맡는다. 순수 로컬 UI다.
UCLASS()
class PROJECTRWW_API UPerkSlotWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	// 이 칸이 보여줄 슬롯. 다른 위젯에 배치할 때 디테일 패널에서 칸마다 지정한다.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Perk")
	EPerkSlot PerkSlot = EPerkSlot::Active_1;

	// 쿨타임의 남은 시간이 이 값 이하이면 소수 한 자리로 표시한다.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Perk")
	float DecimalThresholdSeconds = 1.0f;

protected:
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

	// 퍽 데이터에 색이 없을 때 쓰는 색.
	UPROPERTY(EditDefaultsOnly, Category = "Perk")
	FLinearColor DefaultAccentColor = FLinearColor(0.871f, 0.485f, 0.091f);

	// 보여줄 퍽이 바뀌었을 때. Icon이 없으면 BP는 빈 칸으로 표시한다. AccentColor는 그 퍽의 색이다.
	UFUNCTION(BlueprintImplementableEvent, Category = "Perk")
	void ReceivePerkChanged(UTexture2D* Icon, FLinearColor AccentColor);

	// 쿨타임이 시작될 때 한 번. bPlayUseEffect가 참이면(지속시간 없는 퍽) 발동 연출을 재생한다.
	UFUNCTION(BlueprintImplementableEvent, Category = "Perk")
	void ReceiveCooldownStarted(bool bPlayUseEffect);

	// 쿨타임 중 매 프레임. Ratio: 0(막 시작)~1(완료). RemainingText: 남은 초.
	UFUNCTION(BlueprintImplementableEvent, Category = "Perk")
	void ReceiveCooldownChanged(float Ratio, const FText& RemainingText);

	// 쿨타임 표시를 지울 때 한 번. bPlayReadyEffect가 참이면 BP가 완료 애니메이션을 재생한다(해제한 경우는 거짓).
	UFUNCTION(BlueprintImplementableEvent, Category = "Perk")
	void ReceiveCooldownEnded(bool bPlayReadyEffect);

	// 활성화가 시작되거나 갱신될 때 한 번.
	UFUNCTION(BlueprintImplementableEvent, Category = "Perk")
	void ReceiveActiveStarted();

	// 활성화 중 매 프레임. RemainingRatio: 1(막 시작)~0(끝). RemainingText: 남은 초.
	UFUNCTION(BlueprintImplementableEvent, Category = "Perk")
	void ReceiveActiveChanged(float RemainingRatio, const FText& RemainingText);

	// 활성화가 끝날 때 한 번. bPlayReadyEffect가 참이면(쿨다운 없이 바로 다시 쓸 수 있으면) BP가 완료 애니메이션을 재생한다.
	UFUNCTION(BlueprintImplementableEvent, Category = "Perk")
	void ReceiveActiveEnded(bool bPlayReadyEffect);

	// 남는 효과가 없는 퍽이 발동했을 때. BP는 발동 애니메이션만 재생한다.
	UFUNCTION(BlueprintImplementableEvent, Category = "Perk")
	void ReceivePerkTriggered();

private:
	void UpdateIcon(FName PerkIndex);
	void UpdateActive(FName PerkIndex);
	void UpdateCooldown(FName PerkIndex);
	void UpdateTrigger(int32 TriggerCount);

	FName ShownPerkIndex;

	// 빈 칸(None)도 처음 한 번은 BP에 알려야 해서 따로 둔다.
	bool bHasShown = false;

	bool bCoolingDown = false;
	bool bActive = false;
	bool bShownPerkHasDuration = false;
	bool bShownPerkHasCooldown = false;
	float LastActiveRemaining = 0.0f;

	// 처음 읽기 전에는 INDEX_NONE.
	int32 LastTriggerCount = INDEX_NONE;
};
