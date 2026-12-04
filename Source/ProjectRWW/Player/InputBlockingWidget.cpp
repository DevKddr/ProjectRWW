// Copyright Epic Games, Inc. All Rights Reserved.

#include "InputBlockingWidget.h"
#include "Player/MainPlayerController.h"

void UInputBlockingWidget::NativeConstruct()
{
	Super::NativeConstruct();
	if (AMainPlayerController* PC = GetOwningPlayer<AMainPlayerController>())
	{
		PC->AddGameplayInputBlock(this);
	}
}

void UInputBlockingWidget::NativeDestruct()
{
	if (AMainPlayerController* PC = GetOwningPlayer<AMainPlayerController>())
	{
		PC->RemoveGameplayInputBlock(this);
	}
	Super::NativeDestruct();
}
