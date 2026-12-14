// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Camera/CameraModifier.h"
#include "HitFeedbackCameraModifier.generated.h"

// 체력에 비례해 게임 화면의 채도를 줄인다. UI는 후처리 밖이라 영향받지 않는다.
UCLASS()
class PROJECTRWW_API UHitFeedbackCameraModifier : public UCameraModifier
{
	GENERATED_BODY()

public:
	// 둘 다 0이면 레벨의 색 보정을 건드리지 않는다.
	float Desaturation = 0.0f;
	float ContrastBoost = 0.0f;

	virtual void ModifyPostProcess(float DeltaTime, float& PostProcessBlendWeight, FPostProcessSettings& PostProcessSettings) override;
};
