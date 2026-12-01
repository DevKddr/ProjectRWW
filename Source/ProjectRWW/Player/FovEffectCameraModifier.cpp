// Copyright Epic Games, Inc. All Rights Reserved.

#include "FovEffectCameraModifier.h"
#include "Camera/CameraTypes.h"
#include "Camera/PlayerCameraManager.h"
#include "GameFramework/PlayerController.h"

void UFovEffectCameraModifier::Play(APlayerController* PlayerController, float FovOffset, float HoldTime, float RiseTime, float FallTime)
{
	if (!PlayerController || !PlayerController->IsLocalController() || !PlayerController->PlayerCameraManager)
	{
		return;
	}

	APlayerCameraManager* CameraManager = PlayerController->PlayerCameraManager;
	UCameraModifier* Found = CameraManager->FindCameraModifierByClass(StaticClass());
	if (!Found)
	{
		Found = CameraManager->AddNewCameraModifier(StaticClass());
	}
	UFovEffectCameraModifier* Effect = Cast<UFovEffectCameraModifier>(Found);
	if (!Effect)
	{
		return;
	}

	Effect->PeakOffset = FovOffset;
	Effect->HoldEndTime = HoldTime;
	Effect->RiseDuration = FMath::Max(RiseTime, KINDA_SMALL_NUMBER);
	Effect->FallDuration = FMath::Max(FallTime, KINDA_SMALL_NUMBER);
	Effect->Elapsed = 0.0f;
	Effect->bPlaying = true;
	Effect->EnableModifier();
}

bool UFovEffectCameraModifier::ModifyCamera(float DeltaTime, FMinimalViewInfo& InOutPOV)
{
	Super::ModifyCamera(DeltaTime, InOutPOV);
	if (!bPlaying)
	{
		return false;
	}
	Elapsed += DeltaTime;

	// 0 = 원래 시야, 1 = 최대. 빠르게 변하고, 유지한 뒤, 부드럽게 돌아온다.
	float Weight = 1.0f;
	if (Elapsed < RiseDuration)
	{
		Weight = FMath::InterpEaseOut(0.0f, 1.0f, Elapsed / RiseDuration, 2.0f);
	}
	else if (Elapsed > HoldEndTime)
	{
		Weight = 1.0f - FMath::InterpEaseInOut(0.0f, 1.0f, FMath::Clamp((Elapsed - HoldEndTime) / FallDuration, 0.0f, 1.0f), 2.0f);
	}
	InOutPOV.FOV += PeakOffset * Weight;

	if (Elapsed >= HoldEndTime + FallDuration)
	{
		bPlaying = false;
		DisableModifier(true);
	}
	return false;
}
