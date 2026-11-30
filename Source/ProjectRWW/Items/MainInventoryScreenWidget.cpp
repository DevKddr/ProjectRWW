// Copyright Epic Games, Inc. All Rights Reserved.

#include "MainInventoryScreenWidget.h"
#include "MainSlotGridWidget.h"
#include "MainSlotContainerComponent.h"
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

	// 여기서 한 번만 전달한다 - HotbarSection/BackpackSection(UMainSlotGridWidget)이
	// 자기 bIsConstructed 플래그로 "지금 당장 델리게이트를 바인딩할지, 곧 실행될
	// 자기 자신의 NativeConstruct가 대신 처리하게 둘지"를 알아서 판단한다. 이 함수를
	// 우리 NativeConstruct에서 또 호출하면(예전에 그랬음) 자식이 이미 바인딩을 마친
	// 뒤에 같은 델리게이트를 중복 등록하게 되어 엔진 ensure가 뜬다.
	if (HotbarSection && BackpackSection)
	{
		HotbarSection->SetContainerComponent(ContainerComponent);
		BackpackSection->SetContainerComponent(ContainerComponent);
	}
}

void UMainInventoryScreenWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();

	// 위젯이 만들어질 때 한 번만 불리므로 중복 등록되지 않는다.
	if (HotbarSection)
	{
		HotbarSection->OnSlotHoverChanged.AddUObject(this, &UMainInventoryScreenWidget::HandleSlotHover);
	}
	if (BackpackSection)
	{
		BackpackSection->OnSlotHoverChanged.AddUObject(this, &UMainInventoryScreenWidget::HandleSlotHover);
	}
}

void UMainInventoryScreenWidget::NativeConstruct()
{
	Super::NativeConstruct();

	// 창을 다시 열면 빈 상태에서 시작한다.
	HoveredSlotIndex = INDEX_NONE;
	ShownItemIndex = NAME_None;
	ShownColor = FLinearColor::White;
	bShown = false;
	HideWaitSeconds = 0.0f;
	ReceiveDetailReset();
}

void UMainInventoryScreenWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);

	// 칸의 내용은 서버에서 뒤늦게 바뀔 수 있어 매 프레임 확인한다(바뀔 때만 BP 호출).
	UpdateDetail(InDeltaTime);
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
				bShown = false;
				ReceiveDetailVisibility(false);
			}
		}
		return;
	}

	HideWaitSeconds = 0.0f;

	// 아이템이 달라졌을 때만 내용을 새로 보낸다. 같은 아이템을 다시 올린 것이면 보이기만 알린다.
	if (Wanted != ShownItemIndex)
	{
		const FInventoryItemDetail Detail = MakeDetail(Wanted);
		ReceiveDetailChanged(Detail, ShownColor, bShown);
		ShownItemIndex = Wanted;
		ShownColor = Detail.RarityColor;
	}

	if (!bShown)
	{
		bShown = true;
		ReceiveDetailVisibility(true);
	}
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
