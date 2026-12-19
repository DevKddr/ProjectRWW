// IRONSIGHT 사망 화면 (작업서 DeathScreen_작업서.md 기준)
// 위젯 트리를 전부 C++로 만들기 때문에 WBP 없이 이 클래스만 CreateWidget 해도 동작한다.
// 배치 위치 제안: Source/ProjectRWW/Player/

#pragma once

#include "CoreMinimal.h"
#include "MainDeathWidget.h"
#include "Components/Widget.h"
#include "Widgets/SLeafWidget.h"
#include "DeathScreenWidget.generated.h"

class UBorder;
class UButton;
class UCanvasPanel;
class UFont;
class UHorizontalBox;
class UImage;
class USizeBox;
class UTexture2D;
class UTextBlock;
class UVerticalBox;
class UVerticalBoxSlot;
class UWidget;

// ── 직접 그리는 배경 / 링 (UI 아래에 깔리는 자식 위젯) ──
class SDeathBackdrop : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(SDeathBackdrop) {}
	SLATE_END_ARGS()
	void Construct(const FArguments&) { ForceVolatile(true); }   // 매 프레임 값이 바뀌므로 캐시하지 않음
	void SetPulse(float InPulse) { Pulse = InPulse; }
	virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
		FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;
	virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D(1.f, 1.f); }
private:
	float Pulse = 0.7f;
};

class SDeathRing : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(SDeathRing) {}
	SLATE_END_ARGS()
	void Construct(const FArguments&) { ForceVolatile(true); }
	void SetRing(float InFraction, const FLinearColor& InColor) { Fraction = InFraction; Color = InColor; }
	virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
		FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;
	virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D(248.f, 248.f); }
private:
	float Fraction = 1.f;
	FLinearColor Color = FLinearColor::White;
};

UCLASS()
class PROJECTRWW_API UDeathBackdropWidget : public UWidget
{
	GENERATED_BODY()
public:
	void SetPulse(float P);
	virtual void ReleaseSlateResources(bool bReleaseChildren) override;
protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	TSharedPtr<SDeathBackdrop> Slate;
};

UCLASS()
class PROJECTRWW_API UDeathRingWidget : public UWidget
{
	GENERATED_BODY()
public:
	void SetRing(float Fraction, const FLinearColor& Color);
	virtual void ReleaseSlateResources(bool bReleaseChildren) override;
protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	TSharedPtr<SDeathRing> Slate;
};

// 선 아이콘(24×24 viewBox 기준) 또는 두 색 그라데이션을 그리는 범용 도형
class SDeathShape : public SLeafWidget
{
public:
	enum class EKind : uint8 { Gradient, Icon };

	SLATE_BEGIN_ARGS(SDeathShape) {}
	SLATE_END_ARGS()
	void Construct(const FArguments&) {}
	void Configure(EKind InKind, bool bInHorizontal, const FLinearColor& A, const FLinearColor& B, int32 InIcon, float InStroke, float InSize)
	{
		Kind = InKind; bHorizontal = bInHorizontal; ColorA = A; ColorB = B; IconId = InIcon; Stroke = InStroke; DesiredPx = InSize;
		Invalidate(EInvalidateWidgetReason::LayoutAndVolatility);
	}
	virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
		FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;
	virtual FVector2D ComputeDesiredSize(float) const override
	{
		return Kind == EKind::Icon ? FVector2D(DesiredPx, DesiredPx) : FVector2D(1.f, 1.f);
	}
private:
	EKind Kind = EKind::Gradient;
	bool bHorizontal = false;
	FLinearColor ColorA = FLinearColor::White;
	FLinearColor ColorB = FLinearColor::White;
	int32 IconId = 0;
	float Stroke = 1.6f;
	float DesiredPx = 24.f;
};

UCLASS()
class PROJECTRWW_API UDeathShapeWidget : public UWidget
{
	GENERATED_BODY()
public:
	void SetGradient(bool bHorizontal, const FLinearColor& A, const FLinearColor& B);
	// Id: 0 처치 · 1 연속 처치 · 2 생존 시간 · 3 가한 피해 · 4 크레딧
	void SetIcon(int32 Id, const FLinearColor& Color, float Stroke, float InSize);
	virtual void ReleaseSlateResources(bool bReleaseChildren) override;
protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
private:
	void Push();
	TSharedPtr<SDeathShape> Slate;
	SDeathShape::EKind Cfg = SDeathShape::EKind::Gradient;
	bool bHoriz = false;
	FLinearColor ColA = FLinearColor::White;
	FLinearColor ColB = FLinearColor::White;
	int32 Icon = 0;
	float StrokeW = 1.6f;
	float Size = 24.f;
};

