// IRONSIGHT 사망 화면 (미니멀 시안 DeathScreen_Minimal.html 기준, 1280×720)

#include "DeathScreenWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Components/Border.h"
#include "Components/BorderSlot.h"
#include "Components/Button.h"
#include "Components/ButtonSlot.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Image.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/ScaleBox.h"
#include "Components/SizeBox.h"
#include "Components/Spacer.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/Font.h"
#include "Engine/PostProcessVolume.h"
#include "Engine/World.h"
#include "Engine/Texture2D.h"
#include "GameFramework/PlayerController.h"
#include "Rendering/DrawElements.h"
#include "Styling/CoreStyle.h"

DEFINE_LOG_CATEGORY_STATIC(LogDeathScreen, Log, All);

// ── 색 토큰 (시안의 CSS 변수) ──
namespace DeathScreenColor
{
	static const FLinearColor Red       = FLinearColor::FromSRGBColor(FColor(0xE0, 0x60, 0x4A));
	static const FLinearColor Accent    = FLinearColor::FromSRGBColor(FColor(0xE8, 0xB2, 0x3A));
	static const FLinearColor Blue      = FLinearColor::FromSRGBColor(FColor(0x8F, 0xB8, 0xDE));
	static const FLinearColor Text      = FLinearColor::FromSRGBColor(FColor(0xED, 0xE8, 0xE1));
	static const FLinearColor TextSub   = FLinearColor::FromSRGBColor(FColor(0xC2, 0xBD, 0xB5));
	static const FLinearColor TextMuted = FLinearColor::FromSRGBColor(FColor(0x9A, 0x96, 0x8F));
	static const FLinearColor TextDim   = FLinearColor::FromSRGBColor(FColor(0x77, 0x73, 0x6D));
	inline FLinearColor White(float A) { return FLinearColor(1.f, 1.f, 1.f, A); }
	inline FLinearColor Dark(uint8 V, float A) { FLinearColor C = FLinearColor::FromSRGBColor(FColor(V, V, V)); C.A = A; return C; }
}

namespace
{
	constexpr float StageW = 1280.f;
	constexpr float StageH = 720.f;
	constexpr float RingRadius = 134.f;
	constexpr float RingWidth = 3.f;
	constexpr float RingFillSeconds = 0.7f;
	constexpr float FadeInSeconds = 0.8f;   // 사망 화면 전체가 나타나는 시간
	constexpr float ToastSeconds = 1.6f;

	FSlateBrush MakeBrush(const FLinearColor& Fill, const FLinearColor& Outline, float OutlineWidth)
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

	FString FormatNumber(double V)
	{
		return FMath::IsNearlyEqual(V, FMath::RoundToDouble(V)) ? FString::Printf(TEXT("%lld"), (int64)FMath::RoundToDouble(V))
		                                                         : FString::Printf(TEXT("%.1f"), V);
	}

	FString MinSec(int32 Sec) { return FString::Printf(TEXT("%d:%02d"), Sec / 60, Sec % 60); }

	// 가장자리에서 안쪽으로 옅어지는 붉은 그림자 (CSS inset box-shadow 근사).
	// 네 변의 띠를 모서리에서 겹쳐 그려 대각선 경계가 생기지 않게 한다.
	void PaintEdges(FSlateWindowElementList& Out, int32 Layer, const FGeometry& G, const FLinearColor& Color, float Thickness)
	{
		const FVector2f Size = G.GetLocalSize();
		const FSlateBrush* White = FCoreStyle::Get().GetBrush("GenericWhiteBox");
		const int32 Steps = FMath::Clamp(FMath::CeilToInt(Thickness / 2.f), 32, 160);   // 띠 하나가 2px 안팎이 되게
		const float Band = Thickness / Steps;

		for (int32 i = 0; i < Steps; ++i)
		{
			const float T = 1.f - (i + 0.5f) / Steps;         // 가장자리 1 → 안쪽 0
			const FLinearColor C(Color.R, Color.G, Color.B, Color.A * T * T);
			const float D = i * Band;

			auto Box = [&](const FVector2f& Offset, const FVector2f& BoxSize)
			{
				FSlateDrawElement::MakeBox(Out, Layer, G.ToPaintGeometry(BoxSize, FSlateLayoutTransform(Offset)), White, ESlateDrawEffect::None, C);
			};
			Box(FVector2f(0, D),                 FVector2f(Size.X, Band));   // 위
			Box(FVector2f(0, Size.Y - D - Band), FVector2f(Size.X, Band));   // 아래
			Box(FVector2f(D, 0),                 FVector2f(Band, Size.Y));   // 왼쪽
			Box(FVector2f(Size.X - D - Band, 0), FVector2f(Band, Size.Y));   // 오른쪽
		}
	}
}

// ─────────────────────────────────────────────────────────────

UDeathScreenWidget::UDeathScreenWidget(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	SetIsFocusable(true);   // Space / Esc 입력을 받기 위해
}

FDeathScreenData UDeathScreenWidget::MakeDummyData()
{
	FDeathScreenData D;
	D.KillerName = FText::FromString(TEXT("Viper_07"));
	D.WeaponName = FText::FromString(TEXT("M4A1"));
	D.HitPart = FText::FromString(TEXT("상체"));
	D.DistanceM = 42;
	D.MapName = FText::FromString(TEXT("블랙사이트 아레나"));
	D.AliveCount = 11; D.PlayerCount = 16;
	D.Rank = 4; D.RankTotal = 11;
	D.Kills = 3; D.Headshots = 1; D.Streak = 3; D.BestStreak = 14;
	D.AliveSec = 161; D.AvgAliveSec = 125; D.Damage = 1240; D.AccuracyPct = 34;
	D.CreditGain = 180; D.CreditTotal = 5380; D.CreditPerKill = 50; D.StreakBonus = 30;
	return D;
}

