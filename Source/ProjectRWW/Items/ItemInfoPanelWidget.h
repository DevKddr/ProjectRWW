// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "MainInventoryScreenWidget.h"
#include "ItemInfoPanelWidget.generated.h"

class UImage;
class UTextBlock;
class URichTextBlock;

// 아이템 정보 패널. 받은 내용을 그리기만 하고, 언제 어디에 띄울지는 이 패널을 가진 화면이 정한다.
// 인벤토리 말고 상점이나 보상 화면에서도 그대로 쓸 수 있다.
UCLASS(Abstract)
class PROJECTRWW_API UItemInfoPanelWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintCallable, Category = "Item Info")
	void SetItem(const FInventoryItemDetail& Detail);

protected:
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UImage> AccentLine;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UImage> ThumbIcon;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UImage> ThumbRarity;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> NameText;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> CategoryText;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> RarityText;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UImage> MetaLine;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> DescText;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> SectionTitle;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UWidget> WeaponBox;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> DamageValue;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> RpmValue;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> MagazineValue;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> ReloadValue;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UWidget> PrimaryBox;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<URichTextBlock> PrimaryEffect;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> PrimaryCooldown;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> PrimaryMana;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> PrimaryCast;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UWidget> SecondaryBox;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<URichTextBlock> SecondaryEffect;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> SecondaryCooldown;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> SecondaryMana;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> SecondaryCast;
};