UENUM(BlueprintType)
enum class EDeathScreenState : uint8 { Waiting, Ready, Spawning };

USTRUCT(BlueprintType)
struct FDeathScreenData
{
	GENERATED_BODY()

	// 처치 정보
	UPROPERTY(BlueprintReadWrite) FText KillerName;
	UPROPERTY(BlueprintReadWrite) FText WeaponName;
	UPROPERTY(BlueprintReadWrite) FText HitPart;
	UPROPERTY(BlueprintReadWrite) int32 DistanceM = 0;

	// 상단 정보
	UPROPERTY(BlueprintReadWrite) FText MapName;
	UPROPERTY(BlueprintReadWrite) int32 AliveCount = 0;
	UPROPERTY(BlueprintReadWrite) int32 PlayerCount = 0;
	UPROPERTY(BlueprintReadWrite) int32 Rank = 0;
	UPROPERTY(BlueprintReadWrite) int32 RankTotal = 0;

	// 생존 기록
	UPROPERTY(BlueprintReadWrite) int32 Kills = 0;
	UPROPERTY(BlueprintReadWrite) int32 Headshots = 0;
	UPROPERTY(BlueprintReadWrite) int32 Streak = 0;
	UPROPERTY(BlueprintReadWrite) int32 BestStreak = 0;
	UPROPERTY(BlueprintReadWrite) int32 AliveSec = 0;
	UPROPERTY(BlueprintReadWrite) int32 AvgAliveSec = 0;
	UPROPERTY(BlueprintReadWrite) int32 Damage = 0;
	UPROPERTY(BlueprintReadWrite) int32 AccuracyPct = 0;

	// 크레딧
	UPROPERTY(BlueprintReadWrite) int64 CreditGain = 0;
	UPROPERTY(BlueprintReadWrite) int64 CreditTotal = 0;
	UPROPERTY(BlueprintReadWrite) int32 CreditPerKill = 0;
	UPROPERTY(BlueprintReadWrite) int32 StreakBonus = 0;
};

UCLASS()
class PROJECTRWW_API UDeathScreenWidget : public UMainDeathWidget
{
	GENERATED_BODY()

public:
	UDeathScreenWidget(const FObjectInitializer& ObjectInitializer);

	// 데이터를 채우고 카운트다운을 시작한다. 이미 떠 있으면 처음부터 다시 시작.
	UFUNCTION(BlueprintCallable, Category = "DeathScreen")
	void Show(const FDeathScreenData& Data, float RespawnDelaySec = 5.f);

	// 작업서의 더미 값 (테스트용)
	UFUNCTION(BlueprintCallable, Category = "DeathScreen")
	static FDeathScreenData MakeDummyData();

	UFUNCTION(BlueprintCallable, Category = "DeathScreen")
	void ShowDummy() { Show(MakeDummyData(), RespawnDelaySec); }

	UFUNCTION(BlueprintPure, Category = "DeathScreen")
	EDeathScreenState GetState() const { return State; }

	// 6장 숫자 표기 규칙 (K · M · G)
	UFUNCTION(BlueprintPure, Category = "DeathScreen")
	static FString FormatCompact(int64 Value);

	// ── 설정 ──
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DeathScreen")
	float RespawnDelaySec = 5.f;

	// "동작 줄이기" 설정: true면 등장 연출 · 비네트 · 빛 애니메이션을 모두 끈다.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DeathScreen")
	bool bReduceMotion = false;

	// 비워 두면 엔진 기본 폰트. 한글: Noto Sans KR, 영문·숫자: Barlow Condensed.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DeathScreen|Style")
	TObjectPtr<UFont> KoreanFont;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DeathScreen|Style")
	TObjectPtr<UFont> NumberFont;

	// ── 다음 단계에서 연결할 Stub ──
	// 블루프린트에서 오버라이드하거나, 나중에 MainDeathWidget::RequestRespawn 등으로 연결한다.
	UFUNCTION(BlueprintNativeEvent, Category = "DeathScreen")
	void OnRespawnRequested();

