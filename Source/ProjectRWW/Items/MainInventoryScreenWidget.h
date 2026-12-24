// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Player/InputBlockingWidget.h"
#include "MainInventoryScreenWidget.generated.h"

class UTexture2D;

// 정보 패널의 스킬 상자 하나. 글자는 화면에 바로 넣을 수 있게 만들어 둔다.
USTRUCT(BlueprintType)
struct FInventorySkillDetail
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Inventory")
	bool bHasSkill = false;

	// 금색 숫자 표시(<v>)가 들어 있어 리치 텍스트에 넣는다.
	UPROPERTY(BlueprintReadOnly, Category = "Inventory")
	FText DescriptionText;

	UPROPERTY(BlueprintReadOnly, Category = "Inventory")
	FText CooldownText;

	UPROPERTY(BlueprintReadOnly, Category = "Inventory")
	FText ManaCostText;

	UPROPERTY(BlueprintReadOnly, Category = "Inventory")
	FText CastTimeText;
};

// 정보 패널에 보여줄 아이템 하나의 내용.
USTRUCT(BlueprintType)
struct FInventoryItemDetail
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Inventory")
	TObjectPtr<UTexture2D> Icon = nullptr;

	UPROPERTY(BlueprintReadOnly, Category = "Inventory")
	FText Name;

	UPROPERTY(BlueprintReadOnly, Category = "Inventory")
	FText Description;

	UPROPERTY(BlueprintReadOnly, Category = "Inventory")
	FText CategoryText;

	// 능력치 구역 제목("무기 정보" 등).
	UPROPERTY(BlueprintReadOnly, Category = "Inventory")
	FText SectionTitleText;

	UPROPERTY(BlueprintReadOnly, Category = "Inventory")
	FText RarityText;

	// 육각, 왼쪽 선, 위쪽 색, 구분선, 희귀도 글자에 함께 쓴다.
	UPROPERTY(BlueprintReadOnly, Category = "Inventory")
	FLinearColor RarityColor = FLinearColor::White;

	// true면 무기 항목을, false면 스킬 상자를 보여준다.
	UPROPERTY(BlueprintReadOnly, Category = "Inventory")
	bool bIsWeapon = false;

	UPROPERTY(BlueprintReadOnly, Category = "Inventory")
	FText DamageText;

	UPROPERTY(BlueprintReadOnly, Category = "Inventory")
	FText RpmText;

	UPROPERTY(BlueprintReadOnly, Category = "Inventory")
	FText MagazineText;

	UPROPERTY(BlueprintReadOnly, Category = "Inventory")
	FText ReloadText;

	UPROPERTY(BlueprintReadOnly, Category = "Inventory")
	FInventorySkillDetail PrimarySkill;

	UPROPERTY(BlueprintReadOnly, Category = "Inventory")
	FInventorySkillDetail SecondarySkill;
};

// 인벤토리 창. 배낭 구역을 그리고, 화면에 그대로 남아 있는 HUD 핫바의 칸도 함께 받아
// 마우스를 올린 칸의 아이템 정보를 정보 패널에 전달하고, 배낭과 패널이 나타나고 사라지는 움직임을 맡는다.
UCLASS()
class PROJECTRWW_API UMainInventoryScreenWidget : public UInputBlockingWidget
{
	GENERATED_BODY()

public:
	// 생성 직후 밖에서 호출한다. 호출 시점(Construct 전/후)과 무관하게 안전하다 -
	// BackpackSection이 자기 bIsConstructed로 판단해서 처리한다.
	void SetContainerComponent(class UMainSlotContainerComponent* InComponent);

	// HUD 핫바를 연결한다. 창을 만든 직후 한 번 부른다.
	void SetHotbarGrid(class UMainSlotGridWidget* InHotbarGrid);

	// 배낭 정리. 버튼과 단축키가 함께 쓴다.
	void SortBag();
	// 마우스를 올린 칸의 아이템을 버린다(G 키).
	void DropSelected();

