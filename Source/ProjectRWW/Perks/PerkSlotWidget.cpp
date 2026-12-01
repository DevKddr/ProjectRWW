// Copyright Epic Games, Inc. All Rights Reserved.

#include "PerkSlotWidget.h"
#include "PerkDataManager.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "Engine/GameInstance.h"
#include "Engine/Texture2D.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"

namespace
{
	// 태그가 붙은 효과의 남은 시간과 전체 시간. 없으면 false.
	bool FindRemainingTime(const APlayerController* PC, const FGameplayTag& Tag, float& OutRemaining, float& OutDuration)
	{
		const UAbilitySystemComponent* ASC = PC
			? UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(PC->GetPlayerState<APlayerState>()) : nullptr;
		OutRemaining = 0.0f;
		OutDuration = 0.0f;
		if (ASC)
		{
			const FGameplayEffectQuery Query = FGameplayEffectQuery::MakeQuery_MatchAnyOwningTags(FGameplayTagContainer(Tag));
			for (const TPair<float, float>& Time : ASC->GetActiveEffectsTimeRemainingAndDuration(Query))
			{
				if (Time.Key > OutRemaining)
				{
					OutRemaining = Time.Key;
					OutDuration = Time.Value;
				}
			}
		}
		return OutRemaining > 0.0f && OutDuration > 0.0f;
	}
}

void UPerkSlotWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);

	// 특정 컨트롤러 클래스에 묶이지 않도록 컴포넌트로 찾는다(로비에서도 그대로 쓸 수 있다).
	const APlayerController* PC = GetOwningPlayer();
	const UPerkLoadoutComponent* Loadout = PC ? PC->FindComponentByClass<UPerkLoadoutComponent>() : nullptr;
	if (!Loadout)
	{
		return;
	}

	// 복제 값이 언제 도착할지 알 수 없어 매 프레임 확인한다.
	const FName PerkIndex = Loadout->GetEquippedPerk(PerkSlot);
	UpdateIcon(PerkIndex);
	UpdateActive(PerkIndex);
	UpdateCooldown(PerkIndex);
	UpdateTrigger(Loadout->GetTriggerCount(PerkSlot));
}

void UPerkSlotWidget::UpdateIcon(FName PerkIndex)
{
	if (bHasShown && PerkIndex == ShownPerkIndex)
	{
		return;
	}
	bHasShown = true;
	ShownPerkIndex = PerkIndex;

	UTexture2D* Icon = nullptr;
	FLinearColor AccentColor = DefaultAccentColor;
	bShownPerkHasDuration = false;
	bShownPerkHasCooldown = false;
	if (!PerkIndex.IsNone())
	{
		const UGameInstance* GameInstance = GetGameInstance();
		const UPerkDataManager* PerkDataManager = GameInstance ? GameInstance->GetSubsystem<UPerkDataManager>() : nullptr;
		FPerkData PerkData;
		if (PerkDataManager && PerkDataManager->GetPerkData(PerkIndex, PerkData))
		{
			Icon = Cast<UTexture2D>(PerkData.IconPath.TryLoad());

			// 데이터의 색은 화면에서 보는 값(sRGB)이라 FColor를 거쳐 바꾼다.
			if (PerkData.IconColor.Len() == 7 && PerkData.IconColor.StartsWith(TEXT("#")))
			{
				AccentColor = FLinearColor(FColor::FromHex(PerkData.IconColor));
			}
			else if (!PerkData.IconColor.IsEmpty())
			{
				UE_LOG(LogTemp, Warning, TEXT("[ProjectRWW][Perk] %s: 색 형식이 #RRGGBB가 아님: %s"), *PerkIndex.ToString(), *PerkData.IconColor);
			}
			bShownPerkHasDuration = PerkData.GetActiveDuration() > 0.0f;
			bShownPerkHasCooldown = PerkData.Cooldown > 0.0f;
		}

		if (!Icon)
		{
			UE_LOG(LogTemp, Warning, TEXT("[ProjectRWW][Perk] 아이콘을 불러오지 못함: %s"), *PerkIndex.ToString());
		}
	}

	ReceivePerkChanged(Icon, AccentColor);
}

void UPerkSlotWidget::UpdateActive(FName PerkIndex)
{
	float Remaining = 0.0f;
	float Duration = 0.0f;
	if (!PerkIndex.IsNone() && FindRemainingTime(GetOwningPlayer(), UPerkLoadoutComponent::GetActiveTag(PerkSlot), Remaining, Duration))
	{
		// 남은 시간이 눈에 띄게 늘었으면 갱신된 것이므로 시작 알림을 다시 보낸다.
		const bool bRefreshed = bActive && Remaining > LastActiveRemaining + 0.2f;
		if (!bActive || bRefreshed)
		{
			bActive = true;
			ReceiveActiveStarted();
		}
		LastActiveRemaining = Remaining;
		ReceiveActiveChanged(FMath::Clamp(Remaining / Duration, 0.0f, 1.0f),
			FText::FromString(FString::Printf(TEXT("%.1f"), Remaining)));
	}
	else if (bActive)
	{
		bActive = false;
		// 쿨다운이 이어지는 퍽은 쿨다운이 끝날 때 연출하고, 해제한 경우에는 연출하지 않는다.
		ReceiveActiveEnded(!PerkIndex.IsNone() && !bShownPerkHasCooldown);
	}
}

void UPerkSlotWidget::UpdateCooldown(FName PerkIndex)
{
	float Remaining = 0.0f;
	float Duration = 0.0f;
	if (!PerkIndex.IsNone() && FindRemainingTime(GetOwningPlayer(), UPerkLoadoutComponent::GetCooldownTag(PerkSlot), Remaining, Duration))
	{
		if (!bCoolingDown)
		{
			bCoolingDown = true;
			ReceiveCooldownStarted(!bShownPerkHasDuration);
		}

		const FText RemainingText = Remaining <= DecimalThresholdSeconds
			? FText::FromString(FString::Printf(TEXT("%.1f"), Remaining))
			: FText::AsNumber(FMath::CeilToInt(Remaining));
		ReceiveCooldownChanged(FMath::Clamp(1.0f - Remaining / Duration, 0.0f, 1.0f), RemainingText);
	}
	else if (bCoolingDown)
	{
		bCoolingDown = false;
		// 해제해서 표시가 사라지는 경우에는 완료 연출을 하지 않는다.
		ReceiveCooldownEnded(!PerkIndex.IsNone());
	}
}

void UPerkSlotWidget::UpdateTrigger(int32 TriggerCount)
{
	// 처음 읽은 값은 위젯이 생기기 전에 받은 알림이라 연출하지 않는다.
	if (LastTriggerCount != INDEX_NONE && TriggerCount != LastTriggerCount)
	{
		ReceivePerkTriggered();
	}
	LastTriggerCount = TriggerCount;
}