// 6장 규칙. HTML fmt()와 동일한 결과가 나오도록 옮겼다.
FString UDeathScreenWidget::FormatCompact(int64 Value)
{
	const double N = static_cast<double>(Value);
	FString Out = FString::Printf(TEXT("%lld"), Value);
	bool bUsed = false;
	static const double Divs[3] = { 1e3, 1e6, 1e9 };
	static const TCHAR* Units[3] = { TEXT("K"), TEXT("M"), TEXT("G") };
	for (int32 i = 0; i < 3; ++i)
	{
		const double R = FMath::FloorToDouble((N / Divs[i]) * 10.0 + 0.5) / 10.0;
		if (FMath::Abs(N) >= Divs[i] || (bUsed && FMath::Abs(R) >= 1.0))
		{
			Out = FormatNumber(R) + Units[i];
			bUsed = true;
		}
	}
	return Out;
}

void UDeathScreenWidget::OnRespawnRequested_Implementation()
{
	UE_LOG(LogDeathScreen, Log, TEXT("Respawn requested"));
	RequestRespawn();   // 서버 리스폰 요청 + 입력 모드 복구 + 위젯 제거
}

void UDeathScreenWidget::OnExitToLobbyRequested_Implementation()
{
	UE_LOG(LogDeathScreen, Log, TEXT("ExitToLobby requested"));
	RequestReturnToLobby();
}

// ── 생성 ─────────────────────────────────────────────────────

void UDeathScreenWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	BuildWidgetTree();
	Total = Remaining = RespawnDelaySec;
	RefreshData();
	SetState(EDeathScreenState::Waiting);
}

// 인자는 모두 시안의 CSS px 값이다. UMG 글자 크기는 96DPI 포인트라 0.75를 곱한다.
FSlateFontInfo UDeathScreenWidget::MakeFont(float Px, bool bNumber, bool bBold, float TrackingPx) const
{
	const float Size = Px * 0.75f;
	UFont* Custom = bNumber ? NumberFont.Get() : KoreanFont.Get();
	// 숫자 글꼴(Barlow Condensed)이 없으면 엔진의 좁은 글꼴로 대신한다.
	FSlateFontInfo Info = Custom ? FSlateFontInfo(Custom, Size)
	                             : FCoreStyle::GetDefaultFontStyle(bNumber ? "BoldCondensed" : bBold ? "Bold" : "Regular", Size);
	if (TrackingPx != 0.f)
	{
		Info.LetterSpacing = FMath::RoundToInt(TrackingPx / Px * 1000.f);
	}
	return Info;
}

UTextBlock* UDeathScreenWidget::MakeText(const FString& Text, float Px, const FLinearColor& Color, bool bNumber, bool bBold, float TrackingPx)
{
	UTextBlock* T = WidgetTree->ConstructWidget<UTextBlock>();
	T->SetText(FText::FromString(Text));
	T->SetFont(MakeFont(Px, bNumber, bBold, TrackingPx));
	T->SetColorAndOpacity(FSlateColor(Color));
	return T;
}

UBorder* UDeathScreenWidget::MakeBox(const FLinearColor& Fill, const FLinearColor& Outline, float OutlineWidth)
{
	UBorder* B = WidgetTree->ConstructWidget<UBorder>();
	B->SetBrush(MakeBrush(Fill, Outline, OutlineWidth));
	B->SetPadding(FMargin(0));
	B->SetHorizontalAlignment(HAlign_Fill);
	B->SetVerticalAlignment(VAlign_Fill);
	return B;
}

USizeBox* UDeathScreenWidget::MakeSized(UWidget* Content, float Width, float Height)
{
	USizeBox* Box = WidgetTree->ConstructWidget<USizeBox>();
	if (Width > 0.f) { Box->SetWidthOverride(Width); }
	if (Height > 0.f) { Box->SetHeightOverride(Height); }
	if (Content) { Box->SetContent(Content); }
	return Box;
}

