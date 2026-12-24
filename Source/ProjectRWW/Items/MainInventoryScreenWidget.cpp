// Copyright Epic Games, Inc. All Rights Reserved.

#include "MainInventoryScreenWidget.h"
#include "MainSlotGridWidget.h"
#include "ItemInfoPanelWidget.h"
#include "MainSlotContainerComponent.h"
#include "MainInventoryComponent.h"
#include "Player/MainPlayerController.h"
#include "Components/Button.h"
#include "Components/CanvasPanelSlot.h"
#include "ItemDataManager.h"
#include "RarityStyle.h"
#include "Skills/SkillData.h"
#include "Skills/SkillDataManager.h"
#include "Weapons/WeaponDataManager.h"
#include "Engine/GameInstance.h"
#include "Engine/Texture2D.h"
#include "Internationalization/Internationalization.h"

namespace
{
	// 화면 글자는 문자열 표 ST_UI에서 키로 찾는다.
	FText UiText(const TCHAR* Key)
	{
		return FText::FromStringTable(FName(TEXT("/Game/Core/Text/ST_UI.ST_UI")), Key, EStringTableLoadingPolicy::FindOrFullyLoad);
	}

	// 수치와 단위는 언어 공통이다. 값이 0이면 "—".
	FText MakeNumberText(float Value)
	{
		return Value > 0.0f ? FText::AsNumber(Value) : INVTEXT("—");
	}

	FText MakeSecondsText(float Seconds)
	{
		return Seconds > 0.0f ? FText::Format(INVTEXT("{0}s"), FText::AsNumber(Seconds)) : INVTEXT("—");
	}

	FInventorySkillDetail MakeSkillDetail(const USkillDataManager& SkillDataManager, FName SkillName)
	{
		FInventorySkillDetail Detail;
		const FSkillData* Skill = SkillName.IsNone() ? nullptr : SkillDataManager.FindSkill(SkillName);
		if (Skill)
		{
			Detail.bHasSkill = true;
			Detail.DescriptionText = SkillDataManager.GetSkillDescriptionText(SkillName);
			Detail.CooldownText = MakeSecondsText(Skill->Cooldown);
			Detail.ManaCostText = MakeNumberText(Skill->ManaCost);
			Detail.CastTimeText = MakeSecondsText(Skill->CastTime);
		}
		return Detail;
	}
}

void UMainInventoryScreenWidget::SetContainerComponent(UMainSlotContainerComponent* InComponent)
{
	ContainerComponent = InComponent;

	// 여기서 한 번만 전달한다 - BackpackSection이 자기 bIsConstructed 플래그로 지금 바인딩할지
	// 자기 NativeConstruct에 맡길지 판단하므로, 우리 NativeConstruct에서 또 부르면 중복 등록이 된다.
	if (BackpackSection)
	{
		BackpackSection->SetContainerComponent(ContainerComponent);
	}
}

void UMainInventoryScreenWidget::SetHotbarGrid(UMainSlotGridWidget* InHotbarGrid)
{
	if (!InHotbarGrid || HotbarGrid == InHotbarGrid)
	{
		return;
	}
	HotbarGrid = InHotbarGrid;
	HotbarGrid->OnSlotHoverChanged.AddUObject(this, &UMainInventoryScreenWidget::HandleSlotHover);
	HotbarGrid->OnSlotClicked.AddUObject(this, &UMainInventoryScreenWidget::HandleSlotClicked);
}

void UMainInventoryScreenWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();

	// 위젯이 만들어질 때 한 번만 불리므로 중복 등록되지 않는다.
	if (BackpackSection)
	{
		BackpackSection->OnSlotHoverChanged.AddUObject(this, &UMainInventoryScreenWidget::HandleSlotHover);
	}
	if (BackpackSection)
	{
		BackpackSection->OnSlotClicked.AddUObject(this, &UMainInventoryScreenWidget::HandleSlotClicked);
	}
	if (SortButton)
	{
		SortButton->OnClicked.AddDynamic(this, &UMainInventoryScreenWidget::HandleSortClicked);
	}
	if (DropButton)
	{
		// 버리기는 G 키로만 한다. 버튼은 키 안내 표시로만 남는다.
		DropButton->SetVisibility(ESlateVisibility::HitTestInvisible);
	}
	if (CloseButton)
	{
		CloseButton->OnClicked.AddDynamic(this, &UMainInventoryScreenWidget::HandleCloseClicked);
	}
	// 화면 빈 곳은 마우스를 통과시켜야 아래의 HUD 핫바 칸을 누를 수 있다.
	OpenVisibility = ESlateVisibility::SelfHitTestInvisible;
}

void UMainInventoryScreenWidget::NativeConstruct()
{
	Super::NativeConstruct();

	// 창을 다시 열면 빈 상태에서 시작한다.
	HoveredSlotIndex = INDEX_NONE;
	ShownItemIndex = NAME_None;
	bShown = false;
	HideWaitSeconds = 0.0f;
	ShownSlotIndex = INDEX_NONE;

	bClosing = false;
	SetVisibility(OpenVisibility);
	OpenAlpha = 0.0f;
	ApplyOpenAlpha();

	DetailAlpha = 0.0f;
	ApplyDetailAlpha();
}

