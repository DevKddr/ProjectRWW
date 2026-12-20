// IRONSIGHT 인게임 설정 화면 (시안 Settings_InGame.html, 1280×720)

#include "InGameSettingsWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/BackgroundBlur.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/ButtonSlot.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/EditableText.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/ProgressBar.h"
#include "Components/ScaleBox.h"
#include "Components/ScrollBox.h"
#include "Components/SizeBox.h"
#include "Components/Slider.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Core/MainGameInstance.h"
#include "Engine/Font.h"
#include "Player/MainPlayerController.h"
#include "Rendering/DrawElements.h"
#include "Styling/CoreStyle.h"

#define LOCTEXT_NAMESPACE "InGameSettings"

DEFINE_LOG_CATEGORY_STATIC(LogInGameSettings, Log, All);

// ── 색 토큰 (작업서 2장) ──
namespace SettingsColor
{
	static const FLinearColor Accent    = FLinearColor::FromSRGBColor(FColor(0xE8, 0xB2, 0x3A));
	static const FLinearColor Blue      = FLinearColor::FromSRGBColor(FColor(0x8F, 0xB8, 0xDE));
	static const FLinearColor Text      = FLinearColor::FromSRGBColor(FColor(0xED, 0xE8, 0xE1));
	static const FLinearColor TextSub   = FLinearColor::FromSRGBColor(FColor(0xC2, 0xBD, 0xB5));
	static const FLinearColor TextMuted = FLinearColor::FromSRGBColor(FColor(0x9A, 0x96, 0x8F));
	static const FLinearColor TextDesc  = FLinearColor::FromSRGBColor(FColor(0x8A, 0x86, 0x7F));
	static const FLinearColor TextOff   = FLinearColor::FromSRGBColor(FColor(0x6E, 0x6B, 0x66));
	inline FLinearColor White(float A) { return FLinearColor(1.f, 1.f, 1.f, A); }
}

namespace
{
	constexpr float SettingsStageW = 1280.f;
	constexpr float SettingsStageH = 720.f;
	constexpr float SettingsToastSeconds = 1.6f;

	FSlateBrush MakeSettingsBrush(const FLinearColor& Fill, const FLinearColor& Outline = FLinearColor::Transparent, float OutlineWidth = 0.f)
	{
		FSlateBrush B;
		B.TintColor = FSlateColor(Fill);
		if (OutlineWidth > 0.f)
		{
			B.DrawAs = ESlateBrushDrawType::RoundedBox;   // 모서리 반경 0 = 직각 + 테두리
			B.OutlineSettings.RoundingType = ESlateBrushRoundingType::FixedRadius;
			B.OutlineSettings.CornerRadii = FVector4(0, 0, 0, 0);
			B.OutlineSettings.Color = FSlateColor(Outline);
			B.OutlineSettings.Width = OutlineWidth;
		}
		else
		{
			B.DrawAs = ESlateBrushDrawType::Image;
		}
		return B;
	}

	FSlateBrush MakeSettingsNoBrush()
	{
		FSlateBrush B;
		B.DrawAs = ESlateBrushDrawType::NoDrawType;
		return B;
	}

	FText FormatSettingValue(FName Id, float Value)
	{
		return FText::FromString(Id == TEXT("sens") ? FString::Printf(TEXT("%.1f"), Value) : FString::Printf(TEXT("×%.2f"), Value));
	}

	float SnapSettingValue(float Value, float Min, float Max, float Step)
	{
		return FMath::Clamp(FMath::RoundToFloat(Value / Step) * Step, Min, Max);
	}

	FText GetCategoryLabel(int32 Index)
	{
		switch (static_cast<ESettingsCategory>(Index))
		{
		case ESettingsCategory::General:   return LOCTEXT("CatGeneral", "일반");
		case ESettingsCategory::Controls:  return LOCTEXT("CatControls", "조작");
		case ESettingsCategory::Graphics:  return LOCTEXT("CatGraphics", "그래픽");
		case ESettingsCategory::Audio:     return LOCTEXT("CatAudio", "오디오");
		case ESettingsCategory::Crosshair: return LOCTEXT("CatCrosshair", "크로스헤어");
		default:                           return LOCTEXT("CatKeys", "키 설정");
		}
	}

	FText CategoryDesc(ESettingsCategory Category)
	{
		switch (Category)
		{
		case ESettingsCategory::General:   return LOCTEXT("DescGeneral", "게임 화면에 표시되는 정보");
		case ESettingsCategory::Controls:  return LOCTEXT("DescControls", "마우스와 조준");
		case ESettingsCategory::Graphics:  return LOCTEXT("DescGraphics", "화면 출력과 품질");
		case ESettingsCategory::Audio:     return LOCTEXT("DescAudio", "음량과 출력 장치");
		case ESettingsCategory::Crosshair: return LOCTEXT("DescCrosshair", "조준점 모양");
		default:                           return LOCTEXT("DescKeys", "키를 눌러 바꾸세요 · Esc로 취소");
		}
	}
}

// ─────────────────────────────────────────────────────────────

UInGameSettingsWidget::UInGameSettingsWidget(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	SetIsFocusable(true);   // Esc / R / L 입력을 받기 위해

	Sens.Id = TEXT("sens"); Sens.Min = 0.1f; Sens.Max = 10.f; Sens.Step = 0.1f;  Sens.Default = 2.5f;
	ADS.Id  = TEXT("ads");  ADS.Min  = 0.5f; ADS.Max  = 2.f;  ADS.Step  = 0.05f; ADS.Default  = 1.f;
}