// 배경 없는 버튼. 상태별 모양은 글자·테두리·막대 색으로만 표현한다.
UButton* UDeathScreenWidget::MakeFlatButton(UWidget* Content)
{
	UButton* Btn = WidgetTree->ConstructWidget<UButton>();
	FSlateBrush None;
	None.DrawAs = ESlateBrushDrawType::NoDrawType;
	FButtonStyle Style;
	Style.SetNormal(None);
	Style.SetHovered(None);
	Style.SetPressed(None);
	Style.SetDisabled(None);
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

// CSS .btn : [키 표시] 12px [글자], 아래 3px 막대 (hover 때 왼쪽에서 채워진다)
UButton* UDeathScreenWidget::MakeActionButton(const FString& Key, float KeyMinWidth, const FString& Label,
	TObjectPtr<UBorder>& OutKeycap, TObjectPtr<UTextBlock>& OutKey, TObjectPtr<UTextBlock>& OutLabel, TObjectPtr<UWidget>& OutBar)
{
	using namespace DeathScreenColor;

	OutKey = MakeText(Key, 13, TextSub, true);
	OutKeycap = MakeBox(FLinearColor::Transparent, White(0.45f), 1.f);
	OutKeycap->SetPadding(FMargin(5, 0));
	OutKeycap->SetHorizontalAlignment(HAlign_Center);
	OutKeycap->SetVerticalAlignment(VAlign_Center);
	OutKeycap->SetContent(OutKey);
	USizeBox* KeySize = MakeSized(OutKeycap, 0.f, 24.f);
	KeySize->SetMinDesiredWidth(KeyMinWidth);

	OutLabel = MakeText(Label, 18, Text);

	UHorizontalBox* Row = WidgetTree->ConstructWidget<UHorizontalBox>();
	Row->AddChildToHorizontalBox(KeySize)->SetVerticalAlignment(VAlign_Center);
	UHorizontalBoxSlot* LabelSlot = Row->AddChildToHorizontalBox(OutLabel);
	LabelSlot->SetPadding(FMargin(12, 0, 0, 0));
	LabelSlot->SetVerticalAlignment(VAlign_Center);

	OutBar = MakeSized(MakeBox(Accent), 0.f, 3.f);
	OutBar->SetRenderTransformPivot(FVector2D(0.f, 0.5f));
	OutBar->SetRenderScale(FVector2D(0.f, 1.f));

	UVerticalBox* Col = WidgetTree->ConstructWidget<UVerticalBox>();
	Col->AddChildToVerticalBox(Row)->SetPadding(FMargin(2, 12, 2, 11));
	Col->AddChildToVerticalBox(OutBar);
	return MakeFlatButton(Col);
}

// CSS .stat : 폭 160, 좌우 22, 왼쪽 구분선, 라벨 11 / 값 40 / 흰 밑줄
UWidget* UDeathScreenWidget::MakeStatCell(bool bDivider, const FString& Label, const FLinearColor& ValueColor, TObjectPtr<UTextBlock>& OutValue)
{
	using namespace DeathScreenColor;

	UVerticalBox* Col = WidgetTree->ConstructWidget<UVerticalBox>();
	Col->AddChildToVerticalBox(MakeText(Label, 11, TextMuted));
	OutValue = MakeText(TEXT(""), 40, ValueColor, true);
	UBorder* ValueHolder = MakeBox(FLinearColor::Transparent);
	ValueHolder->SetVerticalAlignment(VAlign_Center);
	ValueHolder->SetContent(OutValue);
	Col->AddChildToVerticalBox(MakeSized(ValueHolder, 0.f, 40.f))->SetPadding(FMargin(0, 4, 0, 0));
	Col->AddChildToVerticalBox(MakeSized(MakeBox(White(0.5f)), 0.f, 1.f))->SetPadding(FMargin(0, 9, 0, 0));

	UHorizontalBox* Cell = WidgetTree->ConstructWidget<UHorizontalBox>();
	Cell->AddChildToHorizontalBox(MakeSized(MakeBox(bDivider ? White(0.16f) : FLinearColor::Transparent), 1.f, 0.f))->SetVerticalAlignment(VAlign_Fill);
	UHorizontalBoxSlot* ColSlot = Cell->AddChildToHorizontalBox(Col);
	ColSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	ColSlot->SetPadding(FMargin(21, 0, 22, 0));
	return MakeSized(Cell, 160.f, 0.f);
}

void UDeathScreenWidget::BuildWidgetTree()
{
	using namespace DeathScreenColor;

	if (!WidgetTree)
	{
		WidgetTree = NewObject<UWidgetTree>(this, TEXT("WidgetTree"), RF_Transient);
	}
	if (WidgetTree->RootWidget)
	{
		return;   // BP가 자기 레이아웃을 가지고 있으면 그대로 둔다
	}

	// 루트: [배경 어둡게 (화면 전체)] 아래, [1280×720 UI (비율 유지)] 위
	UOverlay* Root = WidgetTree->ConstructWidget<UOverlay>();
	WidgetTree->RootWidget = Root;
	UDeathBackdropWidget* Backdrop = WidgetTree->ConstructWidget<UDeathBackdropWidget>();
	Backdrop->SetVisibility(ESlateVisibility::HitTestInvisible);
	UOverlaySlot* BackdropSlot = Root->AddChildToOverlay(Backdrop);
	BackdropSlot->SetHorizontalAlignment(HAlign_Fill);
	BackdropSlot->SetVerticalAlignment(VAlign_Fill);
	UScaleBox* Scale = WidgetTree->ConstructWidget<UScaleBox>();
	Scale->SetStretch(EStretch::ScaleToFit);
	UOverlaySlot* ScaleSlot = Root->AddChildToOverlay(Scale);
	ScaleSlot->SetHorizontalAlignment(HAlign_Fill);
	ScaleSlot->SetVerticalAlignment(VAlign_Fill);

	Stage = WidgetTree->ConstructWidget<UCanvasPanel>();
	Scale->AddChild(MakeSized(Stage, StageW, StageH));

	auto AddCentered = [](UVerticalBox* Box, UWidget* W, float TopPad) -> UVerticalBoxSlot*
	{
		UVerticalBoxSlot* S = Box->AddChildToVerticalBox(W);
		S->SetHorizontalAlignment(HAlign_Center);
		S->SetPadding(FMargin(0, TopPad, 0, 0));
		return S;
	};
	// 화면 가로 가운데에 내용 크기로 배치. AnchorY 0 = 위에서 Y, 1 = 아래에서 -Y
	auto Place = [this](UWidget* W, float AnchorY, float Y)
	{
		UCanvasPanelSlot* S = Stage->AddChildToCanvas(W);
		S->SetAutoSize(true);
		S->SetAnchors(FAnchors(0.5f, AnchorY));
		S->SetAlignment(FVector2D(0.5f, AnchorY));
		S->SetPosition(FVector2D(0, Y));
	};

	// 상단: 사망 알림
	{
		UVerticalBox* Col = WidgetTree->ConstructWidget<UVerticalBox>();
		AddCentered(Col, MakeText(TEXT("ELIMINATED"), 14, Red, true, true, 6.f), 0.f);
		UHorizontalBox* Kill = WidgetTree->ConstructWidget<UHorizontalBox>();
		Text_KillerName = MakeText(TEXT(""), 15, Text, false, true);
		Text_KillRest = MakeText(TEXT(""), 15, TextSub);
		Kill->AddChildToHorizontalBox(Text_KillerName);
		Kill->AddChildToHorizontalBox(Text_KillRest);
		AddCentered(Col, Kill, 6.f);
		Place(Col, 0.f, 68.f);
		KillInfo = Col;
	}

	// 중앙: 쿨다운 링 + 버튼
	{
		UVerticalBox* Center = WidgetTree->ConstructWidget<UVerticalBox>();

		Ring = WidgetTree->ConstructWidget<UDeathRingWidget>();
		Ring->SetVisibility(ESlateVisibility::HitTestInvisible);
		UVerticalBox* TimerCol = WidgetTree->ConstructWidget<UVerticalBox>();
		Text_Caption = MakeText(TEXT(""), 14, TextMuted, false, false, 1.f);
		AddCentered(TimerCol, Text_Caption, 0.f);
		Text_Count = MakeText(TEXT(""), 128, Text, true);
		UBorder* CountHolder = MakeBox(FLinearColor::Transparent);
		CountHolder->SetHorizontalAlignment(HAlign_Center);
		CountHolder->SetVerticalAlignment(VAlign_Center);
		CountHolder->SetContent(Text_Count);
		AddCentered(TimerCol, MakeSized(CountHolder, 0.f, 128.f), 4.f);

		UOverlay* TimerOverlay = WidgetTree->ConstructWidget<UOverlay>();
		UOverlaySlot* RingSlot = TimerOverlay->AddChildToOverlay(Ring);
		RingSlot->SetHorizontalAlignment(HAlign_Fill); RingSlot->SetVerticalAlignment(VAlign_Fill);
		UOverlaySlot* TextSlot = TimerOverlay->AddChildToOverlay(TimerCol);
		TextSlot->SetHorizontalAlignment(HAlign_Center); TextSlot->SetVerticalAlignment(VAlign_Center);
		AddCentered(Center, MakeSized(TimerOverlay, 280.f, 280.f), 0.f);

		UHorizontalBox* Buttons = WidgetTree->ConstructWidget<UHorizontalBox>();
		Btn_ExitLobby = MakeActionButton(TEXT("ESC"), 40.f, TEXT("로비로 나가기"), ExitKeycap, Text_ExitKey, Text_ExitLabel, ExitBar);
		Buttons->AddChildToHorizontalBox(Btn_ExitLobby);
		Btn_Respawn = MakeActionButton(TEXT("SPACE"), 56.f, TEXT("리스폰"), RespawnKeycap, Text_RespawnKey, Text_RespawnLabel, RespawnBar);
		Buttons->AddChildToHorizontalBox(Btn_Respawn)->SetPadding(FMargin(72, 0, 0, 0));
		AddCentered(Center, Buttons, 56.f);

		Place(Center, 0.f, 146.f);
		CenterStack = Center;
	}

	// 하단: 이번 생존 기록
	{
		UVerticalBox* Col = WidgetTree->ConstructWidget<UVerticalBox>();
		AddCentered(Col, MakeText(TEXT("이번 생존 기록"), 11, TextMuted, false, false, 2.f), 0.f);
		UHorizontalBox* Row = WidgetTree->ConstructWidget<UHorizontalBox>();
		const TCHAR* Labels[4] = { TEXT("처치"), TEXT("연속 처치"), TEXT("생존 시간"), TEXT("가한 피해") };
		for (int32 i = 0; i < 4; ++i)
		{
			Row->AddChildToHorizontalBox(MakeStatCell(i > 0, Labels[i], Text, Text_StatValue[i]));
		}
		Row->AddChildToHorizontalBox(MakeStatCell(true, TEXT("획득 크레딧"), Accent, Text_CreditGain));
		AddCentered(Col, Row, 14.f);
		Place(Col, 1.f, -52.f);
		SummaryBlock = Col;
	}

	// 로비로 나가기 확인 창
	{
		ConfirmOverlay = MakeBox(Dark(5, 0.72f));
		ConfirmOverlay->SetHorizontalAlignment(HAlign_Center);
		ConfirmOverlay->SetVerticalAlignment(VAlign_Center);

		UVerticalBox* Col = WidgetTree->ConstructWidget<UVerticalBox>();
		AddCentered(Col, MakeText(TEXT("로비로 나가시겠습니까?"), 20, Text, false, true), 0.f);
		Text_ConfirmBody = MakeText(TEXT(""), 13, TextMuted);
		Text_ConfirmBody->SetAutoWrapText(true);
		Text_ConfirmBody->SetJustification(ETextJustify::Center);
		Text_ConfirmBody->SetLineHeightPercentage(1.35f);
		Col->AddChildToVerticalBox(Text_ConfirmBody)->SetPadding(FMargin(0, 10, 0, 0));
		Col->AddChildToVerticalBox(MakeSized(MakeBox(White(0.25f)), 0.f, 1.f))->SetPadding(FMargin(0, 22, 0, 0));

		UHorizontalBox* Btns = WidgetTree->ConstructWidget<UHorizontalBox>();
		UBorder* CancelPad = MakeBox(FLinearColor::Transparent);
		CancelPad->SetPadding(FMargin(4, 8));
		CancelPad->SetContent(MakeText(TEXT("취소"), 15, TextSub));
		Btn_Cancel = MakeFlatButton(CancelPad);
		Btns->AddChildToHorizontalBox(Btn_Cancel);

		UVerticalBox* ExitCol = WidgetTree->ConstructWidget<UVerticalBox>();
		AddCentered(ExitCol, MakeText(TEXT("나가기"), 15, Text, false, true), 8.f);
		ExitCol->AddChildToVerticalBox(MakeSized(MakeBox(Accent), 0.f, 3.f))->SetPadding(FMargin(0, 9, 0, 0));
		Btn_Exit = MakeFlatButton(ExitCol);
		Btns->AddChildToHorizontalBox(Btn_Exit)->SetPadding(FMargin(48, 0, 0, 0));
		AddCentered(Col, Btns, 14.f);

		ConfirmOverlay->SetContent(MakeSized(Col, 380.f, 0.f));
		ConfirmOverlay->SetVisibility(ESlateVisibility::Collapsed);

		UCanvasPanelSlot* S = Stage->AddChildToCanvas(ConfirmOverlay);
		S->SetAnchors(FAnchors(0.f, 0.f, 1.f, 1.f));
		S->SetOffsets(FMargin(-StageW));   // 16:9가 아닌 화면에서도 가장자리까지 덮는다
	}

	// 알림: 글자 + 주황 밑줄
	{
		UVerticalBox* Col = WidgetTree->ConstructWidget<UVerticalBox>();
		Text_Toast = MakeText(TEXT(""), 13, Text);
		AddCentered(Col, Text_Toast, 0.f);
		FLinearColor Line = Accent; Line.A = 0.8f;
		Col->AddChildToVerticalBox(MakeSized(MakeBox(Line), 0.f, 1.f))->SetPadding(FMargin(0, 4, 0, 0));
		Col->SetVisibility(ESlateVisibility::Collapsed);
		Toast = Col;
		Place(Col, 0.f, 118.f);
	}

	Btn_ExitLobby->OnClicked.AddDynamic(this, &UDeathScreenWidget::HandleLobbyClicked);
	Btn_Respawn->OnClicked.AddDynamic(this, &UDeathScreenWidget::HandleRespawnClicked);
	Btn_Cancel->OnClicked.AddDynamic(this, &UDeathScreenWidget::HandleCancelClicked);
	Btn_Exit->OnClicked.AddDynamic(this, &UDeathScreenWidget::HandleExitClicked);
}

// ── 표시 ─────────────────────────────────────────────────────

void UDeathScreenWidget::Show(const FDeathScreenData& InData, float InRespawnDelaySec)
{
	Data = InData;
	RespawnDelaySec = FMath::Max(0.f, InRespawnDelaySec);
	Total = Remaining = RespawnDelaySec;
	AnimTime = 0.f;
	bConfirmOpen = false;
	if (ConfirmOverlay) { ConfirmOverlay->SetVisibility(ESlateVisibility::Collapsed); }
	if (Toast) { Toast->SetVisibility(ESlateVisibility::Collapsed); }
	ToastLeft = 0.f;

	RefreshData();
	SetSceneGrayscale(true);
	SetRenderOpacity(bReduceMotion ? 1.f : 0.f);   // 첫 프레임에 화면이 번쩍이지 않게 투명에서 시작
	SetState(RespawnDelaySec <= 0.f ? EDeathScreenState::Ready : EDeathScreenState::Waiting);

	if (!IsInViewport())
	{
		AddToViewport(100);
	}
	if (APlayerController* PC = GetOwningPlayer())
	{
		FInputModeUIOnly Mode;
		Mode.SetWidgetToFocus(TakeWidget());
		PC->SetInputMode(Mode);
		PC->SetShowMouseCursor(true);
	}
}

void UDeathScreenWidget::RefreshData()
{
	if (!Text_KillerName) { return; }


	// 처치자 없음(자멸/자진 이탈)이면 문구만 보여준다. 비어 있는 항목(무기, 부위, 거리)은 생략한다.
	Text_KillerName->SetText(Data.KillerName);
	FString Rest;
	if (Data.KillerName.IsEmpty())
	{
		Rest = TEXT("스스로 쓰러졌습니다");
	}
	else
	{
		if (!Data.WeaponName.IsEmpty()) { Rest += TEXT(" · ") + Data.WeaponName.ToString(); }
		if (!Data.HitPart.IsEmpty()) { Rest += TEXT(" · ") + Data.HitPart.ToString(); }
		if (Data.DistanceM > 0) { Rest += FString::Printf(TEXT(" · %dm"), Data.DistanceM); }
	}
	Text_KillRest->SetText(FText::FromString(Rest));

	const FString Values[4] = { FormatCompact(Data.Kills), FormatCompact(Data.Streak), MinSec(Data.AliveSec), FormatCompact(Data.Damage) };
	for (int32 i = 0; i < 4; ++i)
	{
		Text_StatValue[i]->SetText(FText::FromString(Values[i]));
	}

	const FString Gain = TEXT("+") + FormatCompact(Data.CreditGain);
	Text_CreditGain->SetText(FText::FromString(bReduceMotion ? Gain : FString(TEXT("+0"))));   // NativeTick에서 올라간다
	Text_ConfirmBody->SetText(FText::FromString(FString::Printf(
		TEXT("획득한 크레딧(%s)은 지급되고, 연속 처치 기록은 초기화됩니다."), *Gain)));
}

void UDeathScreenWidget::SetState(EDeathScreenState NewState)
{
	using namespace DeathScreenColor;
	State = NewState;
	if (!Text_Count) { return; }

	const bool bReady = State != EDeathScreenState::Waiting;
	if (!bReady) { ReadyFillTime = 0.f; }
	Btn_Respawn->SetIsEnabled(State == EDeathScreenState::Ready);

	Text_Caption->SetText(FText::FromString(State == EDeathScreenState::Spawning ? TEXT("투입 중") : bReady ? TEXT("리스폰 가능") : TEXT("리스폰까지")));
	Text_Caption->SetColorAndOpacity(FSlateColor(bReady ? Accent : TextMuted));
	if (bReady)
	{
		Text_Count->SetFont(MakeFont(56, true, false, 4.f));
		Text_Count->SetText(FText::FromString(TEXT("READY")));
		Text_Count->SetColorAndOpacity(FSlateColor(Accent));
		Text_Count->SetRenderTranslation(FVector2D(0.f, 5.f));
	}
	else
	{
		Text_Count->SetFont(MakeFont(128, true, false, 0.f));
		Text_Count->SetColorAndOpacity(FSlateColor(Text));
		Text_Count->SetRenderTranslation(FVector2D::ZeroVector);
	}

	RefreshCountdown();
	RefreshButtons(0.f);
}

// hover 중이면 글자·키 표시를 주황으로 바꾸고 아래 막대를 왼쪽에서 채운다.
void UDeathScreenWidget::RefreshButtons(float DeltaTime)
{
	using namespace DeathScreenColor;

	auto Apply = [&](UButton* Btn, float& Hover, UBorder* Keycap, UTextBlock* Key, UTextBlock* Label, UWidget* Bar)
	{
		const bool bEnabled = Btn->GetIsEnabled();
		const float Goal = bEnabled && Btn->IsHovered() ? 1.f : 0.f;
		Hover = bReduceMotion ? Goal : FMath::FInterpConstantTo(Hover, Goal, DeltaTime, 4.f);   // 0.25초
		if (!bEnabled) { Hover = 0.f; }

		const FLinearColor LabelColor = bEnabled ? FMath::Lerp(Text, Accent, Hover) : TextDim;
		const FLinearColor KeyColor = bEnabled ? FMath::Lerp(TextSub, Accent, Hover) : TextDim;
		const FLinearColor Edge = bEnabled ? FMath::Lerp(White(0.45f), Accent, Hover) : White(0.2f);
		Label->SetColorAndOpacity(FSlateColor(LabelColor));
		Key->SetColorAndOpacity(FSlateColor(KeyColor));
		Keycap->SetBrush(MakeBrush(FLinearColor::Transparent, Edge, 1.f));
		Bar->SetRenderScale(FVector2D(1.f - FMath::Square(1.f - Hover), 1.f));
	};
	Apply(Btn_ExitLobby, ExitHover, ExitKeycap, Text_ExitKey, Text_ExitLabel, ExitBar);
	Apply(Btn_Respawn, RespawnHover, RespawnKeycap, Text_RespawnKey, Text_RespawnLabel, RespawnBar);
}

void UDeathScreenWidget::RefreshCountdown()
{
	if (!Text_Count) { return; }
	if (State == EDeathScreenState::Waiting)
	{
		const int32 Secs = FMath::CeilToInt(Remaining);
		Text_Count->SetText(FText::AsNumber(Secs));
		Text_RespawnLabel->SetText(FText::FromString(FString::Printf(TEXT("리스폰 %d"), Secs)));
	}
	else
	{
		Text_RespawnLabel->SetText(FText::FromString(State == EDeathScreenState::Spawning ? TEXT("투입 중…") : TEXT("리스폰")));
	}
}

// ── 동작 ─────────────────────────────────────────────────────

// 사망 화면이 떠 있는 동안만 뒤의 게임 화면을 흑백으로 만든다. 이 클라이언트에만 생기는 액터다.
void UDeathScreenWidget::SetSceneGrayscale(bool bEnable)
{
	if (!bEnable)
	{
		if (IsValid(GrayscaleVolume)) { GrayscaleVolume->Destroy(); }
		GrayscaleVolume = nullptr;
		return;
	}
	UWorld* World = GetWorld();
	if (!World || IsValid(GrayscaleVolume)) { return; }

	FActorSpawnParameters Params;
	Params.ObjectFlags |= RF_Transient;
	GrayscaleVolume = World->SpawnActor<APostProcessVolume>(Params);
	if (GrayscaleVolume)
	{
		GrayscaleVolume->bUnbound = true;
		GrayscaleVolume->Priority = 100.f;
		GrayscaleVolume->BlendWeight = bReduceMotion ? 1.f : 0.f;
		GrayscaleVolume->Settings.bOverride_ColorSaturation = true;
		GrayscaleVolume->Settings.ColorSaturation = FVector4(1.f, 1.f, 1.f, 0.f);
	}
}

void UDeathScreenWidget::NativeDestruct()
{
	SetSceneGrayscale(false);
	Super::NativeDestruct();
}

void UDeathScreenWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	AnimTime += InDeltaTime;

	// 화면 전체(배경 · UI)와 뒤의 흑백 처리가 함께 페이드 인
	const float Fade = bReduceMotion ? 1.f : FMath::SmoothStep(0.f, 1.f, AnimTime / FadeInSeconds);
	SetRenderOpacity(Fade);
	if (IsValid(GrayscaleVolume)) { GrayscaleVolume->BlendWeight = Fade; }

	// 획득 크레딧: 띠가 나타난 뒤 0에서 실제 값까지 올라간다(0.4초 뒤 시작, 1초, ease-out).
	if (Text_CreditGain && !bReduceMotion)
	{
		const float T = FMath::Clamp((AnimTime - 0.4f) / 1.f, 0.f, 1.f);
		const int64 Shown = FMath::RoundToInt64(static_cast<double>(Data.CreditGain) * (1.f - FMath::Square(1.f - T)));
		Text_CreditGain->SetText(FText::FromString(TEXT("+") + FormatCompact(Shown)));
	}

	// 카운트다운은 대기 상태에서만 흐른다 (리스폰을 눌러도 다시 시작하지 않음)
	if (State == EDeathScreenState::Waiting)
	{
		Remaining = FMath::Max(0.f, Remaining - InDeltaTime);
		if (Remaining <= 0.f) { SetState(EDeathScreenState::Ready); }
		else { RefreshCountdown(); }
	}

	// 등장 연출: 0.4초 동안 나타남. 상단 → 중앙(0.1초 뒤) → 하단(0.2초 뒤)
	auto Reveal = [this](UWidget* W, float Delay)
	{
		if (!W) { return; }
		const float A = bReduceMotion ? 1.f : FMath::Clamp((AnimTime - Delay) / 0.4f, 0.f, 1.f);
		W->SetRenderOpacity(1.f - FMath::Square(1.f - A));
	};
	Reveal(KillInfo, 0.f);
	Reveal(CenterStack, 0.1f);
	Reveal(SummaryBlock, 0.2f);

	RefreshButtons(InDeltaTime);

	if (Ring)
	{
		if (State == EDeathScreenState::Waiting)
		{
			// 남은 시간만큼: 6시에서 시작해 시계 반대 방향
			const float Frac = Total > 0.f ? FMath::Clamp(Remaining / Total, 0.f, 1.f) : 0.f;
			Ring->SetRing(Frac, false, DeathScreenColor::Blue);
		}
		else
		{
			// 끝나면 주황 링이 시계 방향으로 0.7초 동안 다시 가득 참
			ReadyFillTime += InDeltaTime;
			const float T = bReduceMotion ? 1.f : FMath::Clamp(ReadyFillTime / RingFillSeconds, 0.f, 1.f);
			Ring->SetRing(1.f - FMath::Cube(1.f - T), true, DeathScreenColor::Accent);
		}
	}


	if (ToastLeft > 0.f)
	{
		ToastLeft -= InDeltaTime;
		if (ToastLeft <= 0.f) { Toast->SetVisibility(ESlateVisibility::Collapsed); }
	}
}