FReply UMainInventoryScreenWidget::NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	return FReply::Handled();
}

FReply UMainInventoryScreenWidget::NativeOnMouseButtonDoubleClick(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	return FReply::Handled();
}

void UMainInventoryScreenWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);

	// 설명 패널의 상단을 가방 패널 상단에 맞춘다. 가방 패널은 줄 수에 따라 높이가 달라진다.
	UCanvasPanelSlot* BagSlot = BagPanel ? Cast<UCanvasPanelSlot>(BagPanel->Slot) : nullptr;
	UCanvasPanelSlot* InfoSlot = InfoClip ? Cast<UCanvasPanelSlot>(InfoClip->Slot) : nullptr;
	if (BagSlot && InfoSlot && BagPanel->GetDesiredSize().Y > 0.0f)
	{
		const float BagTop = BagSlot->GetPosition().Y - BagSlot->GetAlignment().Y * BagPanel->GetDesiredSize().Y;
		InfoSlot->SetPosition(FVector2D(InfoSlot->GetPosition().X, BagTop));
	}

	const float Step = OpenDurationSeconds > 0.0f ? InDeltaTime / OpenDurationSeconds : 1.0f;
	OpenAlpha = FMath::Clamp(OpenAlpha + (bClosing ? -Step : Step), 0.0f, 1.0f);
	ApplyOpenAlpha();
	if (bClosing)
	{
		ApplyDetailAlpha();  // 설명 패널도 가방과 함께 사라진다
		if (OpenAlpha <= 0.0f)
		{
			RemoveFromParent();
		}
		return;
	}

	// 칸의 내용은 서버에서 뒤늦게 바뀔 수 있어 매 프레임 확인한다(바뀔 때만 BP 호출).
	UpdateDetail(InDeltaTime);

	const float DetailStep = DetailDurationSeconds > 0.0f ? InDeltaTime / DetailDurationSeconds : 1.0f;
	DetailAlpha = FMath::Clamp(DetailAlpha + (bShown ? DetailStep : -DetailStep), 0.0f, 1.0f);
	ApplyDetailAlpha();
}

void UMainInventoryScreenWidget::HandleSlotHover(int32 SlotIndex, bool bHovered)
{
	if (bHovered)
	{
		HoveredSlotIndex = SlotIndex;
	}
	else if (HoveredSlotIndex == SlotIndex)
	{
		HoveredSlotIndex = INDEX_NONE;
	}
}

void UMainInventoryScreenWidget::UpdateDetail(float DeltaSeconds)
{
	const FName Wanted = HasItemAt(HoveredSlotIndex) ? ContainerComponent->Slots[HoveredSlotIndex].ItemIndex : NAME_None;

	if (Wanted.IsNone())
	{
		if (bShown)
		{
			HideWaitSeconds += DeltaSeconds;
			if (HideWaitSeconds >= HideDelaySeconds)
			{
				bShown = false;  // 내용은 그대로 두어 사라지는 동안에도 보이게 한다
			}
		}
		return;
	}

	HideWaitSeconds = 0.0f;

	// 아이템이나 자리가 달라졌을 때만 내용을 새로 보낸다. 같은 칸을 다시 올린 것이면 보이기만 알린다.
	if (Wanted != ShownItemIndex || HoveredSlotIndex != ShownSlotIndex)
	{
		const FInventoryItemDetail Detail = MakeDetail(Wanted);
		InfoPanel->SetItem(Detail);
		ShownItemIndex = Wanted;
		ShownSlotIndex = HoveredSlotIndex;
	}

	bShown = true;
}

bool UMainInventoryScreenWidget::HasItemAt(int32 SlotIndex) const
{
	return ContainerComponent && ContainerComponent->Slots.IsValidIndex(SlotIndex)
		&& !ContainerComponent->Slots[SlotIndex].IsEmpty();
}

