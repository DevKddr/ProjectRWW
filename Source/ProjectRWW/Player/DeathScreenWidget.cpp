// IRONSIGHT 사망 화면 (작업서 DeathScreen_작업서.md 기준)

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
#include "Engine/Texture2D.h"
#include "GameFramework/PlayerController.h"
#include "Rendering/DrawElements.h"
#include "Styling/CoreStyle.h"

DEFINE_LOG_CATEGORY_STATIC(LogDeathScreen, Log, All);

// ── 색 토큰 (작업서 2장) ──
namespace DeathScreenColor
{
	static const FLinearColor DeathRed  = FLinearColor::FromSRGBColor(FColor(0xD9, 0x50, 0x3C));
	static const FLinearColor Accent    = FLinearColor::FromSRGBColor(FColor(0xE8, 0xB2, 0x3A));
	static const FLinearColor AccentText= FLinearColor::FromSRGBColor(FColor(0x1A, 0x14, 0x06));
	static const FLinearColor Text      = FLinearColor::FromSRGBColor(FColor(0xED, 0xE8, 0xE1));
	static const FLinearColor TextSub   = FLinearColor::FromSRGBColor(FColor(0xC2, 0xBD, 0xB5));
	static const FLinearColor TextMuted = FLinearColor::FromSRGBColor(FColor(0x9A, 0x96, 0x8F));
	static const FLinearColor TextDim   = FLinearColor::FromSRGBColor(FColor(0x77, 0x73, 0x6D));
	inline FLinearColor White(float A) { return FLinearColor(1.f, 1.f, 1.f, A); }
	inline FLinearColor Black(float R, float A) { return FLinearColor(R, R, R, A); }
}

namespace
{
	constexpr float StageW = 1280.f;
	constexpr float StageH = 720.f;
	constexpr float PulsePeriod = 2.4f;   // 비네트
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

	void SetButtonLook(UButton* Button, const FLinearColor& Fill, const FLinearColor& Outline, float OutlineWidth,
		const FLinearColor& DisabledFill, const FLinearColor& DisabledOutline)
	{
		const FLinearColor Hover = FMath::Lerp(Fill, FLinearColor::White, 0.10f);
		const FLinearColor Press = FMath::Lerp(Fill, FLinearColor::Black, 0.15f);
		FButtonStyle Style;
		Style.SetNormal(MakeBrush(Fill, Outline, OutlineWidth));
		Style.SetHovered(MakeBrush(Hover, Outline, OutlineWidth));
		Style.SetPressed(MakeBrush(Press, Outline, OutlineWidth));
		Style.SetDisabled(MakeBrush(DisabledFill, DisabledOutline, OutlineWidth));
		Style.SetNormalPadding(FMargin(0));
		Style.SetPressedPadding(FMargin(0));
		Button->SetStyle(Style);
	}

	FString FormatNumber(double V)
	{
		return FMath::IsNearlyEqual(V, FMath::RoundToDouble(V)) ? FString::Printf(TEXT("%lld"), (int64)FMath::RoundToDouble(V))
		                                                         : FString::Printf(TEXT("%.1f"), V);
	}

	FString MinSec(int32 Sec) { return FString::Printf(TEXT("%d:%02d"), Sec / 60, Sec % 60); }

