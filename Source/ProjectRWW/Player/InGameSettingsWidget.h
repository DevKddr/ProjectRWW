// IRONSIGHT 인게임 설정 화면 (시안 Settings_InGame.html, 1280×720 기준)
// 위젯 트리를 전부 C++로 만들기 때문에 WBP 없이 이 클래스를 MenuWidgetClass에 지정하면 동작한다.
// 지금 범위: 카테고리 선택, 일반 > 언어, 조작 > 마우스 감도 · 조준 감도 배율(기존 설정 창에서 이관).
// 나머지 항목은 카테고리만 있고 내용은 다음 단계에서 채운다.

#pragma once

#include "CoreMinimal.h"
#include "InputBlockingWidget.h"
#include "Components/Widget.h"
#include "Widgets/SLeafWidget.h"
#include "InGameSettingsWidget.generated.h"

class UBorder;
class UButton;
class UCanvasPanel;
class UEditableText;
class UFont;
class UMainGameInstance;
class UProgressBar;
class UScrollBox;
class USizeBox;
class USlider;
class UTextBlock;
class UVerticalBox;

// ── 배경 위에 까는 가로 그라데이션 ──
class SSettingsShade : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(SSettingsShade) {}
	SLATE_END_ARGS()
	void Construct(const FArguments&) {}
	virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
		FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;
	virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D(1.f, 1.f); }
};

UCLASS()
class PROJECTRWW_API USettingsShadeWidget : public UWidget
{
	GENERATED_BODY()
public:
	virtual void ReleaseSlateResources(bool bReleaseChildren) override;
protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	TSharedPtr<SSettingsShade> Slate;
};

UENUM(BlueprintType)
enum class ESettingsCategory : uint8 { General, Controls, Graphics, Audio, Crosshair, Keys };

UCLASS()
class PROJECTRWW_API UInGameSettingsWidget : public UInputBlockingWidget
{
	GENERATED_BODY()

public:
	UInGameSettingsWidget(const FObjectInitializer& ObjectInitializer);

	// 비워 두면 엔진 기본 폰트. 한글: Noto Sans KR, 영문·숫자: Barlow Condensed.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Settings|Style")
	TObjectPtr<UFont> KoreanFont;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Settings|Style")
	TObjectPtr<UFont> NumberFont;

	// 값이 바뀔 때마다 바뀐 항목만 넘어온다. 감도·언어는 이미 적용된 뒤이고, 엔진 반영이 더 필요하면 여기서 한다.
	UFUNCTION(BlueprintNativeEvent, Category = "Settings")
	void OnApplySettings(const TMap<FName, FString>& Changed);

	// 게임으로 돌아가기. 기본 구현: 저장하고 메뉴를 닫는다.
	UFUNCTION(BlueprintNativeEvent, Category = "Settings")
	void OnClose();

	// 로비로 나가기. 확인 창은 아직 없다(Stub).
	UFUNCTION(BlueprintNativeEvent, Category = "Settings")
	void OnExitToLobby();

protected:
	virtual void NativeOnInitialized() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
	virtual FReply NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;
	virtual FReply NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;

private:
	static constexpr int32 CategoryCount = 6;

	// 슬라이더 항목 하나. Value는 화면에 보이는 값(감도는 2.5가 기본).
	struct FSliderRow
	{
		FName Id;
		float Min = 0.f, Max = 1.f, Step = 1.f, Default = 0.f;
		float Value = 0.f;
		float Baseline = 0.f;   // 창을 연 시점의 값
		TWeakObjectPtr<USlider> Slider;
		TWeakObjectPtr<UProgressBar> Fill;
		TWeakObjectPtr<UEditableText> Number;
		TWeakObjectPtr<UTextBlock> Dot;
	};

	// hover 색을 매 틱 갱신할 버튼. Keycap·Bar는 하단 버튼에만 있다.
	struct FHover
	{
		TWeakObjectPtr<UButton> Button;
		TWeakObjectPtr<UTextBlock> Label;
		TWeakObjectPtr<UTextBlock> Key;
		TWeakObjectPtr<UBorder> Keycap;
		TWeakObjectPtr<UWidget> Bar;
		FLinearColor Base;
		float Alpha = 0.f;
	};