UMainGameInstance* UInGameSettingsWidget::GetSettings() const
{
	return Cast<UMainGameInstance>(GetGameInstance());
}

void UInGameSettingsWidget::OnApplySettings_Implementation(const TMap<FName, FString>& Changed)
{
	for (const TPair<FName, FString>& Pair : Changed)
	{
		UE_LOG(LogInGameSettings, Verbose, TEXT("ApplySettings %s = %s"), *Pair.Key.ToString(), *Pair.Value);
	}
}

void UInGameSettingsWidget::OnClose_Implementation()
{
	SaveNow();
	if (AMainPlayerController* PC = GetOwningPlayer<AMainPlayerController>())
	{
		PC->CloseMenu();
	}
}

void UInGameSettingsWidget::OnExitToLobby_Implementation()
{
	UE_LOG(LogInGameSettings, Log, TEXT("[Stub] ExitToLobby"));
}

// ── 생성 ─────────────────────────────────────────────────────

void UInGameSettingsWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	BuildWidgetTree();
}

// 메뉴 위젯은 재사용되므로, 열 때마다 여기서 현재 값을 기준값으로 잡는다.
void UInGameSettingsWidget::NativeConstruct()
{
	Super::NativeConstruct();

	if (const UMainGameInstance* Settings = GetSettings())
	{
		const float Scale = UMainGameInstance::SensitivityDisplayScale;
		Sens.Value = Sens.Baseline = SnapSettingValue(Settings->GetLookSensitivity() * Scale, Sens.Min, Sens.Max, Sens.Step);
		ADS.Value = ADS.Baseline = SnapSettingValue(Settings->GetADSSensitivityMultiplier(), ADS.Min, ADS.Max, ADS.Step);
		BaselineLanguage = Settings->GetLanguage();
	}

	ToastLeft = 0.f;
	if (Toast) { Toast->SetVisibility(ESlateVisibility::Collapsed); }
	RebuildRows();
	bWantsFocus = true;
}

void UInGameSettingsWidget::NativeDestruct()
{
	SaveNow();   // Esc 입력 액션이나 사망 처리로 닫혀도 저장되게
	Super::NativeDestruct();
}

// 인자는 모두 시안의 CSS px 값이다. UMG 글자 크기는 96DPI 포인트라 0.75를 곱한다.
FSlateFontInfo UInGameSettingsWidget::MakeFont(float Px, bool bNumber, bool bBold, float TrackingPx) const
{
	const float Size = Px * 0.75f;
	UFont* Custom = bNumber ? NumberFont.Get() : KoreanFont.Get();
	FSlateFontInfo Info = Custom ? FSlateFontInfo(Custom, Size)
	                             : FCoreStyle::GetDefaultFontStyle(bNumber ? "BoldCondensed" : bBold ? "Bold" : "Regular", Size);
	if (TrackingPx != 0.f)
	{
		Info.LetterSpacing = FMath::RoundToInt(TrackingPx / Px * 1000.f);
	}
	return Info;
}

UTextBlock* UInGameSettingsWidget::MakeText(const FText& Text, float Px, const FLinearColor& Color, bool bNumber, bool bBold, float TrackingPx)
{
	UTextBlock* T = WidgetTree->ConstructWidget<UTextBlock>();
	T->SetText(Text);
	T->SetFont(MakeFont(Px, bNumber, bBold, TrackingPx));
	T->SetColorAndOpacity(FSlateColor(Color));
	return T;
}

UBorder* UInGameSettingsWidget::MakeBox(const FLinearColor& Fill, const FLinearColor& Outline, float OutlineWidth)
{
	UBorder* B = WidgetTree->ConstructWidget<UBorder>();
	B->SetBrush(MakeSettingsBrush(Fill, Outline, OutlineWidth));
	B->SetPadding(FMargin(0));
	B->SetHorizontalAlignment(HAlign_Fill);
	B->SetVerticalAlignment(VAlign_Fill);
	return B;
}

USizeBox* UInGameSettingsWidget::MakeSized(UWidget* Content, float Width, float Height)
{
	USizeBox* Box = WidgetTree->ConstructWidget<USizeBox>();
	if (Width > 0.f) { Box->SetWidthOverride(Width); }
	if (Height > 0.f) { Box->SetHeightOverride(Height); }
	if (Content) { Box->SetContent(Content); }
	return Box;
}

// 배경 없는 버튼. 상태별 모양은 글자·테두리·막대 색으로만 표현한다.
UButton* UInGameSettingsWidget::MakeFlatButton(UWidget* Content)
{
	UButton* Btn = WidgetTree->ConstructWidget<UButton>();
	FButtonStyle Style;
	Style.SetNormal(MakeSettingsNoBrush());
	Style.SetHovered(MakeSettingsNoBrush());
	Style.SetPressed(MakeSettingsNoBrush());
	Style.SetDisabled(MakeSettingsNoBrush());
	Style.SetNormalPadding(FMargin(0));
	Style.SetPressedPadding(FMargin(0));
	Btn->SetStyle(Style);
	Btn->SetContent(Content);
	if (UButtonSlot* S = Cast<UButtonSlot>(Content->Slot))
	{
		S->SetPadding(FMargin(0));
		S->SetHorizontalAlignment(HAlign_Fill);
		S->SetVerticalAlignment(VAlign_Fill);
	}
	return Btn;
}