	// 닫기 움직임을 재생한 뒤 화면에서 빠진다. 컨트롤러가 창을 닫을 때 부른다.
	void PlayClose();

protected:
	virtual void NativeOnInitialized() override;
	virtual void NativeConstruct() override;	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

	// 창의 여백을 누른 것은 여기서 소비한다. 뒤로 새면 바깥 클릭으로 보고 창이 닫힌다.
	virtual FReply NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
	virtual FReply NativeOnMouseButtonDoubleClick(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;

	// 칸을 벗어난 뒤 숨기기 시작할 때까지(초). 칸 사이 틈에서 깜빡이지 않게 한다.
	UPROPERTY(EditDefaultsOnly, Category = "Inventory")
	float HideDelaySeconds = 0.12f;

	// 배낭이 올라오고 내려가는 시간(초)과 거리.
	UPROPERTY(EditDefaultsOnly, Category = "Inventory")
	float OpenDurationSeconds = 0.22f;

	UPROPERTY(EditDefaultsOnly, Category = "Inventory")
	float OpenOffsetY = 72.0f;

	// 정보 패널이 나타나고 사라지는 시간(초). 이동 거리는 가방과 같은 OpenOffsetY를 쓴다.
	UPROPERTY(EditDefaultsOnly, Category = "Inventory")
	float DetailDurationSeconds = 0.22f;

	// 디자이너에서 이름이 정확히 "InfoPanel"인 자식 위젯과 연결된다.
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<class UItemInfoPanelWidget> InfoPanel;

	// 설명 패널을 감싸는 틀. 왼쪽 선 밖은 그리지 않아, 패널이 가방 옆에서 밀려 나오는 것처럼 보인다.
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<class UWidget> InfoClip;

	// 아래 위젯들은 디자이너에 같은 이름이 있으면 연결된다.
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<class UWidget> BagPanel;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<class UButton> SortButton;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<class UButton> DropButton;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<class UButton> CloseButton;

	// 디자이너에서 이름이 정확히 "BackpackSection"인 자식 위젯과 연결된다.
	// StartIndex=9, MaxSlotsToShow=0(제한 없음)로 설정해서 나머지 전부를 그린다.
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<class UMainSlotGridWidget> BackpackSection;

private:
	void HandleSlotHover(int32 SlotIndex, bool bHovered);
	void HandleSlotClicked(int32 SlotIndex);

	UFUNCTION()
	void HandleSortClicked();


	UFUNCTION()
	void HandleCloseClicked();

	class UMainInventoryComponent* GetInventoryComponent() const;

	// 배낭의 위치와 투명도를 OpenAlpha에 맞춘다.
	void ApplyOpenAlpha();

	// 올려둔 칸을 보고 보여줄지 말지, 어떤 아이템인지 정한다.
	void UpdateDetail(float DeltaSeconds);

	bool HasItemAt(int32 SlotIndex) const;
	FInventoryItemDetail MakeDetail(FName ItemIndex) const;

	UPROPERTY()
	TObjectPtr<class UMainSlotContainerComponent> ContainerComponent;

	UPROPERTY()
	TObjectPtr<class UMainSlotGridWidget> HotbarGrid;

	int32 HoveredSlotIndex = INDEX_NONE;

	// 정보 패널이 나타난 정도. 0(숨김)~1(보임).
	float DetailAlpha = 0.0f;
	void ApplyDetailAlpha();

	// 마지막으로 패널에 보낸 아이템과 그 자리.
	FName ShownItemIndex;
	int32 ShownSlotIndex = INDEX_NONE;

	bool bShown = false;
	float HideWaitSeconds = 0.0f;
	// 0(닫힘)~1(열림).
	float OpenAlpha = 0.0f;
	bool bClosing = false;
	ESlateVisibility OpenVisibility = ESlateVisibility::Visible;
};
