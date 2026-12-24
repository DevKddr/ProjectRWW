// Copyright Epic Games, Inc. All Rights Reserved.

#include "ItemInfoPanelWidget.h"
#include "Components/Image.h"
#include "Components/RichTextBlock.h"
#include "Components/TextBlock.h"
#include "Engine/Texture2D.h"

namespace
{
	void ShowIf(UWidget& Widget, bool bShow)
	{
		Widget.SetVisibility(bShow ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
	}

	void FillSkill(const FInventorySkillDetail& Skill, UWidget& Box, URichTextBlock& Effect,
		UTextBlock& Cooldown, UTextBlock& Mana, UTextBlock& Cast)
	{
		ShowIf(Box, Skill.bHasSkill);
		Effect.SetText(Skill.DescriptionText);
		Cooldown.SetText(Skill.CooldownText);
		Mana.SetText(Skill.ManaCostText);
		Cast.SetText(Skill.CastTimeText);
	}
}

void UItemInfoPanelWidget::SetItem(const FInventoryItemDetail& Detail)
{
	AccentLine->SetColorAndOpacity(Detail.RarityColor);
	ThumbIcon->SetBrushFromTexture(Detail.Icon);
	ThumbIcon->SetVisibility(Detail.Icon ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Hidden);
	ThumbRarity->SetColorAndOpacity(Detail.RarityColor);
	NameText->SetText(Detail.Name);
	CategoryText->SetText(Detail.CategoryText);
	RarityText->SetText(Detail.RarityText);
	RarityText->SetColorAndOpacity(Detail.RarityColor);
	MetaLine->SetColorAndOpacity(Detail.RarityColor);
	DescText->SetText(Detail.Description);
	SectionTitle->SetText(Detail.SectionTitleText);

	ShowIf(*WeaponBox, Detail.bIsWeapon);
	DamageValue->SetText(Detail.DamageText);
	RpmValue->SetText(Detail.RpmText);
	MagazineValue->SetText(Detail.MagazineText);
	ReloadValue->SetText(Detail.ReloadText);

	FillSkill(Detail.PrimarySkill, *PrimaryBox, *PrimaryEffect, *PrimaryCooldown, *PrimaryMana, *PrimaryCast);
	FillSkill(Detail.SecondarySkill, *SecondaryBox, *SecondaryEffect, *SecondaryCooldown, *SecondaryMana, *SecondaryCast);
}