// 하단 버튼: [키 표시] 10px [글자], 아래 3px 막대 (hover 때 왼쪽에서 채워진다)
UButton* UInGameSettingsWidget::MakeActionButton(const FText& Key, const FText& Label)
{
	using namespace SettingsColor;

	UTextBlock* KeyText = MakeText(Key, 12, TextSub, true);
	UBorder* Keycap = MakeBox(FLinearColor::Transparent, White(0.4f), 1.f);
	Keycap->SetPadding(FMargin(6, 0));
	Keycap->SetHorizontalAlignment(HAlign_Center);
	Keycap->SetVerticalAlignment(VAlign_Center);
	Keycap->SetContent(KeyText);

	UTextBlock* LabelText = MakeText(Label, 15, Text);

	UHorizontalBox* Row = WidgetTree->ConstructWidget<UHorizontalBox>();
	Row->AddChildToHorizontalBox(MakeSized(Keycap, 0.f, 22.f))->SetVerticalAlignment(VAlign_Center);
	UHorizontalBoxSlot* LabelSlot = Row->AddChildToHorizontalBox(LabelText);
	LabelSlot->SetPadding(FMargin(10, 0, 0, 0));
	LabelSlot->SetVerticalAlignment(VAlign_Center);

	USizeBox* Bar = MakeSized(MakeBox(Accent), 0.f, 3.f);
	Bar->SetRenderTransformPivot(FVector2D(0.f, 0.5f));
	Bar->SetRenderScale(FVector2D(0.f, 1.f));

	UVerticalBox* Col = WidgetTree->ConstructWidget<UVerticalBox>();
	Col->AddChildToVerticalBox(Row)->SetPadding(FMargin(2, 10, 2, 9));
	Col->AddChildToVerticalBox(Bar);
	UButton* Btn = MakeFlatButton(Col);

	FHover& Hover = FooterHovers.AddDefaulted_GetRef();
	Hover.Button = Btn;
	Hover.Label = LabelText;
	Hover.Key = KeyText;
	Hover.Keycap = Keycap;
	Hover.Bar = Bar;
	Hover.Base = Text;
	return Btn;
}

