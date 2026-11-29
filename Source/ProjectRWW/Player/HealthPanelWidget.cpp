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
	if (Health != ShownHealth || MaxHealth != ShownMaxHealth || Shield != ShownShield)
	{
		ShownHealth = Health;
		ShownMaxHealth = MaxHealth;
		ShownShield = Shield;

		const float BarTotal = FMath::Max(MaxHealth, Health + Shield);
		// 0.4처럼 조금이라도 남아 있으면 0으로 보이지 않게 올림한다.
		ReceiveHealthChanged(Health / BarTotal, Shield / BarTotal, MaxHealth / BarTotal,
			FMath::CeilToInt(Health), FMath::CeilToInt(MaxHealth), FMath::CeilToInt(Shield));
	}

	const float Mana = Attributes->GetMana();
	const float MaxMana = Attributes->GetMaxMana();
	if (Mana != ShownMana || MaxMana != ShownMaxMana)
	{
		ShownMana = Mana;
		ShownMaxMana = MaxMana;
		// 마나는 실제보다 많아 보이지 않게 내림한다.
		ReceiveManaChanged(MaxMana > 0.0f ? FMath::Clamp(Mana / MaxMana, 0.0f, 1.0f) : 0.0f,
			FMath::FloorToInt(Mana));
	}
}
