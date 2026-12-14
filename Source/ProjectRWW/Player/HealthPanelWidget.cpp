// Copyright Epic Games, Inc. All Rights Reserved.

#include "HealthPanelWidget.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "GAS/MainAttributeSet.h"

void UHealthPanelWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);

	const APlayerController* PC = GetOwningPlayer();
	const UAbilitySystemComponent* ASC = PC
		? UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(PC->GetPlayerState<APlayerState>()) : nullptr;
	const UMainAttributeSet* Attributes = ASC ? ASC->GetSet<UMainAttributeSet>() : nullptr;

	// 최대 체력이 0이면 아직 복제가 도착하기 전이므로 표시를 바꾸지 않는다.
	if (!Attributes || Attributes->GetMaxHealth() <= 0.0f)
	{
		return;
	}

	const float Health = Attributes->GetHealth();
	const float MaxHealth = Attributes->GetMaxHealth();
	const float Shield = Attributes->GetShield();
	const float MaxShield = Attributes->GetMaxShield();

	// ShownShield를 갱신하기 전에 비교한다. 첫 표시(-1)는 획득이 아니다.
	if (ShownShield >= 0.0f && Shield > ShownShield)
	{
		ReceiveShieldGained();
	}

	if (Health != ShownHealth || MaxHealth != ShownMaxHealth || Shield != ShownShield || MaxShield != ShownMaxShield)
	{
		ShownHealth = Health;
		ShownMaxHealth = MaxHealth;
		ShownShield = Shield;
		ShownMaxShield = MaxShield;
		ReceiveHealthChanged(Health, MaxHealth, Shield, MaxShield);
	}

	const float Mana = Attributes->GetMana();
	const float MaxMana = Attributes->GetMaxMana();
	if (Mana != ShownMana || MaxMana != ShownMaxMana)
	{
		ShownMana = Mana;
		ShownMaxMana = MaxMana;
		ReceiveManaChanged(Mana, MaxMana);
	}
}
