// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "HitFeedbackWidget.generated.h"

class UHitFeedbackData;
class UImage;
class UVerticalBox;
class USizeBox;
class UTextBlock;
class UMaterialInstanceDynamic;

// 한 프레임의 연출 상태. UHitFeedbackComponent가 계산해서 넘긴다.
struct FHitFeedbackVisuals
{
	float LowAlpha = 0.0f;
	float FlashAlpha = 0.0f;
	float HitAlpha = 0.0f;
	float FringeAlpha = 0.0f;
	float SweepAlpha = 0.0f;
	float SweepProgress = 0.0f;
	float ScanTime = 0.0f;
	float IndicatorAlpha = 0.0f;
	float IndicatorAngle = 0.0f; // 0 = 화면 위, 시계 방향

	// 쉴드 연출
	float ShieldVignette = 0.0f;
	float ShieldIdle = 0.0f;
	float ShieldFlash = 0.0f;
	float ShieldGrid = 0.0f;
	float ShieldEdge = 0.0f;
	float BreakFlash = 0.0f;
	float BreakDark = 0.0f;
	float BreakFringe = 0.0f;
	float BreakLabel = 0.0f;
	float BreakTime = -1.0f; // 브레이크 후 경과(초). 칸·스파크가 끝났으면 -1
	float BreakSeed = 0.0f;
	float IdleTime = 0.0f;
};

// HUD 아래에 깔리는 전체 화면 피격 연출 위젯. 위젯 트리를 코드로 만든다.
// 1280x720 시안 수치를 실제 화면 높이에 맞춰 환산해 그린다.
UCLASS()
class PROJECTRWW_API UHitFeedbackWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	void Setup(const UHitFeedbackData& Data);
	void Apply(const FHitFeedbackVisuals& Visuals);

protected:
	virtual bool Initialize() override;

private:
	UPROPERTY()
	TObjectPtr<UImage> ScreenImage;

	UPROPERTY()
	TObjectPtr<UImage> IndicatorImage;

	UPROPERTY()
	TObjectPtr<UImage> ShieldImage;

	UPROPERTY()
	TObjectPtr<UImage> BreakImage;

	// SHIELD BROKEN 문구: 위아래 선 + 사각형 · 글자 · 사각형.
	UPROPERTY()
	TObjectPtr<UVerticalBox> BreakLabel;

	UPROPERTY()
	TObjectPtr<USizeBox> BreakLabelLineTop;

	UPROPERTY()
	TObjectPtr<USizeBox> BreakLabelLineBottom;

	UPROPERTY()
	TObjectPtr<USizeBox> BreakLabelSquareLeft;

	UPROPERTY()
	TObjectPtr<USizeBox> BreakLabelSquareRight;

	UPROPERTY()
	TObjectPtr<UTextBlock> BreakLabelText;

	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> ShieldMID;

	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> BreakMID;

	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> ScreenMID;

	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> IndicatorMID;

	float LayoutScale = 0.0f;
};