FReply UDeathScreenWidget::NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	const FKey Key = InKeyEvent.GetKey();
	if (Key == EKeys::Escape)
	{
		if (bConfirmOpen) { CloseConfirm(); } else { OpenConfirm(); }
		return FReply::Handled();
	}
	if (Key == EKeys::SpaceBar)
	{
		if (!bConfirmOpen && State == EDeathScreenState::Ready)
		{
			DoRespawn();
			return FReply::Handled();
		}
		return FReply::Unhandled();   // 대기 중에는 반응 없음
	}
	return Super::NativeOnKeyDown(InGeometry, InKeyEvent);
}

void UDeathScreenWidget::OpenConfirm()
{
	if (bConfirmOpen || !ConfirmOverlay) { return; }
	bConfirmOpen = true;
	ConfirmOverlay->SetVisibility(ESlateVisibility::Visible);   // 뒤쪽 클릭 차단
	Btn_Cancel->SetKeyboardFocus();                              // 실수로 나가지 않도록 취소에 포커스
}

void UDeathScreenWidget::CloseConfirm()
{
	if (!bConfirmOpen || !ConfirmOverlay) { return; }
	bConfirmOpen = false;
	ConfirmOverlay->SetVisibility(ESlateVisibility::Collapsed);
	SetKeyboardFocus();   // Esc / Space를 계속 받도록 위젯으로 되돌림
}

