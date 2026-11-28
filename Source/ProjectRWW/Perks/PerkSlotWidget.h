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

protected:
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

	// 보여줄 퍽이 바뀌었을 때. Icon이 없으면 BP는 빈 칸으로 표시한다.
	UFUNCTION(BlueprintImplementableEvent, Category = "Perk")
	void ReceivePerkChanged(UTexture2D* Icon);

private:
	FName ShownPerkIndex;

	// 빈 칸(None)도 처음 한 번은 BP에 알려야 해서 따로 둔다.
	bool bHasShown = false;
};