FInventoryItemDetail UMainInventoryScreenWidget::MakeDetail(FName ItemIndex) const
{
	FInventoryItemDetail Detail;

	const UGameInstance* GameInstance = GetGameInstance();
	const UItemDataManager* ItemDataManager = GameInstance ? GameInstance->GetSubsystem<UItemDataManager>() : nullptr;
	FItemData ItemData;
	if (!ItemDataManager || !ItemDataManager->GetItemData(ItemIndex, ItemData))
	{
		return Detail;
	}

	Detail.Icon = Cast<UTexture2D>(ItemData.IconPath.TryLoad());
	Detail.Name = ItemDataManager->GetItemNameText(ItemIndex);
	Detail.Description = ItemDataManager->GetItemDescriptionText(ItemIndex);
	Detail.bIsWeapon = ItemData.Category == TEXT("Weapon");
	Detail.CategoryText = UiText(Detail.bIsWeapon ? TEXT("Category.Weapon") : TEXT("Category.Item"));
	Detail.SectionTitleText = FText::Format(UiText(TEXT("Inventory.Section")), Detail.CategoryText);
	Detail.RarityColor = RarityStyle::GetColor(ItemData.RarityId);
	if (const TCHAR* RarityKey = RarityStyle::GetNameKey(ItemData.RarityId))
	{
		Detail.RarityText = UiText(RarityKey);
	}

	if (Detail.bIsWeapon)
	{
		const UWeaponDataManager* WeaponDataManager = GameInstance->GetSubsystem<UWeaponDataManager>();
		FWeaponItem Weapon;
		if (WeaponDataManager && WeaponDataManager->GetWeaponData(ItemIndex, Weapon))
		{
			// 산탄총처럼 한 번에 여러 발이 나가면 "피해×발 수"로 보여준다.
			Detail.DamageText = Weapon.Stats.PelletCount > 1
				? FText::Format(INVTEXT("{0}×{1}"), FText::AsNumber(Weapon.Stats.Damage), FText::AsNumber(Weapon.Stats.PelletCount))
				: FText::AsNumber(Weapon.Stats.Damage);
			// 데이터는 초당 발사 수라 분당으로 바꾼다.
			Detail.RpmText = FText::AsNumber(FMath::RoundToInt(Weapon.Stats.FireRate_RPS * 60.0f));
			Detail.MagazineText = FText::AsNumber(Weapon.Stats.MagazineSize);
			Detail.ReloadText = MakeSecondsText(Weapon.Stats.ReloadTime);
		}
	}
	else if (const USkillDataManager* SkillDataManager = GameInstance->GetSubsystem<USkillDataManager>())
	{
		Detail.PrimarySkill = MakeSkillDetail(*SkillDataManager, ItemData.PrimarySkill);
		Detail.SecondarySkill = MakeSkillDetail(*SkillDataManager, ItemData.SecondarySkill);
	}

	return Detail;
}

UMainInventoryComponent* UMainInventoryScreenWidget::GetInventoryComponent() const
{
	return Cast<UMainInventoryComponent>(ContainerComponent);
}

void UMainInventoryScreenWidget::HandleSlotClicked(int32 SlotIndex)
{
	// 핫바 칸을 누르면 손에 드는 칸도 바뀐다(빈 칸이면 빈손).
	UMainInventoryComponent* Inventory = GetInventoryComponent();
	if (Inventory && SlotIndex >= 0 && SlotIndex < UMainInventoryComponent::HotbarSlotCount)
	{
		Inventory->Server_EquipItem(SlotIndex);
	}
}

void UMainInventoryScreenWidget::SortBag()
{
	if (UMainInventoryComponent* Inventory = GetInventoryComponent())
	{
		Inventory->Server_SortBag();
	}
}

void UMainInventoryScreenWidget::DropSelected()
{
	UMainInventoryComponent* Inventory = GetInventoryComponent();
	// 마우스를 올린 아이템만 버린다.
	if (Inventory && HasItemAt(HoveredSlotIndex))
	{
		Inventory->Server_DropSlot(HoveredSlotIndex);
	}
}

void UMainInventoryScreenWidget::HandleSortClicked()
{
	SortBag();
}

void UMainInventoryScreenWidget::HandleCloseClicked()
{
	if (AMainPlayerController* PC = GetOwningPlayer<AMainPlayerController>())
	{
		PC->CloseInventory();
	}
}

void UMainInventoryScreenWidget::PlayClose()
{
	bClosing = true;
	// 사라지는 동안에는 누를 수 없고, 게임 조작은 바로 돌려준다.
	SetVisibility(ESlateVisibility::HitTestInvisible);
	if (AMainPlayerController* PC = GetOwningPlayer<AMainPlayerController>())
	{
		PC->RemoveGameplayInputBlock(this);
	}
}

void UMainInventoryScreenWidget::ApplyOpenAlpha()
{
	if (BagPanel)
	{
		const float Eased = 1.0f - FMath::Pow(1.0f - OpenAlpha, 3.0f);
		BagPanel->SetRenderTranslation(FVector2D(0.0f, OpenOffsetY * (1.0f - Eased)));
		BagPanel->SetRenderOpacity(Eased);
	}
}

void UMainInventoryScreenWidget::ApplyDetailAlpha()
{
	// 가방과 같은 방식(짧은 이동 + 서서히 나타남)이고, 방향만 왼쪽에서 오른쪽이다.
	// 틀(InfoClip)이 가방 쪽을 잘라 주므로 이동 중에도 가방 위에 겹치지 않는다.
	const float Eased = 1.0f - FMath::Pow(1.0f - DetailAlpha, 3.0f);
	InfoPanel->SetRenderTranslation(FVector2D(-OpenOffsetY * (1.0f - Eased), 0.0f));
	InfoPanel->SetRenderOpacity(Eased * OpenAlpha);
	// 다 사라진 뒤에는 아예 감춘다. 투명도만 0으로 두면 흐림 효과가 옅은 네모로 남는다.
	InfoPanel->SetVisibility(DetailAlpha > 0.0f ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Hidden);
}
