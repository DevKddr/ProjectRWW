// Copyright Epic Games, Inc. All Rights Reserved.

#include "HitFeedbackCameraModifier.h"

void UHitFeedbackCameraModifier::ModifyPostProcess(float DeltaTime, float& PostProcessBlendWeight, FPostProcessSettings& PostProcessSettings)
{
	if (Desaturation <= 0.0f && ContrastBoost <= 0.0f)
	{
		return;
	}

	PostProcessSettings.bOverride_ColorSaturation = true;
	PostProcessSettings.ColorSaturation = FVector4(1.0, 1.0, 1.0, 1.0 - Desaturation);
	PostProcessSettings.bOverride_ColorContrast = true;
	PostProcessSettings.ColorContrast = FVector4(1.0, 1.0, 1.0, 1.0 + ContrastBoost);
	PostProcessBlendWeight = 1.0f;
}
