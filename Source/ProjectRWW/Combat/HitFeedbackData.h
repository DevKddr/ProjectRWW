// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "HitFeedbackData.generated.h"

class UMaterialInterface;

// 피격 화면 연출(UHitFeedbackComponent)의 튜닝 값. 시간은 초, 체력 기준은 HP 값이다.
UCLASS()
class PROJECTRWW_API UHitFeedbackData : public UDataAsset
{
	GENERATED_BODY()

public:
	// 비네트·플래시·방향 표시 색.
	UPROPERTY(EditDefaultsOnly, Category = "Look")
	FColor HitColor = FColor(179, 18, 26);

	// 모든 붉은 레이어 알파에 곱한다.
	UPROPERTY(EditDefaultsOnly, Category = "Look", meta = (ClampMin = "0.1", ClampMax = "1.0"))
	float Strength = 0.6f;

	UPROPERTY(EditDefaultsOnly, Category = "Look")
	TObjectPtr<UMaterialInterface> ScreenMaterial;

	UPROPERTY(EditDefaultsOnly, Category = "Look")
	TObjectPtr<UMaterialInterface> IndicatorMaterial;

	// 마지막 피해 후 비네트와 방향 표시를 유지하는 시간.
	UPROPERTY(EditDefaultsOnly, Category = "Timing", meta = (ClampMin = "0.1", ClampMax = "1.0"))
	float UnderFireHold = 0.32f;

	// 플래시·색수차·스윕 라인을 다시 재생하기까지의 최소 간격.
	UPROPERTY(EditDefaultsOnly, Category = "Timing", meta = (ClampMin = "0.0", ClampMax = "1.5"))
	float MajorCooldown = 0.5f;

	UPROPERTY(EditDefaultsOnly, Category = "Timing", meta = (ClampMin = "0.2", ClampMax = "1.5"))
	float VignetteFadeOut = 0.7f;

	UPROPERTY(EditDefaultsOnly, Category = "Timing")
	float FlashDuration = 0.16f;

	UPROPERTY(EditDefaultsOnly, Category = "Timing")
	float FringeDuration = 0.26f;

	UPROPERTY(EditDefaultsOnly, Category = "Timing")
	float SweepDuration = 0.3f;

	UPROPERTY(EditDefaultsOnly, Category = "Indicator")
	bool bShowIndicator = true;

	UPROPERTY(EditDefaultsOnly, Category = "Indicator", meta = (ClampMin = "0.3", ClampMax = "2.0"))
	float IndicatorFadeOut = 0.9f;

	// 이 값 이하에서 맥동 비네트가 켜진다.
	UPROPERTY(EditDefaultsOnly, Category = "LowHealth")
	float LowHealthThreshold = 30.0f;

	UPROPERTY(EditDefaultsOnly, Category = "LowHealth", meta = (ClampMin = "0.6", ClampMax = "2.0"))
	float HeartbeatPeriod = 1.05f;

	// 이 값 아래로 내려가면 화면 채도가 줄기 시작한다.
	UPROPERTY(EditDefaultsOnly, Category = "LowHealth")
	float DesaturationStart = 60.0f;

	// HP 0일 때 흑백 정도.
	UPROPERTY(EditDefaultsOnly, Category = "LowHealth", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float MaxDesaturation = 0.75f;

	// HP 0일 때 더해지는 대비.
	UPROPERTY(EditDefaultsOnly, Category = "LowHealth")
	float MaxContrastBoost = 0.08f;

	// 콘솔 명령(RWW_HitTest / RWW_HitBurst)이 주는 피해.
	UPROPERTY(EditDefaultsOnly, Category = "Debug")
	float DebugHitDamage = 14.0f;

	UPROPERTY(EditDefaultsOnly, Category = "Debug")
	float DebugBurstDamage = 6.0f;

	UPROPERTY(EditDefaultsOnly, Category = "Debug", meta = (ClampMin = "0.05"))
	float DebugBurstInterval = 0.14f;
};