void UDeathScreenWidget::ShowToast(const FString& Message)
{
	Text_Toast->SetText(FText::FromString(Message));
	Toast->SetVisibility(ESlateVisibility::HitTestInvisible);
	ToastLeft = ToastSeconds;
}

void UDeathScreenWidget::DoRespawn()
{
	if (State != EDeathScreenState::Ready || bConfirmOpen) { return; }
	SetState(EDeathScreenState::Spawning);
	ShowToast(TEXT("아레나에 다시 투입됩니다"));
	OnRespawnRequested();
}

void UDeathScreenWidget::DoExit()
{
	CloseConfirm();
	ShowToast(TEXT("로비로 이동합니다"));
	OnExitToLobbyRequested();
}

// ── 직접 그리는 레이어 ───────────────────────────────────────
// 배경 어둡게와 카운트다운 링은 별도 위젯으로 만들어 UI 아래에 둔다.
// (UUserWidget::NativePaint는 자식 위젯보다 위에 그려지므로 쓰지 않는다.)

int32 SDeathBackdrop::OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
	FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	const FVector2f Size = AllottedGeometry.GetLocalSize();
	const float S = FMath::Min(Size.X / StageW, Size.Y / StageH);
	const FSlateBrush* WhiteBrush = FCoreStyle::Get().GetBrush("GenericWhiteBox");

	// 시안의 배경 필터 brightness(.42). 흑백 처리는 SetSceneGrayscale에서 한다.
	FSlateDrawElement::MakeBox(OutDrawElements, LayerId, AllottedGeometry.ToPaintGeometry(), WhiteBrush,
		ESlateDrawEffect::None, DeathScreenColor::Dark(0, 0.58f));

	// 전체 어둡게 (시안의 타원 그라데이션 0.4~0.62를 평면으로 근사)
	FSlateDrawElement::MakeBox(OutDrawElements, LayerId, AllottedGeometry.ToPaintGeometry(), WhiteBrush,
		ESlateDrawEffect::None, DeathScreenColor::Dark(8, 0.52f));

	// 아래 240px 그라데이션 (바닥 0.7 → 0)
	const float Height = 240.f * S;
	constexpr int32 Steps = 80;
	const float Band = Height / Steps;
	for (int32 i = 0; i < Steps; ++i)
	{
		FSlateDrawElement::MakeBox(OutDrawElements, LayerId + 1,
			AllottedGeometry.ToPaintGeometry(FVector2f(Size.X, Band), FSlateLayoutTransform(FVector2f(0.f, Size.Y - Height + i * Band))),
			WhiteBrush, ESlateDrawEffect::None, DeathScreenColor::Dark(5, 0.7f * (i + 0.5f) / Steps));
	}

	// 가장자리의 붉은 안쪽 그림자
	FLinearColor Blood = FLinearColor::FromSRGBColor(FColor(150, 30, 20));
	Blood.A = 0.3f;
	PaintEdges(OutDrawElements, LayerId + 2, AllottedGeometry, Blood, 140.f * S);
	return LayerId + 3;
}

