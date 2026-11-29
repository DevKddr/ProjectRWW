// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "HealthPanelWidget.generated.h"

// HUD 왼쪽 아래의 체력/보호막/마나 패널. 값이 바뀔 때만 BP에 알린다. 순수 로컬 UI다.
UCLASS()
class PROJECTRWW_API UHealthPanelWidget : public UUserWidget
{
	GENERATED_BODY()

protected:
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

	// 체력, 최대 체력, 보호막 중 하나가 바뀌었을 때.
	// 비율 3개는 바 전체 길이를 1로 본 값이다. 체력+보호막이 최대 체력을 넘으면 그 합을 전체로 삼는다.
	// HealthRatio: 체력 길이. ShieldRatio: 체력 뒤에 붙는 보호막 길이.
	// MaxHealthRatio: 최대 체력 위치. 바의 칸을 나누는 기준이다.
	UFUNCTION(BlueprintImplementableEvent, Category = "Health")
	void ReceiveHealthChanged(float HealthRatio, float ShieldRatio, float MaxHealthRatio,
		int32 Health, int32 MaxHealth, int32 Shield);

	// 마나나 최대 마나가 바뀌었을 때. Ratio: 현재 마나 / 최대 마나(0~1).
	UFUNCTION(BlueprintImplementableEvent, Category = "Health")
	void ReceiveManaChanged(float Ratio, int32 Mana);

private:
	// 마지막으로 BP에 보낸 값. -1이면 아직 보낸 적 없음.
	float ShownHealth = -1.0f;
	float ShownMaxHealth = -1.0f;
	float ShownShield = -1.0f;
	float ShownMana = -1.0f;
	float ShownMaxMana = -1.0f;
};
