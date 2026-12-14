// Copyright Epic Games, Inc. All Rights Reserved.

#include "HitFeedbackWidget.h"
#include "HitFeedbackData.h"
#include "Blueprint/WidgetTree.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/Image.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace
{
	// 시안의 기준 화면 높이와 방향 표시 크기.
	constexpr float DesignHeight = 720.0f;
	constexpr float IndicatorSize = 360.0f;
}

bool UHitFeedbackWidget::Initialize()
{
	if (!Super::Initialize())
	{
		return false;
	}
	if (!WidgetTree || WidgetTree->RootWidget)
	{
		return true;
	}

	UCanvasPanel* Root = WidgetTree->ConstructWidget<UCanvasPanel>();
	WidgetTree->RootWidget = Root;
	SetVisibility(ESlateVisibility::HitTestInvisible);

	ScreenImage = WidgetTree->ConstructWidget<UImage>();
	UCanvasPanelSlot* ScreenSlot = Root->AddChildToCanvas(ScreenImage);
	ScreenSlot->SetAnchors(FAnchors(0.0f, 0.0f, 1.0f, 1.0f));
	ScreenSlot->SetOffsets(FMargin(0.0f));
	ScreenImage->SetVisibility(ESlateVisibility::Collapsed);

	IndicatorImage = WidgetTree->ConstructWidget<UImage>();
	UCanvasPanelSlot* IndicatorSlot = Root->AddChildToCanvas(IndicatorImage);
	IndicatorSlot->SetAnchors(FAnchors(0.5f, 0.5f));
	IndicatorSlot->SetAlignment(FVector2D(0.5, 0.5));
	IndicatorSlot->SetPosition(FVector2D::ZeroVector);
	IndicatorSlot->SetSize(FVector2D(IndicatorSize, IndicatorSize));
	IndicatorImage->SetRenderTransformPivot(FVector2D(0.5, 0.5));
	IndicatorImage->SetVisibility(ESlateVisibility::Collapsed);

	return true;
}

void UHitFeedbackWidget::Setup(const UHitFeedbackData& Data)
{
	// 머티리얼은 시안처럼 sRGB 값으로 섞고 마지막에 선형으로 바꾸므로, 색도 sRGB 그대로 넘긴다.
	const FLinearColor RawColor = Data.HitColor.ReinterpretAsLinear();

	if (ScreenImage && Data.ScreenMaterial)
	{
		ScreenMID = UMaterialInstanceDynamic::Create(Data.ScreenMaterial, this);
		ScreenMID->SetVectorParameterValue(TEXT("HitColor"), RawColor);
		ScreenMID->SetScalarParameterValue(TEXT("Strength"), Data.Strength);
		ScreenImage->SetBrushFromMaterial(ScreenMID);
	}
	if (IndicatorImage && Data.IndicatorMaterial)
	{
		IndicatorMID = UMaterialInstanceDynamic::Create(Data.IndicatorMaterial, this);
		IndicatorMID->SetVectorParameterValue(TEXT("HitColor"), RawColor);
		IndicatorImage->SetBrushFromMaterial(IndicatorMID);
	}
}

void UHitFeedbackWidget::Apply(const FHitFeedbackVisuals& Visuals)
{
	const FVector2D Size = GetCachedGeometry().GetLocalSize();
	const bool bHasSize = Size.X > 0.0 && Size.Y > 0.0;
	const float Scale = bHasSize ? static_cast<float>(Size.Y) / DesignHeight : 1.5f;

	if (!FMath::IsNearlyEqual(Scale, LayoutScale))
	{
		LayoutScale = Scale;
		if (UCanvasPanelSlot* IndicatorSlot = Cast<UCanvasPanelSlot>(IndicatorImage->Slot))
		{
			IndicatorSlot->SetSize(FVector2D(IndicatorSize * Scale, IndicatorSize * Scale));
		}
	}

	const bool bScreen = ScreenMID && (Visuals.LowAlpha > 0.0f || Visuals.FlashAlpha > 0.0f || Visuals.HitAlpha > 0.0f
		|| Visuals.FringeAlpha > 0.0f || Visuals.SweepAlpha > 0.0f);
	ScreenImage->SetVisibility(bScreen ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	if (bScreen)
	{
		ScreenMID->SetScalarParameterValue(TEXT("Aspect"), bHasSize ? static_cast<float>(Size.X / Size.Y) : 16.0f / 9.0f);
		ScreenMID->SetScalarParameterValue(TEXT("ScanTime"), Visuals.ScanTime);
		ScreenMID->SetScalarParameterValue(TEXT("LowAlpha"), Visuals.LowAlpha);
		ScreenMID->SetScalarParameterValue(TEXT("FlashAlpha"), Visuals.FlashAlpha);
		ScreenMID->SetScalarParameterValue(TEXT("HitAlpha"), Visuals.HitAlpha);
		ScreenMID->SetScalarParameterValue(TEXT("FringeAlpha"), Visuals.FringeAlpha);
		ScreenMID->SetScalarParameterValue(TEXT("SweepAlpha"), Visuals.SweepAlpha);
		ScreenMID->SetScalarParameterValue(TEXT("SweepProgress"), Visuals.SweepProgress);
	}

	const bool bIndicator = IndicatorMID && Visuals.IndicatorAlpha > 0.0f;
	IndicatorImage->SetVisibility(bIndicator ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	if (bIndicator)
	{
		IndicatorImage->SetRenderOpacity(Visuals.IndicatorAlpha);
		IndicatorImage->SetRenderTransformAngle(Visuals.IndicatorAngle);
	}
}