void UInGameSettingsWidget::BuildWidgetTree()
{
	using namespace SettingsColor;

	if (!WidgetTree)
	{
		WidgetTree = NewObject<UWidgetTree>(this, TEXT("WidgetTree"), RF_Transient);
	}
	if (WidgetTree->RootWidget)
	{
		return;   // BP가 자기 레이아웃을 가지고 있으면 그대로 둔다
	}

	// 루트: [블러] · [어둡게] (화면 전체) 위에 [1280×720 UI (비율 유지)]
	UOverlay* Root = WidgetTree->ConstructWidget<UOverlay>();
	WidgetTree->RootWidget = Root;
	auto Fill = [Root](UWidget* W)
	{
		UOverlaySlot* S = Root->AddChildToOverlay(W);
		S->SetHorizontalAlignment(HAlign_Fill);
		S->SetVerticalAlignment(VAlign_Fill);
	};

	UBackgroundBlur* Blur = WidgetTree->ConstructWidget<UBackgroundBlur>();
	Blur->SetBlurStrength(2.f);
	Fill(Blur);
	USettingsShadeWidget* Shade = WidgetTree->ConstructWidget<USettingsShadeWidget>();
	Shade->SetVisibility(ESlateVisibility::HitTestInvisible);
	Fill(Shade);
	UScaleBox* Scale = WidgetTree->ConstructWidget<UScaleBox>();
	Scale->SetStretch(EStretch::ScaleToFit);
	Fill(Scale);

	Stage = WidgetTree->ConstructWidget<UCanvasPanel>();
	Scale->AddChild(MakeSized(Stage, SettingsStageW, SettingsStageH));

	// Size가 0이면 내용 크기. Align은 Pos가 위젯의 어느 지점인지(0 왼쪽/위, 1 오른쪽/아래).
	auto Place = [this](UWidget* W, FVector2D Pos, FVector2D Size, FVector2D Align = FVector2D::ZeroVector)
	{
		UCanvasPanelSlot* S = Stage->AddChildToCanvas(W);
		S->SetAutoSize(Size.IsZero());
		if (!Size.IsZero()) { S->SetSize(Size); }
		S->SetAlignment(Align);
		S->SetPosition(Pos);
	};

	// 제목
	{
		UVerticalBox* Col = WidgetTree->ConstructWidget<UVerticalBox>();
		Col->AddChildToVerticalBox(MakeText(FText::FromString(TEXT("IN-GAME SETTINGS")), 13, Accent, true, false, 4.f));
		Col->AddChildToVerticalBox(MakeText(LOCTEXT("Title", "설정"), 30, Text, false, true));
		Place(Col, FVector2D(56, 44), FVector2D::ZeroVector);
	}
	Place(MakeBox(White(0.16f)), FVector2D(56, 116), FVector2D(SettingsStageW - 112, 1));

	// 카테고리
	{
		UVerticalBox* Nav = WidgetTree->ConstructWidget<UVerticalBox>();
		for (int32 i = 0; i < CategoryCount; ++i)
		{
			NavNumbers[i] = MakeText(FText::FromString(FString::Printf(TEXT("%02d"), i + 1)), 13, TextOff, true);
			NavLabels[i] = MakeText(GetCategoryLabel(i), 16, TextMuted);
			UHorizontalBox* Row = WidgetTree->ConstructWidget<UHorizontalBox>();
			Row->AddChildToHorizontalBox(MakeSized(NavNumbers[i], 18.f, 0.f))->SetVerticalAlignment(VAlign_Center);
			UHorizontalBoxSlot* LabelSlot = Row->AddChildToHorizontalBox(NavLabels[i]);
			LabelSlot->SetPadding(FMargin(14, 0, 0, 0));
			LabelSlot->SetVerticalAlignment(VAlign_Center);

			UBorder* Holder = MakeBox(FLinearColor::Transparent);
			Holder->SetVerticalAlignment(VAlign_Center);
			Holder->SetContent(Row);
			NavButtons[i] = MakeFlatButton(MakeSized(Holder, 200.f, 46.f));
			Nav->AddChildToVerticalBox(NavButtons[i]);
		}
		NavButtons[0]->OnClicked.AddDynamic(this, &UInGameSettingsWidget::HandleGeneralClicked);
		NavButtons[1]->OnClicked.AddDynamic(this, &UInGameSettingsWidget::HandleControlsClicked);
		NavButtons[2]->OnClicked.AddDynamic(this, &UInGameSettingsWidget::HandleGraphicsClicked);
		NavButtons[3]->OnClicked.AddDynamic(this, &UInGameSettingsWidget::HandleAudioClicked);
		NavButtons[4]->OnClicked.AddDynamic(this, &UInGameSettingsWidget::HandleCrosshairClicked);
		NavButtons[5]->OnClicked.AddDynamic(this, &UInGameSettingsWidget::HandleKeysClicked);
		Place(Nav, FVector2D(56, 140), FVector2D::ZeroVector);
	}

	// 항목 목록
	{
		RowList = WidgetTree->ConstructWidget<UScrollBox>();
		RowList->SetScrollbarThickness(FVector2D(4.f, 4.f));
		Place(RowList, FVector2D(312, 140), FVector2D(SettingsStageW - 312 - 56, 452));
	}

	// 하단
	{
		Text_Status = MakeText(FText::GetEmpty(), 13, TextDesc);

		Btn_Reset = MakeActionButton(FText::FromString(TEXT("R")), LOCTEXT("Reset", "이 카테고리 기본값"));
		UButton* Lobby = MakeActionButton(FText::FromString(TEXT("L")), LOCTEXT("ExitLobby", "로비로 나가기"));
		UButton* Close = MakeActionButton(FText::FromString(TEXT("ESC")), LOCTEXT("Resume", "게임으로 돌아가기"));
		Btn_Reset->OnClicked.AddDynamic(this, &UInGameSettingsWidget::HandleResetClicked);
		Lobby->OnClicked.AddDynamic(this, &UInGameSettingsWidget::HandleLobbyClicked);
		Close->OnClicked.AddDynamic(this, &UInGameSettingsWidget::HandleCloseClicked);

		UHorizontalBox* Row = WidgetTree->ConstructWidget<UHorizontalBox>();
		UHorizontalBoxSlot* StatusSlot = Row->AddChildToHorizontalBox(Text_Status);
		StatusSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		StatusSlot->SetVerticalAlignment(VAlign_Center);
		Row->AddChildToHorizontalBox(Btn_Reset);
		Row->AddChildToHorizontalBox(Lobby)->SetPadding(FMargin(40, 0, 0, 0));
		Row->AddChildToHorizontalBox(Close)->SetPadding(FMargin(40, 0, 0, 0));

		UVerticalBox* Footer = WidgetTree->ConstructWidget<UVerticalBox>();
		Footer->AddChildToVerticalBox(MakeSized(MakeBox(White(0.16f)), 0.f, 1.f));
		Footer->AddChildToVerticalBox(Row)->SetPadding(FMargin(0, 14, 0, 0));
		Place(Footer, FVector2D(56, SettingsStageH - 36), FVector2D::ZeroVector, FVector2D(0.f, 1.f));
		if (UCanvasPanelSlot* S = Cast<UCanvasPanelSlot>(Footer->Slot))
		{
			S->SetAutoSize(false);
			S->SetSize(FVector2D(SettingsStageW - 112, 62));
		}
	}

	// 알림: 글자 + 주황 밑줄
	{
		UVerticalBox* Col = WidgetTree->ConstructWidget<UVerticalBox>();
		Text_Toast = MakeText(FText::GetEmpty(), 13, Text);
		Col->AddChildToVerticalBox(Text_Toast)->SetHorizontalAlignment(HAlign_Center);
		FLinearColor Line = Accent; Line.A = 0.8f;
		Col->AddChildToVerticalBox(MakeSized(MakeBox(Line), 0.f, 1.f))->SetPadding(FMargin(0, 4, 0, 0));
		Col->SetVisibility(ESlateVisibility::Collapsed);
		Toast = Col;
		Place(Col, FVector2D(SettingsStageW * 0.5f, 120), FVector2D::ZeroVector, FVector2D(0.5f, 0.f));
	}
}

// ── 항목 ─────────────────────────────────────────────────────