	// ── 구성 ── (크기 인자는 모두 시안의 CSS px)
	void BuildWidgetTree();
	UTextBlock* MakeText(const FText& Text, float Px, const FLinearColor& Color, bool bNumber = false, bool bBold = false, float TrackingPx = 0.f);
	UBorder* MakeBox(const FLinearColor& Fill, const FLinearColor& Outline = FLinearColor::Transparent, float OutlineWidth = 0.f);
	USizeBox* MakeSized(UWidget* Content, float Width, float Height);
	UButton* MakeFlatButton(UWidget* Content);
	UButton* MakeActionButton(const FText& Key, const FText& Label);
	UWidget* MakeSliderControl(FSliderRow& Row);
	UWidget* MakeLanguageControl();
	UTextBlock* AddRow(const FText& Label, const FText& Desc, UWidget* Control);   // 반환: 변경 점
	FSlateFontInfo MakeFont(float Px, bool bNumber, bool bBold, float TrackingPx) const;

	// ── 상태 ──
	void SelectCategory(ESettingsCategory NewCategory);
	void RebuildRows();
	void RefreshValues();
	void SetSliderValue(FSliderRow& Row, float NewValue);
	void CommitNumber(FSliderRow& Row, const FText& Text, ETextCommit::Type CommitType);
	void CycleLanguage(int32 Direction);
	void ResetCategory();
	void SaveNow();
	void ShowToast(const FText& Message);
	bool IsTypingNumber() const;
	UMainGameInstance* GetSettings() const;

	UFUNCTION() void HandleGeneralClicked()   { SelectCategory(ESettingsCategory::General); }
	UFUNCTION() void HandleControlsClicked()  { SelectCategory(ESettingsCategory::Controls); }
	UFUNCTION() void HandleGraphicsClicked()  { SelectCategory(ESettingsCategory::Graphics); }
	UFUNCTION() void HandleAudioClicked()     { SelectCategory(ESettingsCategory::Audio); }
	UFUNCTION() void HandleCrosshairClicked() { SelectCategory(ESettingsCategory::Crosshair); }
	UFUNCTION() void HandleKeysClicked()      { SelectCategory(ESettingsCategory::Keys); }

	UFUNCTION() void HandleSensChanged(float Value) { SetSliderValue(Sens, Value); }
	UFUNCTION() void HandleADSChanged(float Value)  { SetSliderValue(ADS, Value); }
	UFUNCTION() void HandleSliderReleased()         { SaveNow(); }
	UFUNCTION() void HandleSensCommitted(const FText& Text, ETextCommit::Type CommitType) { CommitNumber(Sens, Text, CommitType); }
	UFUNCTION() void HandleADSCommitted(const FText& Text, ETextCommit::Type CommitType)  { CommitNumber(ADS, Text, CommitType); }

	UFUNCTION() void HandleLanguagePrevClicked() { CycleLanguage(-1); }
	UFUNCTION() void HandleLanguageNextClicked() { CycleLanguage(1); }

	UFUNCTION() void HandleResetClicked();
	UFUNCTION() void HandleLobbyClicked();
	UFUNCTION() void HandleCloseClicked();

	// ── 상태값 ──
	ESettingsCategory Category = ESettingsCategory::Controls;   // 창을 다시 열어도 마지막으로 본 곳 유지
	FSliderRow Sens;
	FSliderRow ADS;
	FString BaselineLanguage;
	float ToastLeft = 0.f;
	bool bWantsFocus = false;
	TArray<FHover> FooterHovers;
	TArray<FHover> RowHovers;

	// ── 위젯 참조 (WidgetTree 소유) ──
	UPROPERTY(Transient) TObjectPtr<UCanvasPanel> Stage;
	UPROPERTY(Transient) TObjectPtr<UScrollBox> RowList;
	UPROPERTY(Transient) TObjectPtr<UButton> NavButtons[CategoryCount];
	UPROPERTY(Transient) TObjectPtr<UTextBlock> NavNumbers[CategoryCount];
	UPROPERTY(Transient) TObjectPtr<UTextBlock> NavLabels[CategoryCount];
	UPROPERTY(Transient) TObjectPtr<UTextBlock> Text_Language;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> Dot_Language;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> Text_Status;
	UPROPERTY(Transient) TObjectPtr<UButton> Btn_Reset;
	UPROPERTY(Transient) TObjectPtr<UWidget> Toast;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> Text_Toast;
};