	// 가장자리에서 안쪽으로 옅어지는 4방향 그라데이션 (비네트 / 가장자리 어둡게)
	void PaintEdges(FSlateWindowElementList& Out, int32 Layer, const FGeometry& G, const FLinearColor& Color, float Thickness)
	{
		// 그라데이션 API 대신 얇은 띠를 알파를 줄여가며 겹치지 않게 이어 붙여 부드럽게 보이게 한다.
		const FVector2f Size = G.GetLocalSize();
		const FSlateBrush* White = FCoreStyle::Get().GetBrush("GenericWhiteBox");
		const int32 Steps = FMath::Clamp(FMath::CeilToInt(Thickness / 2.f), 32, 160);   // 띠 하나가 2px 안팎이 되게
		const float Band = Thickness / Steps;

		for (int32 i = 0; i < Steps; ++i)
		{
			const float T = 1.f - (i + 0.5f) / Steps;         // 가장자리 1 → 안쪽 0
			const FLinearColor C(Color.R, Color.G, Color.B, Color.A * T);
			const float D = i * Band;

			auto Box = [&](const FVector2f& Offset, const FVector2f& BoxSize)
			{
				FSlateDrawElement::MakeBox(Out, Layer, G.ToPaintGeometry(BoxSize, FSlateLayoutTransform(Offset)), White, ESlateDrawEffect::None, C);
			};
			Box(FVector2f(0, D),                         FVector2f(Size.X, Band));                    // 위
			Box(FVector2f(0, Size.Y - D - Band),         FVector2f(Size.X, Band));                    // 아래
			Box(FVector2f(D, D + Band),                  FVector2f(Band, Size.Y - 2.f * (D + Band))); // 왼쪽 (위·아래 띠와 겹치지 않게)
			Box(FVector2f(Size.X - D - Band, D + Band),  FVector2f(Band, Size.Y - 2.f * (D + Band))); // 오른쪽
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

FSlateFontInfo UDeathScreenWidget::MakeFont(int32 Size, bool bNumber, bool bBold, float TrackingPx) const
{
	UFont* Custom = bNumber ? NumberFont.Get() : KoreanFont.Get();
	if (!Custom && bNumber)
	{
		Size = FMath::Max(1, FMath::RoundToInt(Size * 0.88f));   // 기본 폰트는 Barlow Condensed보다 크고 넓어서 보정
	}
	FSlateFontInfo Info = Custom ? FSlateFontInfo(Custom, Size)
	                             : FCoreStyle::GetDefaultFontStyle(bBold ? "Bold" : "Regular", Size);
	if (TrackingPx != 0.f)
	{
		Info.LetterSpacing = FMath::RoundToInt(TrackingPx / Size * 1000.f);
	}
	return Info;
}

UTextBlock* UDeathScreenWidget::MakeText(const FString& Text, int32 Size, const FLinearColor& Color, bool bNumber, bool bBold, float TrackingPx)
{
	UTextBlock* T = WidgetTree->ConstructWidget<UTextBlock>();
	T->SetText(FText::FromString(Text));
	T->SetFont(MakeFont(Size, bNumber, bBold, TrackingPx));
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

UButton* UDeathScreenWidget::MakeButton(const FLinearColor& Fill, const FLinearColor& Outline, float OutlineWidth)
{
	UButton* Btn = WidgetTree->ConstructWidget<UButton>();
	SetButtonLook(Btn, Fill, Outline, OutlineWidth, Fill, Outline);
	return Btn;
}

UWidget* UDeathScreenWidget::MakeStatCell(int32 Index, UTextBlock*& OutLabel, UTextBlock*& OutValue, UTextBlock*& OutSub)
{
	using namespace DeathScreenColor;

	// CSS .stat : flex 1, align-items center, gap 12, padding 0 16, border-left 1px
	UHorizontalBox* Cell = WidgetTree->ConstructWidget<UHorizontalBox>();

	USizeBox* Divider = WidgetTree->ConstructWidget<USizeBox>();
	Divider->SetWidthOverride(1.f);
	Divider->SetContent(MakeBox(White(0.10f)));
	Cell->AddChildToHorizontalBox(Divider)->SetVerticalAlignment(VAlign_Fill);

	// 선 아이콘 24 (MUTED, 선 1.6)
	UDeathShapeWidget* Icon = WidgetTree->ConstructWidget<UDeathShapeWidget>();
	Icon->SetIcon(Index, TextMuted, 1.6f, 24.f);
	UHorizontalBoxSlot* IconSlot = Cell->AddChildToHorizontalBox(Icon);
	IconSlot->SetVerticalAlignment(VAlign_Center);
	IconSlot->SetPadding(FMargin(16, 0, 12, 0));

	UVerticalBox* Col = WidgetTree->ConstructWidget<UVerticalBox>();
	OutLabel = MakeText(TEXT(""), 12, TextMuted);
	OutValue = MakeText(TEXT(""), 32, Text, true);
	OutSub   = MakeText(TEXT(""), 11, TextDim);
	Col->AddChildToVerticalBox(OutLabel);

	// 값: CSS line-height 1.05 → 34px 칸에 고정
	USizeBox* ValueBox = WidgetTree->ConstructWidget<USizeBox>();
	ValueBox->SetHeightOverride(40.f);
	UBorder* ValueHolder = MakeBox(FLinearColor::Transparent);
	ValueHolder->SetVerticalAlignment(VAlign_Center);
	ValueHolder->SetContent(OutValue);
	ValueBox->SetContent(ValueHolder);
	Col->AddChildToVerticalBox(ValueBox);
	Col->AddChildToVerticalBox(OutSub);

	UHorizontalBoxSlot* ColSlot = Cell->AddChildToHorizontalBox(Col);
	ColSlot->SetVerticalAlignment(VAlign_Center);
	ColSlot->SetPadding(FMargin(0, 0, 8, 0));
	ColSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	return Cell;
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

	// 1280×720 기준 좌표계: ScaleBox가 해상도에 맞춰 비율을 유지한다.
	UScaleBox* Scale = WidgetTree->ConstructWidget<UScaleBox>();
	Scale->SetStretch(EStretch::ScaleToFit);

	// 루트: [배경 어둡게 + 비네트 (화면 전체)] 아래, [1280×720 UI] 위
	UOverlay* Root = WidgetTree->ConstructWidget<UOverlay>();
	WidgetTree->RootWidget = Root;
	Backdrop = WidgetTree->ConstructWidget<UDeathBackdropWidget>();
	Backdrop->SetVisibility(ESlateVisibility::HitTestInvisible);
	UOverlaySlot* BackdropSlot = Root->AddChildToOverlay(Backdrop);
	BackdropSlot->SetHorizontalAlignment(HAlign_Fill);
	BackdropSlot->SetVerticalAlignment(VAlign_Fill);
	UOverlaySlot* ScaleSlot = Root->AddChildToOverlay(Scale);
	ScaleSlot->SetHorizontalAlignment(HAlign_Fill);
	ScaleSlot->SetVerticalAlignment(VAlign_Fill);

	USizeBox* StageSize = WidgetTree->ConstructWidget<USizeBox>();
	StageSize->SetWidthOverride(StageW);
	StageSize->SetHeightOverride(StageH);
	Scale->AddChild(StageSize);

	Stage = WidgetTree->ConstructWidget<UCanvasPanel>();
	StageSize->AddChild(Stage);

	// 4. 상단 선
	{
		UBorder* Line = MakeBox(DeathRed);
		UCanvasPanelSlot* S = Stage->AddChildToCanvas(Line);
		S->SetPosition(FVector2D(0, 0));
		S->SetSize(FVector2D(StageW, 3));
	}

	// 4.2 중앙 스택
	{
		CenterStack = WidgetTree->ConstructWidget<UVerticalBox>();
		auto AddCentered = [this](UWidget* W, float TopPad) -> UVerticalBoxSlot*
		{
			UVerticalBoxSlot* S = CenterStack->AddChildToVerticalBox(W);
			S->SetHorizontalAlignment(HAlign_Center);
			S->SetPadding(FMargin(0, TopPad, 0, 0));
			return S;
		};

		AddCentered(MakeText(TEXT("ELIMINATED"), 15, DeathRed, true, true, 6.f), 0.f);
		AddCentered(MakeText(TEXT("처치당했습니다"), 40, Text, false, true, -0.5f), 4.f);

		UHorizontalBox* Kill = WidgetTree->ConstructWidget<UHorizontalBox>();
		Text_KillerName = MakeText(TEXT(""), 14, Text, false, true);
		Text_KillRest = MakeText(TEXT(""), 14, TextSub);
		Kill->AddChildToHorizontalBox(Text_KillerName);
		Kill->AddChildToHorizontalBox(Text_KillRest);
		AddCentered(Kill, 6.f);

		// 4.3 리스폰 카운트다운 (링은 NativePaint에서 그린다)
		TimerBox = WidgetTree->ConstructWidget<USizeBox>();
		TimerBox->SetWidthOverride(248.f);
		TimerBox->SetHeightOverride(248.f);
		UVerticalBox* TimerCol = WidgetTree->ConstructWidget<UVerticalBox>();
		Text_Count = MakeText(TEXT(""), 104, Text, true);
		Text_CountSub = MakeText(TEXT(""), 15, TextMuted);
		// CSS의 line-height:1 처럼 숫자 칸 높이를 글자 크기에 고정한다 (UMG 기본 줄 높이는 더 커서 아래 문구가 멀어짐)
		CountBox = WidgetTree->ConstructWidget<USizeBox>();
		CountBox->SetHeightOverride(104.f);
		UBorder* CountHolder = MakeBox(FLinearColor::Transparent);
		CountHolder->SetHorizontalAlignment(HAlign_Center);
		CountHolder->SetVerticalAlignment(VAlign_Center);
		CountHolder->SetContent(Text_Count);
		CountBox->SetContent(CountHolder);
		TimerCol->AddChildToVerticalBox(CountBox)->SetHorizontalAlignment(HAlign_Center);
		CountSubSlot = TimerCol->AddChildToVerticalBox(Text_CountSub);
		CountSubSlot->SetHorizontalAlignment(HAlign_Center);
		CountSubSlot->SetPadding(FMargin(0, 4, 0, 0));
		UBorder* TimerHolder = WidgetTree->ConstructWidget<UBorder>();
		TimerHolder->SetBrush(FSlateBrush());
		TimerHolder->SetBrushColor(FLinearColor::Transparent);
		TimerHolder->SetHorizontalAlignment(HAlign_Center);
		TimerHolder->SetVerticalAlignment(VAlign_Center);
		TimerHolder->SetPadding(FMargin(0));
		TimerHolder->SetContent(TimerCol);
		Ring = WidgetTree->ConstructWidget<UDeathRingWidget>();
		Ring->SetVisibility(ESlateVisibility::HitTestInvisible);
		UOverlay* TimerOverlay = WidgetTree->ConstructWidget<UOverlay>();
		UOverlaySlot* RingSlot = TimerOverlay->AddChildToOverlay(Ring);
		RingSlot->SetHorizontalAlignment(HAlign_Fill); RingSlot->SetVerticalAlignment(VAlign_Fill);
		UOverlaySlot* HolderSlot = TimerOverlay->AddChildToOverlay(TimerHolder);
		HolderSlot->SetHorizontalAlignment(HAlign_Fill); HolderSlot->SetVerticalAlignment(VAlign_Fill);
		TimerBox->SetContent(TimerOverlay);
		AddCentered(TimerBox, 22.f);

		// 4.2 버튼 줄
		UHorizontalBox* Buttons = WidgetTree->ConstructWidget<UHorizontalBox>();

		Btn_ExitLobby = MakeButton(Black(0.08f, 0.6f), White(0.3f), 1.f);
		{
			UHorizontalBox* In = WidgetTree->ConstructWidget<UHorizontalBox>();
			UBorder* Key = MakeBox(FLinearColor::Transparent, White(0.35f), 1.f);
			Key->SetPadding(FMargin(6, 1));
			Key->SetContent(MakeText(TEXT("ESC"), 12, TextSub, true, true));
			In->AddChildToHorizontalBox(Key)->SetVerticalAlignment(VAlign_Center);
			UHorizontalBoxSlot* L = In->AddChildToHorizontalBox(MakeText(TEXT("로비로 나가기"), 17, Text, false, true));
			L->SetPadding(FMargin(10, 0, 0, 0)); L->SetVerticalAlignment(VAlign_Center);
			Btn_ExitLobby->SetContent(In);
			if (UButtonSlot* BS = Cast<UButtonSlot>(In->Slot)) { BS->SetHorizontalAlignment(HAlign_Center); BS->SetVerticalAlignment(VAlign_Center); }
		}
		USizeBox* ExitSize = WidgetTree->ConstructWidget<USizeBox>();
		ExitSize->SetWidthOverride(240.f); ExitSize->SetHeightOverride(60.f);
		ExitSize->SetContent(Btn_ExitLobby);
		Buttons->AddChildToHorizontalBox(ExitSize);

		// 리스폰 버튼: 빛(Glow)은 버튼 뒤에서 스케일만 키워 바깥으로 퍼지게 한다 (레이아웃은 안 밀림)
		Btn_Respawn = WidgetTree->ConstructWidget<UButton>();
		{
			UHorizontalBox* In = WidgetTree->ConstructWidget<UHorizontalBox>();
			RespawnKeycap = MakeBox(FLinearColor::Transparent, White(0.2f), 1.f);
			RespawnKeycap->SetPadding(FMargin(6, 1));
			Text_RespawnKey = MakeText(TEXT("SPACE"), 12, TextDim, true, true);
			RespawnKeycap->SetContent(Text_RespawnKey);
			In->AddChildToHorizontalBox(RespawnKeycap)->SetVerticalAlignment(VAlign_Center);
			Text_RespawnLabel = MakeText(TEXT("리스폰"), 17, TextDim, false, true);
			UHorizontalBoxSlot* L = In->AddChildToHorizontalBox(Text_RespawnLabel);
			L->SetPadding(FMargin(10, 0, 0, 0)); L->SetVerticalAlignment(VAlign_Center);
			Btn_Respawn->SetContent(In);
			if (UButtonSlot* BS = Cast<UButtonSlot>(In->Slot)) { BS->SetHorizontalAlignment(HAlign_Center); BS->SetVerticalAlignment(VAlign_Center); }
		}
		RespawnGlow = MakeBox(FLinearColor::Transparent, Accent, 2.f);
		RespawnGlow->SetVisibility(ESlateVisibility::Collapsed);
		RespawnGlow->SetRenderTransformPivot(FVector2D(0.5f, 0.5f));

		UOverlay* RespawnOverlay = WidgetTree->ConstructWidget<UOverlay>();
		UOverlaySlot* GlowSlot = RespawnOverlay->AddChildToOverlay(RespawnGlow);
		GlowSlot->SetHorizontalAlignment(HAlign_Fill); GlowSlot->SetVerticalAlignment(VAlign_Fill);
		UOverlaySlot* BtnSlot = RespawnOverlay->AddChildToOverlay(Btn_Respawn);   // 버튼이 240×60 전체를 채우도록
		BtnSlot->SetHorizontalAlignment(HAlign_Fill); BtnSlot->SetVerticalAlignment(VAlign_Fill);
		USizeBox* RespawnSize = WidgetTree->ConstructWidget<USizeBox>();
		RespawnSize->SetWidthOverride(240.f); RespawnSize->SetHeightOverride(60.f);
		RespawnSize->SetContent(RespawnOverlay);
		Buttons->AddChildToHorizontalBox(RespawnSize)->SetPadding(FMargin(12, 0, 0, 0));

		AddCentered(Buttons, 24.f);

		Text_Hint = MakeText(TEXT(""), 13, TextMuted);
		AddCentered(Text_Hint, 14.f);

		UCanvasPanelSlot* S = Stage->AddChildToCanvas(CenterStack);
		S->SetAutoSize(true);
		S->SetAnchors(FAnchors(0.5f, 0.f));
		S->SetAlignment(FVector2D(0.5f, 0.f));
		S->SetPosition(FVector2D(0, 66));
		CenterStack->SetRenderTransformPivot(FVector2D(0.5f, 0.5f));
	}

	// 4.4 하단 생존 기록 띠
	{
		UOverlay* Strip = WidgetTree->ConstructWidget<UOverlay>();

		// 배경: 아래 0.94 → 위 0.78 세로 그라데이션
		UDeathShapeWidget* StripBg = WidgetTree->ConstructWidget<UDeathShapeWidget>();
		StripBg->SetGradient(false, FLinearColor(8.f / 255.f, 8.f / 255.f, 8.f / 255.f, 0.78f), FLinearColor(8.f / 255.f, 8.f / 255.f, 8.f / 255.f, 0.94f));
		StripBg->SetVisibility(ESlateVisibility::HitTestInvisible);
		{
			UOverlaySlot* BS = Strip->AddChildToOverlay(StripBg);
			BS->SetHorizontalAlignment(HAlign_Fill); BS->SetVerticalAlignment(VAlign_Fill);
			USizeBox* TopLine = WidgetTree->ConstructWidget<USizeBox>();
			TopLine->SetHeightOverride(1.f);
			TopLine->SetContent(MakeBox(White(0.12f)));
			UOverlaySlot* TS = Strip->AddChildToOverlay(TopLine);
			TS->SetVerticalAlignment(VAlign_Top);
			TS->SetHorizontalAlignment(HAlign_Fill);
		}

		UHorizontalBox* Row = WidgetTree->ConstructWidget<UHorizontalBox>();

		// 제목 칸 (폭 160, 세로 가운데, 간격 4)
		{
			UVerticalBox* Col = WidgetTree->ConstructWidget<UVerticalBox>();
			Col->AddChildToVerticalBox(MakeText(TEXT("LIFE SUMMARY"), 12, Accent, true, true, 3.f));
			Col->AddChildToVerticalBox(MakeText(TEXT("이번 생존 기록"), 16, Text, false, true))->SetPadding(FMargin(0, 4, 0, 0));
			USizeBox* Size = WidgetTree->ConstructWidget<USizeBox>();
			Size->SetWidthOverride(160.f);
			Size->SetContent(Col);
			Row->AddChildToHorizontalBox(Size)->SetVerticalAlignment(VAlign_Center);
		}

		// 기록 칸 4개 (남은 폭을 균등 분할, 띠 높이 전체)
		for (int32 i = 0; i < 4; ++i)
		{
			UTextBlock* L = nullptr; UTextBlock* V = nullptr; UTextBlock* Sub = nullptr;
			UHorizontalBoxSlot* S = Row->AddChildToHorizontalBox(MakeStatCell(i, L, V, Sub));
			Text_StatLabel[i] = L; Text_StatValue[i] = V; Text_StatSub[i] = Sub;
			S->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
			S->SetVerticalAlignment(VAlign_Fill);
		}

		// 크레딧 칸: 폭 280, margin-left 4, 왼쪽 2px ACCENT, 가로 그라데이션 14% → 2%, 왼쪽 패딩 24
		{
			UHorizontalBox* Cell = WidgetTree->ConstructWidget<UHorizontalBox>();
			USizeBox* Bar = WidgetTree->ConstructWidget<USizeBox>();
			Bar->SetWidthOverride(2.f);
			Bar->SetContent(MakeBox(Accent));
			Cell->AddChildToHorizontalBox(Bar)->SetVerticalAlignment(VAlign_Fill);

			UVerticalBox* Col = WidgetTree->ConstructWidget<UVerticalBox>();

			// 위 줄: 획득 크레딧 ........ 보유 5.4K  (오른쪽 padding 4)
			UHorizontalBox* Top = WidgetTree->ConstructWidget<UHorizontalBox>();
			Top->AddChildToHorizontalBox(MakeText(TEXT("획득 크레딧"), 12, Accent, false, true))->SetVerticalAlignment(VAlign_Center);
			Top->AddChildToHorizontalBox(WidgetTree->ConstructWidget<USpacer>())->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
			Top->AddChildToHorizontalBox(MakeText(TEXT("보유 "), 12, TextMuted))->SetVerticalAlignment(VAlign_Center);
			Text_CreditTotal = MakeText(TEXT(""), 14, TextSub, true);
			Top->AddChildToHorizontalBox(Text_CreditTotal)->SetVerticalAlignment(VAlign_Center);
			Col->AddChildToVerticalBox(Top)->SetPadding(FMargin(0, 0, 4, 0));

			// 가운데: 육각형 아이콘 26 + +180
			UHorizontalBox* Mid = WidgetTree->ConstructWidget<UHorizontalBox>();
			UDeathShapeWidget* CoinIcon = WidgetTree->ConstructWidget<UDeathShapeWidget>();
			CoinIcon->SetIcon(4, Accent, 1.8f, 26.f);
			UHorizontalBoxSlot* IS = Mid->AddChildToHorizontalBox(CoinIcon);
			IS->SetVerticalAlignment(VAlign_Center); IS->SetPadding(FMargin(0, 0, 10, 0));
			Text_CreditGain = MakeText(TEXT(""), 40, Accent, true, true);
			USizeBox* GainBox = WidgetTree->ConstructWidget<USizeBox>();   // line-height 1 → 40px
			GainBox->SetHeightOverride(46.f);
			UBorder* GainHolder = MakeBox(FLinearColor::Transparent);
			GainHolder->SetVerticalAlignment(VAlign_Center);
			GainHolder->SetContent(Text_CreditGain);
			GainBox->SetContent(GainHolder);
			Mid->AddChildToHorizontalBox(GainBox)->SetVerticalAlignment(VAlign_Center);
			Col->AddChildToVerticalBox(Mid)->SetPadding(FMargin(0, 6, 0, 0));

			Text_CreditBreakdown = MakeText(TEXT(""), 11, TextMuted);
			Col->AddChildToVerticalBox(Text_CreditBreakdown)->SetPadding(FMargin(0, 6, 0, 0));

			UOverlay* Body = WidgetTree->ConstructWidget<UOverlay>();
			UDeathShapeWidget* Tint = WidgetTree->ConstructWidget<UDeathShapeWidget>();
			Tint->SetGradient(true, FLinearColor(Accent.R, Accent.G, Accent.B, 0.14f), FLinearColor(Accent.R, Accent.G, Accent.B, 0.02f));
			Tint->SetVisibility(ESlateVisibility::HitTestInvisible);
			UOverlaySlot* TintSlot = Body->AddChildToOverlay(Tint);
			TintSlot->SetHorizontalAlignment(HAlign_Fill); TintSlot->SetVerticalAlignment(VAlign_Fill);
			UOverlaySlot* ColSlot = Body->AddChildToOverlay(Col);
			ColSlot->SetHorizontalAlignment(HAlign_Fill); ColSlot->SetVerticalAlignment(VAlign_Center);
			ColSlot->SetPadding(FMargin(24, 0, 0, 0));
			Cell->AddChildToHorizontalBox(Body)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));

			USizeBox* Size = WidgetTree->ConstructWidget<USizeBox>();
			Size->SetWidthOverride(280.f);
			Size->SetContent(Cell);
			UHorizontalBoxSlot* CS = Row->AddChildToHorizontalBox(Size);
			CS->SetVerticalAlignment(VAlign_Fill);
			CS->SetPadding(FMargin(4, 0, 0, 0));
		}

		UBorder* Pad = MakeBox(FLinearColor::Transparent);
		Pad->SetPadding(FMargin(56, 0));
		Pad->SetContent(Row);
		UOverlaySlot* PadSlot = Strip->AddChildToOverlay(Pad);   // 기본 정렬이 Left라 띠 전체 폭을 못 채우던 문제
		PadSlot->SetHorizontalAlignment(HAlign_Fill);
		PadSlot->SetVerticalAlignment(VAlign_Fill);

		SummaryStrip = Strip;
		UCanvasPanelSlot* S = Stage->AddChildToCanvas(Strip);
		S->SetAnchors(FAnchors(0.f, 1.f, 1.f, 1.f));
		S->SetOffsets(FMargin(0, -108, 0, 108));
		S->SetAlignment(FVector2D(0.f, 0.f));
	}

	// 4.5 로비로 나가기 확인 창
	{
		ConfirmOverlay = MakeBox(Black(0.02f, 0.7f));
		ConfirmOverlay->SetHorizontalAlignment(HAlign_Center);
		ConfirmOverlay->SetVerticalAlignment(VAlign_Center);

		UVerticalBox* Win = WidgetTree->ConstructWidget<UVerticalBox>();
		USizeBox* AccentBar = WidgetTree->ConstructWidget<USizeBox>();
		AccentBar->SetHeightOverride(3.f);
		AccentBar->SetContent(MakeBox(Accent));
		Win->AddChildToVerticalBox(AccentBar);

		UBorder* Body = MakeBox(Black(0.06f, 0.97f), White(0.18f), 1.f);
		Body->SetPadding(FMargin(28, 26, 28, 24));
		UVerticalBox* Col = WidgetTree->ConstructWidget<UVerticalBox>();
		Col->AddChildToVerticalBox(MakeText(TEXT("로비로 나가시겠습니까?"), 20, Text, false, true));
		Text_ConfirmBody = MakeText(TEXT(""), 13, TextSub);
		Text_ConfirmBody->SetAutoWrapText(true);
		Text_ConfirmBody->SetLineHeightPercentage(1.6f);
		Col->AddChildToVerticalBox(Text_ConfirmBody)->SetPadding(FMargin(0, 10, 0, 0));

		UHorizontalBox* Btns = WidgetTree->ConstructWidget<UHorizontalBox>();
		Btn_Cancel = MakeButton(Black(0.08f, 0.6f), White(0.3f), 1.f);
		{
			UTextBlock* L = MakeText(TEXT("취소"), 14, Text, false, true);
			Btn_Cancel->SetContent(L);
			if (UButtonSlot* BS = Cast<UButtonSlot>(L->Slot)) { BS->SetHorizontalAlignment(HAlign_Center); BS->SetVerticalAlignment(VAlign_Center); }
		}
		Btn_Exit = MakeButton(Accent, FLinearColor::Transparent, 0.f);
		{
			UTextBlock* L = MakeText(TEXT("나가기"), 14, AccentText, false, true);
			Btn_Exit->SetContent(L);
			if (UButtonSlot* BS = Cast<UButtonSlot>(L->Slot)) { BS->SetHorizontalAlignment(HAlign_Center); BS->SetVerticalAlignment(VAlign_Center); }
		}
		USizeBox* CancelSize = WidgetTree->ConstructWidget<USizeBox>();
		CancelSize->SetHeightOverride(46.f); CancelSize->SetContent(Btn_Cancel);
		USizeBox* ExitSize = WidgetTree->ConstructWidget<USizeBox>();
		ExitSize->SetHeightOverride(46.f); ExitSize->SetContent(Btn_Exit);
		UHorizontalBoxSlot* CS = Btns->AddChildToHorizontalBox(CancelSize);
		CS->SetSize(FSlateChildSize(ESlateSizeRule::Fill)); CS->SetPadding(FMargin(0, 0, 5, 0));
		UHorizontalBoxSlot* ES = Btns->AddChildToHorizontalBox(ExitSize);
		ES->SetSize(FSlateChildSize(ESlateSizeRule::Fill)); ES->SetPadding(FMargin(5, 0, 0, 0));
		Col->AddChildToVerticalBox(Btns)->SetPadding(FMargin(0, 22, 0, 0));

		Body->SetContent(Col);
		Win->AddChildToVerticalBox(Body);

		USizeBox* WinSize = WidgetTree->ConstructWidget<USizeBox>();
		WinSize->SetWidthOverride(420.f);
		WinSize->SetContent(Win);
		ConfirmOverlay->SetContent(WinSize);
		ConfirmOverlay->SetVisibility(ESlateVisibility::Collapsed);

		UCanvasPanelSlot* S = Stage->AddChildToCanvas(ConfirmOverlay);
		S->SetAnchors(FAnchors(0.f, 0.f, 1.f, 1.f));
		S->SetOffsets(FMargin(0));
	}

	// 4.6 알림
	{
		Toast = MakeBox(Black(0.055f, 0.92f), White(0.18f), 1.f);
		UHorizontalBox* In = WidgetTree->ConstructWidget<UHorizontalBox>();
		USizeBox* AccentBar = WidgetTree->ConstructWidget<USizeBox>();
		AccentBar->SetWidthOverride(3.f);
		AccentBar->SetContent(MakeBox(Accent));
		In->AddChildToHorizontalBox(AccentBar)->SetVerticalAlignment(VAlign_Fill);
		Text_Toast = MakeText(TEXT(""), 13, Text);
		UHorizontalBoxSlot* TS = In->AddChildToHorizontalBox(Text_Toast);
		TS->SetPadding(FMargin(15, 10, 18, 10));
		TS->SetVerticalAlignment(VAlign_Center);
		Toast->SetContent(In);
		Toast->SetVisibility(ESlateVisibility::Collapsed);

		UCanvasPanelSlot* S = Stage->AddChildToCanvas(Toast);
		S->SetAutoSize(true);
		S->SetAnchors(FAnchors(0.5f, 1.f));
		S->SetAlignment(FVector2D(0.5f, 1.f));
		S->SetPosition(FVector2D(0, -114));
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


	// 처치자 없음(자멸/자진 이탈)이면 이름 칸을 비우고 문구만 보여준다. 비어 있는 항목(무기, 부위, 거리)은 생략한다.
	Text_KillerName->SetText(Data.KillerName);
	if (Data.KillerName.IsEmpty())
	{
		Text_KillRest->SetText(FText::FromString(TEXT("스스로 쓰러졌습니다")));
	}
	else
	{
		FString Rest = Data.WeaponName.IsEmpty() ? TEXT(" 님에게") : FString::Printf(TEXT(" 님의 %s"), *Data.WeaponName.ToString());
		if (!Data.HitPart.IsEmpty()) { Rest += TEXT(" · ") + Data.HitPart.ToString(); }
		if (Data.DistanceM > 0) { Rest += FString::Printf(TEXT(" · %dm"), Data.DistanceM); }
		Text_KillRest->SetText(FText::FromString(Rest));
	}

	const TCHAR* Labels[4] = { TEXT("처치"), TEXT("연속 처치"), TEXT("생존 시간"), TEXT("가한 피해") };
	const FString Values[4] = { FormatCompact(Data.Kills), FormatCompact(Data.Streak), MinSec(Data.AliveSec), FormatCompact(Data.Damage) };
	const FString Subs[4] = {
		FString::Printf(TEXT("헤드샷 %d"), Data.Headshots),
		FString::Printf(TEXT("최고 %d"), Data.BestStreak),
		FString::Printf(TEXT("평균 %s"), *MinSec(Data.AvgAliveSec)),
		FString::Printf(TEXT("명중률 %d%%"), Data.AccuracyPct) };
	for (int32 i = 0; i < 4; ++i)
	{
		Text_StatLabel[i]->SetText(FText::FromString(Labels[i]));
		Text_StatValue[i]->SetText(FText::FromString(Values[i]));
		Text_StatSub[i]->SetText(FText::FromString(Subs[i]));
	}

	const FString Gain = TEXT("+") + FormatCompact(Data.CreditGain);
	Text_CreditGain->SetText(FText::FromString(Gain));
	Text_CreditTotal->SetText(FText::FromString(FormatCompact(Data.CreditTotal)));
	Text_CreditBreakdown->SetText(FText::FromString(Data.CreditPerKill > 0
		? FString::Printf(TEXT("처치 %d × %d · 연속 처치 보너스 +%d"), Data.Kills, Data.CreditPerKill, Data.StreakBonus)
		: FString::Printf(TEXT("처치 %d회 · 연속 처치 보너스 포함"), Data.Kills)));
	Text_ConfirmBody->SetText(FText::FromString(FString::Printf(
		TEXT("이번 전투에서 얻은 크레딧(%s)은 그대로 지급되며, 현재 연속 처치 기록은 초기화됩니다."), *Gain)));
}

void UDeathScreenWidget::SetState(EDeathScreenState NewState)
{
	using namespace DeathScreenColor;
	State = NewState;
	ReadyFillTime = 0.f;
	if (!Text_Count) { return; }

	const bool bReady = State != EDeathScreenState::Waiting;
	CountBox->SetHeightOverride(bReady ? 60.f : 104.f);
	CountSubSlot->SetPadding(FMargin(0, bReady ? 8.f : 16.f, 0, 0));
	Btn_Respawn->SetIsEnabled(State == EDeathScreenState::Ready);
	RespawnGlow->SetVisibility(ESlateVisibility::Collapsed);   // READY 버튼 확산 애니메이션은 사용하지 않는다

	if (bReady)
	{
		Text_Count->SetFont(MakeFont(42, true, false, 4.f));
		Text_Count->SetText(FText::FromString(TEXT("READY")));
		Text_Count->SetColorAndOpacity(FSlateColor(Accent));
	}
	else
	{
		Text_Count->SetFont(MakeFont(104, true, false, 0.f));
		Text_Count->SetColorAndOpacity(FSlateColor(Text));
	}
	Text_CountSub->SetText(FText::FromString(State == EDeathScreenState::Spawning ? TEXT("투입 중") : bReady ? TEXT("리스폰 가능") : TEXT("초 후 활성화")));
	Text_CountSub->SetColorAndOpacity(FSlateColor(State == EDeathScreenState::Spawning ? Text : TextMuted));

	Text_Hint->SetText(FText::FromString(
		State == EDeathScreenState::Spawning ? TEXT("아레나에 다시 투입되는 중입니다")
		: bReady ? TEXT("리스폰 버튼을 누르면 바로 투입됩니다 · 리스폰 지점은 적과 먼 곳에서 무작위로 정해집니다")
		         : TEXT("시간이 지나면 리스폰 버튼이 활성화됩니다 · 대기 중에도 로비로 나갈 수 있습니다")));

	ApplyButtonLook();
	RefreshCountdown();
}

void UDeathScreenWidget::ApplyButtonLook()
{
	using namespace DeathScreenColor;
	switch (State)
	{
	case EDeathScreenState::Waiting:
	{
		const FLinearColor Fill(0.16f, 0.16f, 0.16f, 0.7f);
		SetButtonLook(Btn_Respawn, Fill, White(0.14f), 1.f, Fill, White(0.14f));
		Text_RespawnLabel->SetColorAndOpacity(FSlateColor(TextDim));
		Text_RespawnKey->SetColorAndOpacity(FSlateColor(TextDim));
		RespawnKeycap->SetBrush(MakeBrush(FLinearColor::Transparent, White(0.2f), 1.f));
		break;
	}
	case EDeathScreenState::Ready:
		SetButtonLook(Btn_Respawn, Accent, FLinearColor::Transparent, 0.f, Accent, FLinearColor::Transparent);
		Text_RespawnLabel->SetColorAndOpacity(FSlateColor(AccentText));
		Text_RespawnKey->SetColorAndOpacity(FSlateColor(AccentText));
		RespawnKeycap->SetBrush(MakeBrush(FLinearColor::Transparent, FLinearColor(AccentText.R, AccentText.G, AccentText.B, 0.5f), 1.f));
		break;
	case EDeathScreenState::Spawning:
	{
		const FLinearColor Dim(Accent.R, Accent.G, Accent.B, 0.75f);
		SetButtonLook(Btn_Respawn, Dim, FLinearColor::Transparent, 0.f, Dim, FLinearColor::Transparent);
		Text_RespawnLabel->SetColorAndOpacity(FSlateColor(AccentText));
		Text_RespawnKey->SetColorAndOpacity(FSlateColor(AccentText));
		break;
	}
	}
}

void UDeathScreenWidget::RefreshCountdown()
{
	if (!Text_Count) { return; }
	if (State == EDeathScreenState::Waiting)
	{
		const int32 Secs = FMath::CeilToInt(Remaining);
		Text_Count->SetText(FText::AsNumber(Secs));
		Text_RespawnLabel->SetText(FText::FromString(FString::Printf(TEXT("리스폰 (%d)"), Secs)));
	}
	else
	{
		Text_RespawnLabel->SetText(FText::FromString(State == EDeathScreenState::Spawning ? TEXT("투입 중…") : TEXT("리스폰")));
	}
}

// ── 동작 ─────────────────────────────────────────────────────

void UDeathScreenWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	AnimTime += InDeltaTime;

	// 카운트다운은 대기 상태에서만 흐른다 (리스폰을 눌러도 다시 시작하지 않음)
	if (State == EDeathScreenState::Waiting)
	{
		Remaining = FMath::Max(0.f, Remaining - InDeltaTime);
		if (Remaining <= 0.f) { SetState(EDeathScreenState::Ready); }
		else { RefreshCountdown(); }
	}

	// 등장 연출: 중앙 묶음 0.5초, 하단 띠는 0.2초 늦게. 아래 10px에서 올라오며 나타남.
	auto Reveal = [this](UWidget* W, float Delay)
	{
		if (!W) { return; }
		const float A = bReduceMotion ? 1.f : FMath::Clamp((AnimTime - Delay) / 0.5f, 0.f, 1.f);
		const float Ease = 1.f - FMath::Cube(1.f - A);
		W->SetRenderOpacity(A);
		W->SetRenderTranslation(FVector2D(0.f, 10.f * (1.f - Ease)));
	};
	Reveal(CenterStack, 0.f);
	Reveal(SummaryStrip, 0.2f);

	// 직접 그리는 레이어 갱신: 비네트 맥동(0.55 ↔ 0.9, 2.4초), 카운트다운 링
	if (Backdrop)
	{
		Backdrop->SetPulse(bReduceMotion ? 0.725f
			: FMath::Lerp(0.55f, 0.9f, 0.5f - 0.5f * FMath::Cos(2.f * PI * AnimTime / PulsePeriod)));
	}
	if (Ring)
	{
		const bool bWaiting = State == EDeathScreenState::Waiting;
		float Frac = 1.f;
		if (bWaiting)
		{
			Frac = Total > 0.f ? FMath::Clamp(Remaining / Total, 0.f, 1.f) : 0.f;
		}
		else if (State == EDeathScreenState::Ready && !bReduceMotion)
		{
			// 카운트다운이 끝나면 링이 0에서 다시 가득 찰 때까지 채워진다(0.5초, ease-out).
			ReadyFillTime += InDeltaTime;
			const float T = FMath::Clamp(ReadyFillTime / 0.5f, 0.f, 1.f);
			Frac = 1.f - FMath::Square(1.f - T);
		}
		Ring->SetRing(Frac, bWaiting ? DeathScreenColor::DeathRed : DeathScreenColor::Accent);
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
// 배경 어둡게 · 비네트와 카운트다운 링은 별도 위젯으로 만들어 UI 아래(첫 자식)에 둔다.
// (UUserWidget::NativePaint는 자식 위젯보다 위에 그려지므로 쓰지 않는다.)

int32 SDeathBackdrop::OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
	FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	const FVector2f Size = AllottedGeometry.GetLocalSize();
	const float S = FMath::Min(Size.X / StageW, Size.Y / StageH);
	const FSlateBrush* WhiteBrush = FCoreStyle::Get().GetBrush("GenericWhiteBox");

	// 2. 어둡게: 전체 평면 + 가장자리로 갈수록 더 어둡게 (중앙 0.35 → 가장자리 0.92 근사)
	FSlateDrawElement::MakeBox(OutDrawElements, LayerId, AllottedGeometry.ToPaintGeometry(), WhiteBrush,
		ESlateDrawEffect::None, FLinearColor(0.04f, 0.04f, 0.04f, 0.40f));
	PaintEdges(OutDrawElements, LayerId + 1, AllottedGeometry, FLinearColor(0.04f, 0.04f, 0.04f, 0.75f), 600.f * S);

	// 3. 비네트: 투명도 0.55 ↔ 0.9 (Pulse), 안쪽 그림자 180px
	PaintEdges(OutDrawElements, LayerId + 2, AllottedGeometry,
		FLinearColor(170.f / 255.f, 36.f / 255.f, 24.f / 255.f, 0.55f * Pulse), 180.f * S);
	return LayerId + 3;
}

int32 SDeathRing::OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
	FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	constexpr float Radius = 114.f;
	const FVector2f Center = AllottedGeometry.GetLocalSize() * 0.5f;

	// 바탕 원
	FSlateRoundedBoxBrush Disc(FLinearColor::White, Radius);   // 색은 InTint로 준다
	FSlateDrawElement::MakeBox(OutDrawElements, LayerId,
		AllottedGeometry.ToPaintGeometry(FVector2f(Radius * 2.f, Radius * 2.f), FSlateLayoutTransform(Center - FVector2f(Radius, Radius))),
		&Disc, ESlateDrawEffect::None, FLinearColor(0.04f, 0.04f, 0.04f, 0.55f));

	// 12시 시작, 시계 방향
	auto DrawArc = [&](float Frac, const FLinearColor& C)
	{
		if (Frac <= 0.f) { return; }
		if (Frac >= 0.999f)
		{
			// 가득 찬 링은 선분 이음새(12시 방향 틈)가 생기므로 외곽선 원으로 그린다. 바깥 반지름 117, 두께 12.
			const float Outer = Radius + 3.f;
			FSlateRoundedBoxBrush Ring(FLinearColor::Transparent, Outer, C, 12.f);
			FSlateDrawElement::MakeBox(OutDrawElements, LayerId + 1,
				AllottedGeometry.ToPaintGeometry(FVector2f(Outer * 2.f, Outer * 2.f), FSlateLayoutTransform(Center - FVector2f(Outer, Outer))),
				&Ring, ESlateDrawEffect::None, FLinearColor::Transparent);   // 채움색은 InTint로 정해지므로 투명, 외곽선 색은 브러시 값을 쓴다
			return;
		}
		const int32 Segs = FMath::Max(2, FMath::CeilToInt(96.f * Frac));
		TArray<FVector2f> Pts;
		Pts.Reserve(Segs + 1);
		for (int32 i = 0; i <= Segs; ++i)
		{
			const float A = -HALF_PI + 2.f * PI * Frac * (static_cast<float>(i) / Segs);
			Pts.Add(Center + FVector2f(FMath::Cos(A), FMath::Sin(A)) * (Radius - 3.f));   // 두께 12의 바깥 가장자리를 기존 위치에 맞춘다
		}
		FSlateDrawElement::MakeLines(OutDrawElements, LayerId + 1, AllottedGeometry.ToPaintGeometry(), Pts,
			ESlateDrawEffect::None, C, true, 12.f);
	};
	DrawArc(1.f, DeathScreenColor::White(0.12f));
	DrawArc(Fraction, Color);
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

void UDeathBackdropWidget::SetPulse(float P)
{
	if (Slate.IsValid()) { Slate->SetPulse(P); }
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

void UDeathRingWidget::SetRing(float Fraction, const FLinearColor& Color)
{
	if (Slate.IsValid()) { Slate->SetRing(Fraction, Color); }
}

// ── 선 아이콘 · 그라데이션 박스 ──────────────────────────────

int32 SDeathShape::OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
	FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	const FVector2f Size = AllottedGeometry.GetLocalSize();

	if (Kind == EKind::Gradient)
	{
		// 얇은 띠를 이어 붙여 그라데이션을 만든다 (A = 위/왼쪽, B = 아래/오른쪽)
		const FSlateBrush* White = FCoreStyle::Get().GetBrush("GenericWhiteBox");
		const int32 Steps = 48;
		const float Len = bHorizontal ? Size.X : Size.Y;
		const float Band = Len / Steps;
		for (int32 i = 0; i < Steps; ++i)
		{
			const FLinearColor C = FMath::Lerp(ColorA, ColorB, (i + 0.5f) / Steps);
			const FVector2f Off = bHorizontal ? FVector2f(i * Band, 0.f) : FVector2f(0.f, i * Band);
			const FVector2f Sz = bHorizontal ? FVector2f(Band + 0.5f, Size.Y) : FVector2f(Size.X, Band + 0.5f);
			FSlateDrawElement::MakeBox(OutDrawElements, LayerId, AllottedGeometry.ToPaintGeometry(Sz, FSlateLayoutTransform(Off)), White, ESlateDrawEffect::None, C);
		}
		return LayerId + 1;
	}

	// 24×24 viewBox 기준 좌표를 위젯 크기에 맞춰 그린다.
	const float K = Size.X / 24.f;
	auto Line = [&](std::initializer_list<FVector2f> Pts, bool bClosed = false)
	{
		TArray<FVector2f> P;
		for (const FVector2f& V : Pts) { P.Add(V * K); }
		if (bClosed && P.Num() > 0) { const FVector2f First = P[0]; P.Add(First); }   // 자기 원소를 바로 Add하면 어서션
		FSlateDrawElement::MakeLines(OutDrawElements, LayerId, AllottedGeometry.ToPaintGeometry(), P, ESlateDrawEffect::None, ColorA, true, Stroke * K);
	};
	auto Circle = [&](FVector2f C, float R)
	{
		TArray<FVector2f> P;
		for (int32 i = 0; i <= 40; ++i)
		{
			const float A = 2.f * PI * i / 40.f;
			P.Add((C + FVector2f(FMath::Cos(A), FMath::Sin(A)) * R) * K);
		}
		FSlateDrawElement::MakeLines(OutDrawElements, LayerId, AllottedGeometry.ToPaintGeometry(), P, ESlateDrawEffect::None, ColorA, true, Stroke * K);
	};

	switch (IconId)
	{
	case 0:   // 처치: 조준선
		Line({ {12, 3}, {12, 8} }); Line({ {12, 16}, {12, 21} });
		Line({ {3, 12}, {8, 12} }); Line({ {16, 12}, {21, 12} });
		Circle({ 12, 12 }, 4.f);
		break;
	case 1:   // 연속 처치
		Line({ {5, 20}, {12, 4}, {19, 20} }); Line({ {8.5f, 13}, {15.5f, 13} });
		break;
	case 2:   // 생존 시간
		Circle({ 12, 12 }, 9.f); Line({ {12, 7}, {12, 12}, {15, 14} });
		break;
	case 3:   // 가한 피해
		Line({ {4, 20}, {20, 4} }); Line({ {14, 4}, {20, 4}, {20, 10} });
		break;
	case 4:   // 크레딧 (육각형 + 플러스)
		Line({ {12, 2}, {20.5f, 7}, {20.5f, 17}, {12, 22}, {3.5f, 17}, {3.5f, 7} }, true);
		Line({ {12, 8}, {12, 16} }); Line({ {9, 12}, {15, 12} });
		break;
	default: break;
	}
	return LayerId + 1;
}

TSharedRef<SWidget> UDeathShapeWidget::RebuildWidget()
{
	Slate = SNew(SDeathShape);
	Push();
	return Slate.ToSharedRef();
}

void UDeathShapeWidget::ReleaseSlateResources(bool bReleaseChildren)
{
	Super::ReleaseSlateResources(bReleaseChildren);
	Slate.Reset();
}

void UDeathShapeWidget::SetGradient(bool bHorizontal, const FLinearColor& A, const FLinearColor& B)
{
	Cfg = SDeathShape::EKind::Gradient; bHoriz = bHorizontal; ColA = A; ColB = B; Push();
}

void UDeathShapeWidget::SetIcon(int32 Id, const FLinearColor& Color, float Stroke, float InSize)
{
	Cfg = SDeathShape::EKind::Icon; Icon = Id; ColA = Color; StrokeW = Stroke; Size = InSize; Push();
}

void UDeathShapeWidget::Push()
{
	if (Slate.IsValid()) { Slate->Configure(Cfg, bHoriz, ColA, ColB, Icon, StrokeW, Size); }
}