// 항목 줄: 왼쪽 이름(+ 변경 점) · 설명, 오른쪽 컨트롤, 아래 1px 구분선
UTextBlock* UInGameSettingsWidget::AddRow(const FText& Label, const FText& Desc, UWidget* Control)
{
	using namespace SettingsColor;

	UTextBlock* Dot = MakeText(FText::FromString(TEXT("●")), 8, Accent);

	UHorizontalBox* NameRow = WidgetTree->ConstructWidget<UHorizontalBox>();
	NameRow->AddChildToHorizontalBox(MakeText(Label, 15, Text));
	UHorizontalBoxSlot* DotSlot = NameRow->AddChildToHorizontalBox(Dot);
	DotSlot->SetPadding(FMargin(8, 0, 0, 0));
	DotSlot->SetVerticalAlignment(VAlign_Center);

	UVerticalBox* Names = WidgetTree->ConstructWidget<UVerticalBox>();
	Names->AddChildToVerticalBox(NameRow);
	Names->AddChildToVerticalBox(MakeText(Desc, 12, TextDesc))->SetPadding(FMargin(0, 2, 0, 0));

	UHorizontalBox* Row = WidgetTree->ConstructWidget<UHorizontalBox>();
	UHorizontalBoxSlot* NameSlot = Row->AddChildToHorizontalBox(Names);
	NameSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	NameSlot->SetVerticalAlignment(VAlign_Center);
	UHorizontalBoxSlot* ControlSlot = Row->AddChildToHorizontalBox(Control);
	ControlSlot->SetPadding(FMargin(24, 0, 8, 0));
	ControlSlot->SetVerticalAlignment(VAlign_Center);

	UVerticalBox* WithLine = WidgetTree->ConstructWidget<UVerticalBox>();
	WithLine->AddChildToVerticalBox(MakeSized(Row, 0.f, 60.f));
	WithLine->AddChildToVerticalBox(MakeSized(MakeBox(White(0.08f)), 0.f, 1.f));
	RowList->AddChild(WithLine);
	return Dot;
}

// 가는 선 260×2(파란 채움) + 손잡이 10×18, 오른쪽에 직접 입력할 수 있는 값
UWidget* UInGameSettingsWidget::MakeSliderControl(FSliderRow& Row)
{
	using namespace SettingsColor;

	UProgressBar* Fill = WidgetTree->ConstructWidget<UProgressBar>();
	FProgressBarStyle BarStyle;
	BarStyle.SetBackgroundImage(MakeSettingsBrush(White(0.2f)));
	BarStyle.SetFillImage(MakeSettingsBrush(FLinearColor::White));
	BarStyle.SetMarqueeImage(MakeSettingsNoBrush());
	Fill->SetWidgetStyle(BarStyle);
	Fill->SetFillColorAndOpacity(Blue);
	Fill->SetBorderPadding(FVector2D::ZeroVector);

	FSlateBrush Thumb = MakeSettingsBrush(Text);
	Thumb.ImageSize = FVector2f(10.f, 18.f);
	FSlateBrush ThumbHover = MakeSettingsBrush(Accent);
	ThumbHover.ImageSize = Thumb.ImageSize;
	FSliderStyle SliderStyle;
	SliderStyle.SetNormalBarImage(MakeSettingsNoBrush());
	SliderStyle.SetHoveredBarImage(MakeSettingsNoBrush());
	SliderStyle.SetDisabledBarImage(MakeSettingsNoBrush());
	SliderStyle.SetNormalThumbImage(Thumb);
	SliderStyle.SetHoveredThumbImage(ThumbHover);
	SliderStyle.SetDisabledThumbImage(Thumb);
	SliderStyle.SetBarThickness(2.f);

	USlider* Slider = WidgetTree->ConstructWidget<USlider>();
	Slider->SetWidgetStyle(SliderStyle);
	Slider->IsFocusable = false;   // 화살표·단축키가 슬라이더에 먹히지 않게
	Slider->SetMinValue(Row.Min);
	Slider->SetMaxValue(Row.Max);
	Slider->SetStepSize(Row.Step);
	Slider->SetValue(Row.Value);

	UOverlay* Track = WidgetTree->ConstructWidget<UOverlay>();
	UOverlaySlot* FillSlot = Track->AddChildToOverlay(MakeSized(Fill, 0.f, 2.f));
	FillSlot->SetHorizontalAlignment(HAlign_Fill);
	FillSlot->SetVerticalAlignment(VAlign_Center);
	FillSlot->SetPadding(FMargin(5, 0));   // 손잡이 반 폭만큼 안쪽 (슬라이더의 이동 범위와 맞춤)
	UOverlaySlot* SliderSlot = Track->AddChildToOverlay(Slider);
	SliderSlot->SetHorizontalAlignment(HAlign_Fill);
	SliderSlot->SetVerticalAlignment(VAlign_Center);

	UEditableText* Number = WidgetTree->ConstructWidget<UEditableText>();
	FEditableTextStyle NumberStyle = Number->WidgetStyle;
	NumberStyle.SetFont(MakeFont(22, true, false, 0.f));
	NumberStyle.SetColorAndOpacity(FSlateColor(Text));
	Number->SetWidgetStyle(NumberStyle);
	Number->SetJustification(ETextJustify::Right);
	Number->SetSelectAllTextWhenFocused(true);
	Number->SetText(FormatSettingValue(Row.Id, Row.Value));

	UHorizontalBox* Box = WidgetTree->ConstructWidget<UHorizontalBox>();
	Box->AddChildToHorizontalBox(MakeSized(Track, 260.f, 36.f))->SetVerticalAlignment(VAlign_Center);
	UHorizontalBoxSlot* NumberSlot = Box->AddChildToHorizontalBox(MakeSized(Number, 64.f, 0.f));
	NumberSlot->SetPadding(FMargin(14, 0, 0, 0));
	NumberSlot->SetVerticalAlignment(VAlign_Center);

	Row.Slider = Slider;
	Row.Fill = Fill;
	Row.Number = Number;
	Slider->OnMouseCaptureEnd.AddDynamic(this, &UInGameSettingsWidget::HandleSliderReleased);
	Slider->OnControllerCaptureEnd.AddDynamic(this, &UInGameSettingsWidget::HandleSliderReleased);
	return Box;
}

