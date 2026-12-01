// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Camera/CameraModifier.h"
#include "FovEffectCameraModifier.generated.h"

class APlayerController;

// 시야를 잠깐 바꿨다 되돌리는 카메라 효과. 필요한 기능이 값만 넘겨 쓴다. 순수 로컬 연출이다.
// 카메라의 FOV 값(ADS 줌)은 바꾸지 않고 최종 시점에 더하므로 서로 덮어쓰지 않는다.
UCLASS()
class PROJECTRWW_API UFovEffectCameraModifier : public UCameraModifier
{
	GENERATED_BODY()

public:
	// 이 컨트롤러의 화면에 효과를 처음부터 재생한다. 내 화면이 아니면 아무 일도 하지 않는다.
	// FovOffset: 더할 시야(도, 음수면 좁아짐). HoldTime: 시작부터 최대 시야를 유지하는 끝 시점(초).
	// RiseTime, FallTime: 변하는 시간과 돌아오는 시간(초).
	static void Play(APlayerController* PlayerController, float FovOffset, float HoldTime, float RiseTime = 0.05f, float FallTime = 0.25f);

	virtual bool ModifyCamera(float DeltaTime, struct FMinimalViewInfo& InOutPOV) override;

private:
	bool bPlaying = false;
	float Elapsed = 0.0f;
	float PeakOffset = 0.0f;
	float HoldEndTime = 0.0f;
	float RiseDuration = 0.0f;
	float FallDuration = 0.0f;
};
