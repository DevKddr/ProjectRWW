// Copyright Epic Games, Inc. All Rights Reserved.

#include "HitFeedbackWidget.h"
#include "HitFeedbackData.h"
#include "Blueprint/WidgetTree.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/Image.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Styling/CoreStyle.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace
{
	// 시안의 기준 화면 높이와 방향 표시 크기.
	constexpr float DesignHeight = 720.0f;
	constexpr float IndicatorSize = 360.0f;
	// SHIELD BROKEN 문구(시안 수치).
	constexpr float LabelTop = 84.0f;
	constexpr float LabelFontPx = 15.0f;

	// 흰색 사각형 브러시에 색만 입혀 쓴다.
	UImage* MakeSolidImage(UWidgetTree& Tree, const FLinearColor& Color)
	{
		UImage* Image = Tree.ConstructWidget<UImage>();
		Image->SetBrush(*FCoreStyle::Get().GetBrush("GenericWhiteBox"));
		Image->SetColorAndOpacity(Color);
		return Image;
	}

	USizeBox* MakeBar(UWidgetTree& Tree, const FLinearColor& Color)
	{
		USizeBox* Box = Tree.ConstructWidget<USizeBox>();
		Box->AddChild(MakeSolidImage(Tree, Color));
		return Box;
	}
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

	ShieldImage = WidgetTree->ConstructWidget<UImage>();
	UCanvasPanelSlot* ShieldSlot = Root->AddChildToCanvas(ShieldImage);
	ShieldSlot->SetAnchors(FAnchors(0.0f, 0.0f, 1.0f, 1.0f));
	ShieldSlot->SetOffsets(FMargin(0.0f));
	ShieldImage->SetVisibility(ESlateVisibility::Collapsed);

	BreakImage = WidgetTree->ConstructWidget<UImage>();
	UCanvasPanelSlot* BreakSlot = Root->AddChildToCanvas(BreakImage);
	BreakSlot->SetAnchors(FAnchors(0.0f, 0.0f, 1.0f, 1.0f));
	BreakSlot->SetOffsets(FMargin(0.0f));
	BreakImage->SetVisibility(ESlateVisibility::Collapsed);

	IndicatorImage = WidgetTree->ConstructWidget<UImage>();
	UCanvasPanelSlot* IndicatorSlot = Root->AddChildToCanvas(IndicatorImage);
	IndicatorSlot->SetAnchors(FAnchors(0.5f, 0.5f));
	IndicatorSlot->SetAlignment(FVector2D(0.5, 0.5));
	IndicatorSlot->SetPosition(FVector2D::ZeroVector);
	IndicatorSlot->SetSize(FVector2D(IndicatorSize, IndicatorSize));
	IndicatorImage->SetRenderTransformPivot(FVector2D(0.5, 0.5));
	IndicatorImage->SetVisibility(ESlateVisibility::Collapsed);

	// 색은 Setup에서 입힌다. 여기서는 구조만 만든다.
	BreakLabel = WidgetTree->ConstructWidget<UVerticalBox>();
	UCanvasPanelSlot* LabelSlot = Root->AddChildToCanvas(BreakLabel);
	LabelSlot->SetAnchors(FAnchors(0.5f, 0.0f));
	LabelSlot->SetAlignment(FVector2D(0.5, 0.0));
	LabelSlot->SetAutoSize(true);
	LabelSlot->SetPosition(FVector2D(0.0, LabelTop));
	BreakLabel->SetVisibility(ESlateVisibility::Collapsed);

	BreakLabelLineTop = MakeBar(*WidgetTree, FLinearColor::White);
	if (UVerticalBoxSlot* BoxSlot = BreakLabel->AddChildToVerticalBox(BreakLabelLineTop))
	{
		BoxSlot->SetHorizontalAlignment(HAlign_Fill);
	}

	UHorizontalBox* Row = WidgetTree->ConstructWidget<UHorizontalBox>();
	BreakLabel->AddChildToVerticalBox(Row);
	BreakLabelSquareLeft = MakeBar(*WidgetTree, FLinearColor::White);
	BreakLabelText = WidgetTree->ConstructWidget<UTextBlock>();
	BreakLabelText->SetText(FText::FromString(TEXT("SHIELD BROKEN")));
	BreakLabelSquareRight = MakeBar(*WidgetTree, FLinearColor::White);
	for (UWidget* Child : { static_cast<UWidget*>(BreakLabelSquareLeft), static_cast<UWidget*>(BreakLabelText), static_cast<UWidget*>(BreakLabelSquareRight) })
	{
		if (UHorizontalBoxSlot* BoxSlot = Row->AddChildToHorizontalBox(Child))
		{
			BoxSlot->SetVerticalAlignment(VAlign_Center);
		}
	}

	BreakLabelLineBottom = MakeBar(*WidgetTree, FLinearColor::White);
	if (UVerticalBoxSlot* BoxSlot = BreakLabel->AddChildToVerticalBox(BreakLabelLineBottom))
	{
		BoxSlot->SetHorizontalAlignment(HAlign_Fill);
	}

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
	const FLinearColor ShieldRaw = Data.ShieldColor.ReinterpretAsLinear();
	for (const TPair<UImage*, UMaterialInterface*>& Pair : { TPair<UImage*, UMaterialInterface*>(ShieldImage, Data.ShieldScreenMaterial), TPair<UImage*, UMaterialInterface*>(BreakImage, Data.ShieldBreakMaterial) })
	{
		if (!Pair.Key || !Pair.Value)
		{
			continue;
		}
		UMaterialInstanceDynamic* MID = UMaterialInstanceDynamic::Create(Pair.Value, this);
		MID->SetVectorParameterValue(TEXT("ShieldColor"), ShieldRaw);
		MID->SetScalarParameterValue(TEXT("Strength"), Data.Strength);
		MID->SetScalarParameterValue(TEXT("HexRadius"), Data.HexRadius);
		MID->SetScalarParameterValue(TEXT("LineWhiteMix"), Data.GridLineWhiteMix);
		MID->SetScalarParameterValue(TEXT("VanishRatio"), Data.BreakVanishRatio);
		MID->SetScalarParameterValue(TEXT("RemnantLineOpacity"), Data.RemnantLineOpacity);
		MID->SetScalarParameterValue(TEXT("SparkOpacity"), Data.SparkOpacity);
		Pair.Key->SetBrushFromMaterial(MID);
		(Pair.Key == ShieldImage ? ShieldMID : BreakMID) = MID;
	}

	// 문구는 쉴드 색 선과 사각형, #FFF3DC 글자.
	const FLinearColor ShieldLinear = FLinearColor::FromSRGBColor(Data.ShieldColor);
	for (USizeBox* Box : { BreakLabelLineTop.Get(), BreakLabelLineBottom.Get(), BreakLabelSquareLeft.Get(), BreakLabelSquareRight.Get() })
	{
		if (Box)
		{
			Cast<UImage>(Box->GetContent())->SetColorAndOpacity(ShieldLinear);
		}
	}
	if (BreakLabelText)
	{
		BreakLabelText->SetColorAndOpacity(FSlateColor(FLinearColor::FromSRGBColor(FColor(255, 243, 220))));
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
	const float AspectRatio = bHasSize ? static_cast<float>(Size.X / Size.Y) : 16.0f / 9.0f;
	const float PixelSize = bHasSize ? DesignHeight / static_cast<float>(Size.Y) : 1.0f / 1.5f;

	if (!FMath::IsNearlyEqual(Scale, LayoutScale))
	{
		LayoutScale = Scale;
		if (UCanvasPanelSlot* IndicatorSlot = Cast<UCanvasPanelSlot>(IndicatorImage->Slot))
		{
			IndicatorSlot->SetSize(FVector2D(IndicatorSize * Scale, IndicatorSize * Scale));
		}

		// SHIELD BROKEN 문구도 같은 비율로 키운다.
		if (UCanvasPanelSlot* LabelSlot = Cast<UCanvasPanelSlot>(BreakLabel->Slot))
		{
			LabelSlot->SetPosition(FVector2D(0.0, LabelTop * Scale));
		}
		BreakLabelLineTop->SetHeightOverride(FMath::Max(1.0f, Scale));
		BreakLabelLineBottom->SetHeightOverride(FMath::Max(1.0f, Scale));
		for (USizeBox* Square : { BreakLabelSquareLeft.Get(), BreakLabelSquareRight.Get() })
		{
			Square->SetWidthOverride(6.0f * Scale);
			Square->SetHeightOverride(6.0f * Scale);
		}
		if (UHorizontalBoxSlot* BoxSlot = Cast<UHorizontalBoxSlot>(BreakLabelText->Slot))
		{
			BoxSlot->SetPadding(FMargin(10.0f * Scale, 4.0f * Scale));
		}
		if (UHorizontalBoxSlot* BoxSlot = Cast<UHorizontalBoxSlot>(BreakLabelSquareLeft->Slot))
		{
			BoxSlot->SetPadding(FMargin(12.0f * Scale, 0.0f, 0.0f, 0.0f));
		}
		if (UHorizontalBoxSlot* BoxSlot = Cast<UHorizontalBoxSlot>(BreakLabelSquareRight->Slot))
		{
			BoxSlot->SetPadding(FMargin(0.0f, 0.0f, 12.0f * Scale, 0.0f));
		}
		// 글자 크기는 포인트라 px의 0.75배. 자간 5px은 글자 크기의 1/3.
		FSlateFontInfo Font = FCoreStyle::GetDefaultFontStyle("Bold", FMath::Max(8, FMath::RoundToInt(LabelFontPx * 0.75f * Scale)));
		Font.LetterSpacing = 333;
		BreakLabelText->SetFont(Font);
	}

	const bool bScreen = ScreenMID && (Visuals.LowAlpha > 0.0f || Visuals.FlashAlpha > 0.0f || Visuals.HitAlpha > 0.0f
		|| Visuals.FringeAlpha > 0.0f || Visuals.SweepAlpha > 0.0f);
	ScreenImage->SetVisibility(bScreen ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	if (bScreen)
	{
		ScreenMID->SetScalarParameterValue(TEXT("Aspect"), AspectRatio);
		ScreenMID->SetScalarParameterValue(TEXT("ScanTime"), Visuals.ScanTime);
		ScreenMID->SetScalarParameterValue(TEXT("LowAlpha"), Visuals.LowAlpha);
		ScreenMID->SetScalarParameterValue(TEXT("FlashAlpha"), Visuals.FlashAlpha);
		ScreenMID->SetScalarParameterValue(TEXT("HitAlpha"), Visuals.HitAlpha);
		ScreenMID->SetScalarParameterValue(TEXT("FringeAlpha"), Visuals.FringeAlpha);
		ScreenMID->SetScalarParameterValue(TEXT("SweepAlpha"), Visuals.SweepAlpha);
		ScreenMID->SetScalarParameterValue(TEXT("SweepProgress"), Visuals.SweepProgress);
	}

	const bool bShield = ShieldMID && (Visuals.ShieldVignette > 0.0f || Visuals.ShieldIdle > 0.0f || Visuals.ShieldFlash > 0.0f
		|| Visuals.ShieldGrid > 0.0f || Visuals.ShieldEdge > 0.0f || Visuals.BreakFlash > 0.0f || Visuals.BreakDark > 0.0f || Visuals.BreakFringe > 0.0f);
	ShieldImage->SetVisibility(bShield ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	if (bShield)
	{
		ShieldMID->SetScalarParameterValue(TEXT("Aspect"), AspectRatio);
		ShieldMID->SetScalarParameterValue(TEXT("PixelSize"), PixelSize);
		ShieldMID->SetScalarParameterValue(TEXT("ScanTime"), Visuals.ScanTime);
		ShieldMID->SetScalarParameterValue(TEXT("IdleTime"), Visuals.IdleTime);
		ShieldMID->SetScalarParameterValue(TEXT("IdleAlpha"), Visuals.ShieldIdle);
		ShieldMID->SetScalarParameterValue(TEXT("VigAlpha"), Visuals.ShieldVignette);
		ShieldMID->SetScalarParameterValue(TEXT("FlashAlpha"), Visuals.ShieldFlash);
		ShieldMID->SetScalarParameterValue(TEXT("GridAlpha"), Visuals.ShieldGrid);
		ShieldMID->SetScalarParameterValue(TEXT("EdgeAlpha"), Visuals.ShieldEdge);
		ShieldMID->SetScalarParameterValue(TEXT("BreakFlash"), Visuals.BreakFlash);
		ShieldMID->SetScalarParameterValue(TEXT("BreakDark"), Visuals.BreakDark);
		ShieldMID->SetScalarParameterValue(TEXT("BreakFringe"), Visuals.BreakFringe);
	}

	const bool bBreakCells = BreakMID && Visuals.BreakTime >= 0.0f;
	BreakImage->SetVisibility(bBreakCells ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	if (bBreakCells)
	{
		BreakMID->SetScalarParameterValue(TEXT("Aspect"), AspectRatio);
		BreakMID->SetScalarParameterValue(TEXT("PixelSize"), PixelSize);
		BreakMID->SetScalarParameterValue(TEXT("BreakTime"), Visuals.BreakTime);
		BreakMID->SetScalarParameterValue(TEXT("BreakSeed"), Visuals.BreakSeed);
	}

	const bool bLabel = Visuals.BreakLabel > 0.0f;
	BreakLabel->SetVisibility(bLabel ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	if (bLabel)
	{
		BreakLabel->SetRenderOpacity(Visuals.BreakLabel);
	}

	const bool bIndicator = IndicatorMID && Visuals.IndicatorAlpha > 0.0f;
	IndicatorImage->SetVisibility(bIndicator ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	if (bIndicator)
	{
		IndicatorImage->SetRenderOpacity(Visuals.IndicatorAlpha);
		IndicatorImage->SetRenderTransformAngle(Visuals.IndicatorAngle);
	}
}