// ‹ 값 ›
UWidget* UInGameSettingsWidget::MakeLanguageControl()
{
	using namespace SettingsColor;

	auto Arrow = [this](const TCHAR* Glyph)
	{
		UTextBlock* Label = MakeText(FText::FromString(Glyph), 18, TextMuted);
		UBorder* Holder = MakeBox(FLinearColor::Transparent);
		Holder->SetHorizontalAlignment(HAlign_Center);
		Holder->SetVerticalAlignment(VAlign_Center);
		Holder->SetContent(Label);
		UButton* Btn = MakeFlatButton(MakeSized(Holder, 32.f, 32.f));

		FHover& Hover = RowHovers.AddDefaulted_GetRef();
		Hover.Button = Btn;
		Hover.Label = Label;
		Hover.Base = TextMuted;
		return Btn;
	};

	UButton* Prev = Arrow(TEXT("‹"));
	UButton* Next = Arrow(TEXT("›"));
	Prev->OnClicked.AddDynamic(this, &UInGameSettingsWidget::HandleLanguagePrevClicked);
	Next->OnClicked.AddDynamic(this, &UInGameSettingsWidget::HandleLanguageNextClicked);

	Text_Language = MakeText(FText::GetEmpty(), 18, Text);
	Text_Language->SetJustification(ETextJustify::Center);
	USizeBox* Value = MakeSized(Text_Language, 0.f, 0.f);
	Value->SetMinDesiredWidth(120.f);

	UHorizontalBox* Box = WidgetTree->ConstructWidget<UHorizontalBox>();
	Box->AddChildToHorizontalBox(Prev)->SetVerticalAlignment(VAlign_Center);
	UHorizontalBoxSlot* ValueSlot = Box->AddChildToHorizontalBox(Value);
	ValueSlot->SetPadding(FMargin(14, 0));
	ValueSlot->SetVerticalAlignment(VAlign_Center);
	Box->AddChildToHorizontalBox(Next)->SetVerticalAlignment(VAlign_Center);
	return Box;
}

void UInGameSettingsWidget::SelectCategory(ESettingsCategory NewCategory)
{
	Category = NewCategory;
	RebuildRows();
	bWantsFocus = true;
}

void UInGameSettingsWidget::RebuildRows()
{
	using namespace SettingsColor;

	if (!RowList) { return; }
	RowList->ClearChildren();
	RowList->ScrollToStart();
	RowHovers.Reset();
	Text_Language = nullptr;
	Dot_Language = nullptr;
	Sens.Dot = ADS.Dot = nullptr;
	Sens.Slider = ADS.Slider = nullptr;
	Sens.Fill = ADS.Fill = nullptr;
	Sens.Number = ADS.Number = nullptr;

	RowList->AddChild(MakeText(CategoryDesc(Category), 12, TextMuted, false, false, 1.f));

	if (Category == ESettingsCategory::General)
	{
		Dot_Language = AddRow(LOCTEXT("Language", "언어"), LOCTEXT("LanguageDesc", "메뉴와 자막 언어"), MakeLanguageControl());
	}
	else if (Category == ESettingsCategory::Controls)
	{
		Sens.Dot = AddRow(LOCTEXT("Sens", "마우스 감도"), LOCTEXT("SensDesc", "기본 시점 회전 속도"), MakeSliderControl(Sens));
		ADS.Dot = AddRow(LOCTEXT("Ads", "조준 감도 배율"), LOCTEXT("AdsDesc", "조준 중 감도"), MakeSliderControl(ADS));
		Sens.Slider->OnValueChanged.AddDynamic(this, &UInGameSettingsWidget::HandleSensChanged);
		ADS.Slider->OnValueChanged.AddDynamic(this, &UInGameSettingsWidget::HandleADSChanged);
		Sens.Number->OnTextCommitted.AddDynamic(this, &UInGameSettingsWidget::HandleSensCommitted);
		ADS.Number->OnTextCommitted.AddDynamic(this, &UInGameSettingsWidget::HandleADSCommitted);
	}

	Btn_Reset->SetIsEnabled(Category == ESettingsCategory::General || Category == ESettingsCategory::Controls);
	RefreshValues();
}

