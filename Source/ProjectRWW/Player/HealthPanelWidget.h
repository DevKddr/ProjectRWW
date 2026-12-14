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

	// 체력, 최대 체력, 보호막, 보호막 상한 중 하나가 바뀌었을 때. 비율, 반올림, 연출은 BP가 맡는다.
	UFUNCTION(BlueprintImplementableEvent, Category = "Health")
	void ReceiveHealthChanged(float Health, float MaxHealth, float Shield, float MaxShield);

	// 보호막이 늘었을 때. 퍽, 아이템 등 출처와 상관없다. 화면 연출은 BP가 맡는다.
	UFUNCTION(BlueprintImplementableEvent, Category = "Health")
	void ReceiveShieldGained();

	// 마나나 최대 마나가 바뀌었을 때.
	UFUNCTION(BlueprintImplementableEvent, Category = "Health")
	void ReceiveManaChanged(float Mana, float MaxMana);

private:
	// 마지막으로 BP에 보낸 값. -1이면 아직 보낸 적 없음.
	float ShownHealth = -1.0f;
	float ShownMaxHealth = -1.0f;
	float ShownShield = -1.0f;
	float ShownMaxShield = -1.0f;
	float ShownMana = -1.0f;
	float ShownMaxMana = -1.0f;
};