	UFUNCTION(BlueprintNativeEvent, Category = "DeathScreen")
	void OnExitToLobbyRequested();

protected:
	virtual void NativeOnInitialized() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
	virtual FReply NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;

private:
	// ── 구성 ──
	void BuildWidgetTree();
	UTextBlock* MakeText(const FString& Text, int32 Size, const FLinearColor& Color, bool bNumber = false, bool bBold = false, float TrackingPx = 0.f);
	UBorder* MakeBox(const FLinearColor& Fill, const FLinearColor& Outline = FLinearColor::Transparent, float OutlineWidth = 0.f);
	UButton* MakeButton(const FLinearColor& Fill, const FLinearColor& Outline, float OutlineWidth);
	UWidget* MakeStatCell(int32 Index, UTextBlock*& OutLabel, UTextBlock*& OutValue, UTextBlock*& OutSub);

	// ── 상태 ──
	void SetState(EDeathScreenState NewState);
	void RefreshData();
	void RefreshCountdown();
	void ApplyButtonLook();
	void OpenConfirm();
	void CloseConfirm();
	void ShowToast(const FString& Message);
	void DoRespawn();
	void DoExit();

	UFUNCTION() void HandleRespawnClicked() { DoRespawn(); }
	UFUNCTION() void HandleLobbyClicked() { OpenConfirm(); }
	UFUNCTION() void HandleCancelClicked() { CloseConfirm(); }
	UFUNCTION() void HandleExitClicked() { DoExit(); }

	FSlateFontInfo MakeFont(int32 Size, bool bNumber, bool bBold, float TrackingPx) const;

	// ── 데이터 / 상태값 ──
	FDeathScreenData Data;
	EDeathScreenState State = EDeathScreenState::Waiting;
	float Remaining = 5.f;
	float Total = 5.f;
	float ReadyFillTime = 0.f;   // READY가 된 뒤 링이 채워지는 연출 경과 시간
	float AnimTime = 0.f;       // 등장 연출 · 맥동용 누적 시간
	float ToastLeft = 0.f;
	bool bConfirmOpen = false;

	// ── 위젯 참조 (WidgetTree 소유) ──
	UPROPERTY(Transient) TObjectPtr<UCanvasPanel> Stage;
	UPROPERTY(Transient) TObjectPtr<UVerticalBox> CenterStack;
	UPROPERTY(Transient) TObjectPtr<UWidget> SummaryStrip;
	UPROPERTY(Transient) TObjectPtr<USizeBox> TimerBox;
	UPROPERTY(Transient) TObjectPtr<UDeathBackdropWidget> Backdrop;
	UPROPERTY(Transient) TObjectPtr<UDeathRingWidget> Ring;
	UPROPERTY(Transient) TObjectPtr<USizeBox> CountBox;
	UPROPERTY(Transient) TObjectPtr<UVerticalBoxSlot> CountSubSlot;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> Text_Mode;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> Text_RankNum;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> Text_RankTotal;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> Text_KillerName;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> Text_KillRest;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> Text_Count;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> Text_CountSub;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> Text_Hint;
	UPROPERTY(Transient) TObjectPtr<UButton> Btn_ExitLobby;
	UPROPERTY(Transient) TObjectPtr<UButton> Btn_Respawn;
	UPROPERTY(Transient) TObjectPtr<UBorder> RespawnGlow;
	UPROPERTY(Transient) TObjectPtr<UBorder> RespawnKeycap;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> Text_RespawnKey;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> Text_RespawnLabel;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> Text_StatLabel[4];
	UPROPERTY(Transient) TObjectPtr<UTextBlock> Text_StatValue[4];
	UPROPERTY(Transient) TObjectPtr<UTextBlock> Text_StatSub[4];
	UPROPERTY(Transient) TObjectPtr<UTextBlock> Text_CreditTotal;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> Text_CreditGain;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> Text_CreditBreakdown;
	UPROPERTY(Transient) TObjectPtr<UBorder> ConfirmOverlay;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> Text_ConfirmBody;
	UPROPERTY(Transient) TObjectPtr<UButton> Btn_Cancel;
	UPROPERTY(Transient) TObjectPtr<UButton> Btn_Exit;
	UPROPERTY(Transient) TObjectPtr<UBorder> Toast;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> Text_Toast;
};