// 값 · 채움 · 변경 점 · 하단 상태 문구를 현재 값에 맞춘다.
void UInGameSettingsWidget::RefreshValues()
{
	using namespace SettingsColor;

	int32 ChangedCount = 0;
	auto Visible = [](bool b) { return b ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed; };

	for (FSliderRow* Row : { &Sens, &ADS })
	{
		const bool bChanged = !FMath::IsNearlyEqual(Row->Value, Row->Baseline, Row->Step * 0.5f);
		ChangedCount += bChanged ? 1 : 0;
		if (Row->Dot.IsValid()) { Row->Dot->SetVisibility(Visible(bChanged)); }
		if (Row->Fill.IsValid()) { Row->Fill->SetPercent((Row->Value - Row->Min) / (Row->Max - Row->Min)); }
		if (Row->Slider.IsValid()) { Row->Slider->SetValue(Row->Value); }
		if (Row->Number.IsValid()) { Row->Number->SetText(FormatSettingValue(Row->Id, Row->Value)); }
	}

	if (const UMainGameInstance* Settings = GetSettings())
	{
		const FString Language = Settings->GetLanguage();
		const bool bChanged = Language != BaselineLanguage;
		ChangedCount += bChanged ? 1 : 0;
		if (Dot_Language) { Dot_Language->SetVisibility(Visible(bChanged)); }
		// 언어 이름은 번역하지 않고 각 언어로 적는다.
		if (Text_Language) { Text_Language->SetText(FText::FromString(Language == TEXT("en") ? TEXT("English") : TEXT("한국어"))); }
	}

	if (Text_Status)
	{
		Text_Status->SetText(ChangedCount > 0
			? FText::Format(LOCTEXT("StatusChanged", "이번에 바꾼 설정 {0}개 · 바꾸면 바로 적용됩니다"), ChangedCount)
			: LOCTEXT("StatusIdle", "바꾸면 바로 적용됩니다"));
		Text_Status->SetColorAndOpacity(FSlateColor(ChangedCount > 0 ? Accent : TextDesc));
	}
}

// ── 동작 ─────────────────────────────────────────────────────

void UInGameSettingsWidget::SetSliderValue(FSliderRow& Row, float NewValue)
{
	const float Snapped = SnapSettingValue(NewValue, Row.Min, Row.Max, Row.Step);
	const bool bSame = FMath::IsNearlyEqual(Snapped, Row.Value, Row.Step * 0.5f);
	Row.Value = Snapped;

	UMainGameInstance* Settings = GetSettings();
	if (!bSame && Settings)
	{
		if (Row.Id == Sens.Id)
		{
			Settings->SetLookSensitivity(Snapped / UMainGameInstance::SensitivityDisplayScale);
		}
		else
		{
			Settings->SetADSSensitivityMultiplier(Snapped);
		}
		OnApplySettings({ { Row.Id, FString::SanitizeFloat(Snapped) } });
	}
	RefreshValues();
}

void UInGameSettingsWidget::CommitNumber(FSliderRow& Row, const FText& Text, ETextCommit::Type CommitType)
{
	const FString Input = Text.ToString().Replace(TEXT("×"), TEXT("")).TrimStartAndEnd();
	if (CommitType != ETextCommit::OnCleared && Input.IsNumeric())
	{
		SetSliderValue(Row, FCString::Atof(*Input));
		SaveNow();
	}
	else
	{
		RefreshValues();   // 숫자가 아니면 이전 값으로
	}
	if (CommitType == ETextCommit::OnEnter || CommitType == ETextCommit::OnCleared)
	{
		bWantsFocus = true;
	}
}

void UInGameSettingsWidget::CycleLanguage(int32 Direction)
{
	UMainGameInstance* Settings = GetSettings();
	if (!Settings) { return; }

	static const TCHAR* Languages[] = { TEXT("ko"), TEXT("en") };
	constexpr int32 Count = UE_ARRAY_COUNT(Languages);
	const int32 Current = Settings->GetLanguage() == TEXT("en") ? 1 : 0;
	const FString Next = Languages[(Current + Direction + Count) % Count];

	Settings->SetLanguage(Next);
	SaveNow();
	OnApplySettings({ { TEXT("lang"), Next } });
	RefreshValues();
	bWantsFocus = true;
}

void UInGameSettingsWidget::ResetCategory()
{
	if (Category == ESettingsCategory::General)
	{
		if (UMainGameInstance* Settings = GetSettings())
		{
			Settings->SetLanguage(TEXT("ko"));
			OnApplySettings({ { TEXT("lang"), TEXT("ko") } });
			RefreshValues();
		}
	}
	else if (Category == ESettingsCategory::Controls)
	{
		SetSliderValue(Sens, Sens.Default);
		SetSliderValue(ADS, ADS.Default);
	}
	else
	{
		return;
	}
	SaveNow();
	ShowToast(FText::Format(LOCTEXT("ResetToast", "{0} 항목을 기본값으로 되돌렸습니다"), GetCategoryLabel(static_cast<int32>(Category))));
}

void UInGameSettingsWidget::SaveNow()
{
	if (UMainGameInstance* Settings = GetSettings())
	{
		Settings->SaveSettings();
	}
}

void UInGameSettingsWidget::ShowToast(const FText& Message)
{
	Text_Toast->SetText(Message);
	Toast->SetVisibility(ESlateVisibility::HitTestInvisible);
	ToastLeft = SettingsToastSeconds;
}

void UInGameSettingsWidget::HandleResetClicked()
{
	ResetCategory();
	bWantsFocus = true;
}

void UInGameSettingsWidget::HandleLobbyClicked()
{
	ShowToast(LOCTEXT("LobbyToast", "로비로 나가기 확인 창을 엽니다"));
	OnExitToLobby();
	bWantsFocus = true;
}

void UInGameSettingsWidget::HandleCloseClicked()
{
	OnClose();
}

// ── 입력 · 갱신 ──────────────────────────────────────────────