int32 SDeathRing::OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
	FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	const FVector2f Center = AllottedGeometry.GetLocalSize() * 0.5f;

	// 가득 찬 원은 선분 이음새가 생기지 않도록 외곽선 상자로 그린다.
	auto DrawCircle = [&](int32 Layer, const FLinearColor& C)
	{
		const float Outer = RingRadius + RingWidth * 0.5f;
		FSlateRoundedBoxBrush Brush(FLinearColor::Transparent, Outer, C, RingWidth);
		FSlateDrawElement::MakeBox(OutDrawElements, Layer,
			AllottedGeometry.ToPaintGeometry(FVector2f(Outer * 2.f, Outer * 2.f), FSlateLayoutTransform(Center - FVector2f(Outer, Outer))),
			&Brush, ESlateDrawEffect::None, FLinearColor::Transparent);   // 채움색은 InTint라 투명, 외곽선 색은 브러시 값
	};

	DrawCircle(LayerId, DeathScreenColor::White(0.14f));

	if (Fraction >= 0.999f)
	{
		DrawCircle(LayerId + 1, Color);
	}
	else if (Fraction > 0.f)
	{
		// 6시에서 시작. 화면 좌표(y 아래)라 각도가 늘면 시계 방향이다.
		const float Direction = bClockwise ? 1.f : -1.f;
		const int32 Segs = FMath::Max(2, FMath::CeilToInt(160.f * Fraction));
		TArray<FVector2f> Pts;
		Pts.Reserve(Segs + 1);
		for (int32 i = 0; i <= Segs; ++i)
		{
			const float A = HALF_PI + Direction * 2.f * PI * Fraction * (static_cast<float>(i) / Segs);
			Pts.Add(Center + FVector2f(FMath::Cos(A), FMath::Sin(A)) * RingRadius);
		}
		FSlateDrawElement::MakeLines(OutDrawElements, LayerId + 1, AllottedGeometry.ToPaintGeometry(), Pts,
			ESlateDrawEffect::None, Color, true, RingWidth);
	}
	return LayerId + 2;
}

TSharedRef<SWidget> UDeathBackdropWidget::RebuildWidget()
{
	Slate = SNew(SDeathBackdrop);
	return Slate.ToSharedRef();
}

void UDeathBackdropWidget::ReleaseSlateResources(bool bReleaseChildren)
{
	Super::ReleaseSlateResources(bReleaseChildren);
	Slate.Reset();
}

TSharedRef<SWidget> UDeathRingWidget::RebuildWidget()
{
	Slate = SNew(SDeathRing);
	return Slate.ToSharedRef();
}

void UDeathRingWidget::ReleaseSlateResources(bool bReleaseChildren)
{
	Super::ReleaseSlateResources(bReleaseChildren);
	Slate.Reset();
}

void UDeathRingWidget::SetRing(float Fraction, bool bClockwise, const FLinearColor& Color)
{
	if (Slate.IsValid()) { Slate->SetRing(Fraction, bClockwise, Color); }
}
