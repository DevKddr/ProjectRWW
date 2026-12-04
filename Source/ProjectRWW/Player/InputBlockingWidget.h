// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "InputBlockingWidget.generated.h"

// 화면에 있는 동안 인게임 조작을 막는 위젯의 부모. 올라올 때와 내려갈 때를 엔진이 알려 준다.
UCLASS(Abstract)
class PROJECTRWW_API UInputBlockingWidget : public UUserWidget
{
	GENERATED_BODY()

protected:
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
};
