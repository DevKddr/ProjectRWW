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

	// ---- 쉴드 연출 (쉴드 유지 반짝임 / 쉴드 피격 / 쉴드 브레이크) ----

	// 쉴드 비네트·격자·플래시·테두리선 색(게임의 쉴드 색).
	UPROPERTY(EditDefaultsOnly, Category = "Shield")
	FColor ShieldColor = FColor(240, 185, 85);

	// 격자 선을 흰색 쪽으로 옮기는 비율.
	UPROPERTY(EditDefaultsOnly, Category = "Shield", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float GridLineWhiteMix = 0.65f;

	// 육각 칸 반지름(세로 720px 기준).
	UPROPERTY(EditDefaultsOnly, Category = "Shield", meta = (ClampMin = "20.0", ClampMax = "200.0"))
	float HexRadius = 70.0f;

	// 쉴드가 거의 비었을 때 유지 반짝임 밝기.
	UPROPERTY(EditDefaultsOnly, Category = "Shield", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float IdleMinBrightness = 0.4f;

	// 쉴드 비네트가 꺼지는 시간.
	UPROPERTY(EditDefaultsOnly, Category = "Shield", meta = (ClampMin = "0.1", ClampMax = "1.5"))
	float ShieldVignetteFadeOut = 0.5f;

	UPROPERTY(EditDefaultsOnly, Category = "Shield")
	float ShieldFlashDuration = 0.18f;

	UPROPERTY(EditDefaultsOnly, Category = "Shield")
	float ShieldGridDuration = 0.52f;

	UPROPERTY(EditDefaultsOnly, Category = "Shield")
	float ShieldEdgeDuration = 0.32f;

	// 브레이크 때 즉시 사라지는 칸 비율.
	UPROPERTY(EditDefaultsOnly, Category = "Shield|Break", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float BreakVanishRatio = 0.58f;

	// 잔해 칸 끊긴 테두리 불투명도.
	UPROPERTY(EditDefaultsOnly, Category = "Shield|Break", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float RemnantLineOpacity = 0.35f;

	UPROPERTY(EditDefaultsOnly, Category = "Shield|Break", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float SparkOpacity = 0.35f;

	UPROPERTY(EditDefaultsOnly, Category = "Shield|Break")
	bool bShowBreakLabel = true;

	// 화면 전체 쉴드 연출(비네트, 유지 반짝임, 격자, 플래시, 브레이크 플래시·색수차·어두워짐).
	UPROPERTY(EditDefaultsOnly, Category = "Shield|Materials")
	TObjectPtr<UMaterialInterface> ShieldScreenMaterial;

	// 브레이크 때 무너지는 육각 칸과 스파크.
	UPROPERTY(EditDefaultsOnly, Category = "Shield|Materials")
	TObjectPtr<UMaterialInterface> ShieldBreakMaterial;
};
