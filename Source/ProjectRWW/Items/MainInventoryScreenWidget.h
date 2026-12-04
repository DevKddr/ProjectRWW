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

// 인벤토리 창 전체. 핫바 구역(0~8번)과 나머지 구역에 같은 InventoryComponent를 넘기고,
// 마우스를 올린 칸의 아이템 정보를 BP의 정보 패널에 전달한다. 움직임은 BP의 위젯 애니메이션이 맡는다.
UCLASS()
class PROJECTRWW_API UMainInventoryScreenWidget : public UInputBlockingWidget
{
	GENERATED_BODY()

public:
	// 생성 직후 밖에서 호출한다. 호출 시점(Construct 전/후)과 무관하게 안전하다 -
	// HotbarSection/BackpackSection이 각자 자기 bIsConstructed로 판단해서 처리한다.
	void SetContainerComponent(class UMainSlotContainerComponent* InComponent);

protected:
	virtual void NativeOnInitialized() override;
	virtual void NativeConstruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

	// 화면이 열릴 때. BP는 애니메이션을 멈추고 빈 상태로 되돌린다.
	UFUNCTION(BlueprintImplementableEvent, Category = "Inventory")
	void ReceiveDetailReset();

	// 보여줄 아이템이 바뀔 때. bHasPrevious면 이전 아이템이 보이던 중이라, 이전 배경을 PreviousColor로 칠해 겹쳐 바꾼다.
	UFUNCTION(BlueprintImplementableEvent, Category = "Inventory")
	void ReceiveDetailChanged(const FInventoryItemDetail& Detail, FLinearColor PreviousColor, bool bHasPrevious);

	// 보이기와 숨기기. BP는 애니메이션을 정방향 또는 역방향으로 재생한다.
	// 숨길 때는 내용을 다시 보내지 않아, 사라지는 동안 내용이 남아 있다.
	UFUNCTION(BlueprintImplementableEvent, Category = "Inventory")
	void ReceiveDetailVisibility(bool bShow);

	// 칸을 벗어난 뒤 숨기기 시작할 때까지(초). 칸 사이 틈에서 깜빡이지 않게 한다.
	UPROPERTY(EditDefaultsOnly, Category = "Inventory")
	float HideDelaySeconds = 0.06f;

	// 디자이너에서 이름이 정확히 "HotbarSection"인 자식 위젯과 연결된다.
	// StartIndex=0, MaxSlotsToShow=9로 설정해서 0~8번만 그린다.
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<class UMainSlotGridWidget> HotbarSection;

	// 디자이너에서 이름이 정확히 "BackpackSection"인 자식 위젯과 연결된다.
	// StartIndex=9, MaxSlotsToShow=0(제한 없음)로 설정해서 나머지 전부를 그린다.
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<class UMainSlotGridWidget> BackpackSection;

private:
	void HandleSlotHover(int32 SlotIndex, bool bHovered);

	// 올려둔 칸을 보고 보여줄지 말지, 어떤 아이템인지 정한다.
	void UpdateDetail(float DeltaSeconds);

	bool HasItemAt(int32 SlotIndex) const;
	FInventoryItemDetail MakeDetail(FName ItemIndex) const;

	UPROPERTY()
	TObjectPtr<class UMainSlotContainerComponent> ContainerComponent;

	int32 HoveredSlotIndex = INDEX_NONE;

	// 마지막으로 BP에 보낸 아이템.
	FName ShownItemIndex;
	FLinearColor ShownColor = FLinearColor::White;

	bool bShown = false;
	float HideWaitSeconds = 0.0f;
};