bool UInGameSettingsWidget::IsTypingNumber() const
{
	for (const FSliderRow* Row : { &Sens, &ADS })
	{
		if (Row->Number.IsValid() && Row->Number->HasKeyboardFocus())
		{
			return true;
		}
	}
	return false;
}

FReply UInGameSettingsWidget::NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	const FKey Key = InKeyEvent.GetKey();
	if (!InKeyEvent.IsRepeat() && !IsTypingNumber())
	{
		if (Key == EKeys::Escape)
		{
			OnClose();
			return FReply::Handled();
		}
		if (Key == EKeys::R)
		{
			ResetCategory();
			return FReply::Handled();
		}
		if (Key == EKeys::L)
		{
			HandleLobbyClicked();
			return FReply::Handled();
		}
	}
	return Super::NativeOnKeyDown(InGeometry, InKeyEvent);
}

// 빈 곳을 눌러도 클릭이 게임 화면으로 빠지지 않고 단축키가 계속 동작하게 한다.
FReply UInGameSettingsWidget::NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	return FReply::Handled().SetUserFocus(TakeWidget(), EFocusCause::Mouse);
}

void UInGameSettingsWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	using namespace SettingsColor;

	Super::NativeTick(MyGeometry, InDeltaTime);

	// 컨트롤러가 입력 모드를 바꾼 뒤에 포커스를 잡아야 해서 한 틱 뒤에 처리한다.
	if (bWantsFocus)
	{
		bWantsFocus = false;
		SetKeyboardFocus();
	}

	for (int32 i = 0; i < CategoryCount; ++i)
	{
		if (!NavButtons[i]) { continue; }
		const bool bSelected = i == static_cast<int32>(Category);
		const bool bHovered = NavButtons[i]->IsHovered();
		NavLabels[i]->SetColorAndOpacity(FSlateColor(bSelected ? Text : bHovered ? Accent : TextMuted));
		NavNumbers[i]->SetColorAndOpacity(FSlateColor(bSelected ? Accent : TextOff));
	}

	auto Update = [InDeltaTime](FHover& H)
	{
		if (!H.Button.IsValid() || !H.Label.IsValid()) { return; }
		const bool bEnabled = H.Button->GetIsEnabled();
		const float Goal = bEnabled && H.Button->IsHovered() ? 1.f : 0.f;
		H.Alpha = bEnabled ? FMath::FInterpConstantTo(H.Alpha, Goal, InDeltaTime, 4.f) : 0.f;   // 0.25초

		H.Label->SetColorAndOpacity(FSlateColor(bEnabled ? FMath::Lerp(H.Base, Accent, H.Alpha) : TextOff));
		if (H.Key.IsValid()) { H.Key->SetColorAndOpacity(FSlateColor(bEnabled ? FMath::Lerp(TextSub, Accent, H.Alpha) : TextOff)); }
		if (H.Keycap.IsValid())
		{
			const FLinearColor Edge = bEnabled ? FMath::Lerp(White(0.4f), Accent, H.Alpha) : White(0.18f);
			H.Keycap->SetBrush(MakeSettingsBrush(FLinearColor::Transparent, Edge, 1.f));
		}
		if (H.Bar.IsValid()) { H.Bar->SetRenderScale(FVector2D(H.Alpha, 1.f)); }
	};
	for (FHover& H : FooterHovers) { Update(H); }
	for (FHover& H : RowHovers) { Update(H); }

	if (ToastLeft > 0.f)
	{
		ToastLeft -= InDeltaTime;
		if (ToastLeft <= 0.f) { Toast->SetVisibility(ESlateVisibility::Collapsed); }
	}
}

// ── 배경 그라데이션 ──────────────────────────────────────────

// 시안의 배경 밝기 42% + 가로 그라데이션 .84 → .66(45%) → .74. 채도 70%는 적용하지 않는다.
int32 SSettingsShade::OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
	FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	const FVector2f Size = AllottedGeometry.GetLocalSize();
	const FSlateBrush* WhiteBrush = FCoreStyle::Get().GetBrush("GenericWhiteBox");

	FSlateDrawElement::MakeBox(OutDrawElements, LayerId, AllottedGeometry.ToPaintGeometry(), WhiteBrush,
		ESlateDrawEffect::None, FLinearColor(0.f, 0.f, 0.f, 0.58f));

	FLinearColor Dark = FLinearColor::FromSRGBColor(FColor(6, 6, 6));
	auto Stop = [&](float X, float A)
	{
		Dark.A = A;
		return FSlateGradientStop(FVector2f(Size.X * X, 0.f), Dark);
	};
	TArray<FSlateGradientStop> Stops = { Stop(0.f, 0.84f), Stop(0.45f, 0.66f), Stop(1.f, 0.74f) };
	FSlateDrawElement::MakeGradient(OutDrawElements, LayerId + 1, AllottedGeometry.ToPaintGeometry(), MoveTemp(Stops), Orient_Vertical);
	return LayerId + 2;
}

TSharedRef<SWidget> USettingsShadeWidget::RebuildWidget()
{
	Slate = SNew(SSettingsShade);
	return Slate.ToSharedRef();
}

void USettingsShadeWidget::ReleaseSlateResources(bool bReleaseChildren)
{
	Super::ReleaseSlateResources(bReleaseChildren);
	Slate.Reset();
}

#undef LOCTEXT_NAMESPACE
