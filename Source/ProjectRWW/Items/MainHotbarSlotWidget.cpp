// Copyright Epic Games, Inc. All Rights Reserved.

#include "MainHotbarSlotWidget.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "GAS/Abilities/MainGameplayAbility.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "MainInventoryComponent.h"
#include "ItemDataManager.h"
#include "Player/MainPlayerController.h"
#include "Skills/SkillDataManager.h"

namespace
{
	// 스킬 어빌리티 클래스의 쿨타임 태그. 없으면 빈 태그.
	FGameplayTag FindCooldownTag(const UClass* AbilityClass)
	{
		const UMainGameplayAbility* Ability = AbilityClass ? Cast<UMainGameplayAbility>(AbilityClass->GetDefaultObject()) : nullptr;
		const FGameplayTagContainer* Tags = Ability ? Ability->GetCooldownTags() : nullptr;
		return (Tags && Tags->Num() > 0) ? Tags->First() : FGameplayTag();
	}

	// 태그가 붙은 효과의 남은 시간과 전체 시간. 없으면 false.
	bool FindRemainingTime(const UAbilitySystemComponent& ASC, const FGameplayTag& Tag, float& OutRemaining, float& OutDuration)
	{
		OutRemaining = 0.0f;
		OutDuration = 0.0f;
		const FGameplayEffectQuery Query = FGameplayEffectQuery::MakeQuery_MatchAnyOwningTags(FGameplayTagContainer(Tag));
		for (const TPair<float, float>& Time : ASC.GetActiveEffectsTimeRemainingAndDuration(Query))
		{
			if (Time.Key > OutRemaining)
			{
				OutRemaining = Time.Key;
				OutDuration = Time.Value;
			}
		}
		return OutRemaining > 0.0f && OutDuration > 0.0f;
	}
}

void UMainHotbarSlotWidget::SetSlotData(int32 InSlotIndex, const FInventorySlot& SlotData)
{
	Super::SetSlotData(InSlotIndex, SlotData);

	const FName ItemIndex = SlotData.IsEmpty() ? NAME_None : SlotData.ItemIndex;
	if (bHasShownItem && ItemIndex == ShownItemIndex)
	{
		return;
	}
	bHasShownItem = true;
	ShownItemIndex = ItemIndex;

	const UGameInstance* GameInstance = GetGameInstance();
	const UItemDataManager* ItemDataManager = GameInstance ? GameInstance->GetSubsystem<UItemDataManager>() : nullptr;
	const USkillDataManager* SkillDataManager = GameInstance ? GameInstance->GetSubsystem<USkillDataManager>() : nullptr;
	FItemData ItemData;
	const bool bFound = !ItemIndex.IsNone() && ItemDataManager && SkillDataManager && ItemDataManager->GetItemData(ItemIndex, ItemData);
	CooldownTags[0] = bFound ? FindCooldownTag(SkillDataManager->FindSkillClass(ItemData.PrimarySkill)) : FGameplayTag();
	CooldownTags[1] = bFound ? FindCooldownTag(SkillDataManager->FindSkillClass(ItemData.SecondarySkill)) : FGameplayTag();
	bCooling[0] = false;
	bCooling[1] = false;
	bHasReadCooldown = false;
	bHasSentCooldown = false;

	ReceiveSlotItemChanged(!ItemIndex.IsNone());

	// 다음 프레임을 기다리지 않고 새 아이템의 상태를 바로 보여준다(첫 확인이라 연출은 없다).
	RefreshCooldowns();
}

void UMainHotbarSlotWidget::NativeConstruct()
{
	Super::NativeConstruct();

	// 핫바는 인벤토리 창을 열면 화면에서 빠졌다가 닫으면 다시 붙는다. 그 사이에 쿨타임이
	// 끝나거나 시작됐어도 연출하지 않도록, 다시 붙은 뒤 첫 확인은 처음 읽는 것으로 친다.
	bHasReadCooldown = false;
	bHasSeenUseCounts = false;

	// 핫바는 화면에서 빠졌다가 다시 붙으므로, 이전 구독을 지우고 다시 등록한다.
	if (AMainPlayerController* PC = Cast<AMainPlayerController>(GetOwningPlayer()))
	{
		PC->OnItemSkillFailed.Remove(SkillFailedHandle);
		SkillFailedHandle = PC->OnItemSkillFailed.AddUObject(this, &UMainHotbarSlotWidget::HandleSkillFailed);
	}
}

void UMainHotbarSlotWidget::NativeDestruct()
{
	if (AMainPlayerController* PC = Cast<AMainPlayerController>(GetOwningPlayer()))
	{
		PC->OnItemSkillFailed.Remove(SkillFailedHandle);
	}
	Super::NativeDestruct();
}

void UMainHotbarSlotWidget::HandleSkillFailed()
{
	if (!bIsDragPreview && IsEquippedSlot())
	{
		ReceiveSkillFailed();
	}
}

void UMainHotbarSlotWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);

	// 커서를 따라다니는 드래그 미리보기는 아이콘만 보여준다.
	if (bIsDragPreview)
	{
		return;
	}

	// 장착 칸 번호는 알림 없이 복제되는 값이라 매 프레임 확인한다.
	const bool bSelected = IsEquippedSlot();
	if (!bHasShownSelected || bSelected != bShownSelected)
	{
		bHasShownSelected = true;
		bShownSelected = bSelected;
		ReceiveSelectedChanged(bSelected);
	}

	CheckSkillUsed();
	RefreshCooldowns();
}

void UMainHotbarSlotWidget::CheckSkillUsed()
{
	const AMainPlayerController* PC = Cast<AMainPlayerController>(GetOwningPlayer());
	if (!PC)
	{
		return;
	}

	// 모든 칸이 횟수를 따라가야, 장착 칸을 바꿨을 때 지난 발동이 다시 재생되지 않는다.
	for (int32 Skill = 0; Skill < 2; ++Skill)
	{
		const int32 Count = PC->GetItemSkillUseCount(Skill);
		if (bHasSeenUseCounts && Count != SeenUseCounts[Skill] && IsEquippedSlot())
		{
			ReceiveSkillUsed(Skill == 1);
		}
		SeenUseCounts[Skill] = Count;
	}
	bHasSeenUseCounts = true;
}

void UMainHotbarSlotWidget::RefreshCooldowns()
{
	if (bIsDragPreview)
	{
		return;
	}

	const APlayerController* PC = GetOwningPlayer();
	const UAbilitySystemComponent* ASC = PC
		? UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(PC->GetPlayerState<APlayerState>()) : nullptr;

	float Progress[2] = { -1.0f, -1.0f };
	int32 Seconds[2] = { 0, 0 };
	if (ASC)
	{
		for (int32 Skill = 0; Skill < 2; ++Skill)
		{
			float Remaining = 0.0f;
			float Duration = 0.0f;
			// 태그 확인은 싸므로, 쿨타임 중일 때만 남은 시간을 검색한다.
			const bool bNow = CooldownTags[Skill].IsValid() && ASC->HasMatchingGameplayTag(CooldownTags[Skill])
				&& FindRemainingTime(*ASC, CooldownTags[Skill], Remaining, Duration);
			if (bNow)
			{
				Progress[Skill] = FMath::Clamp(1.0f - Remaining / Duration, 0.0f, 1.0f);
				Seconds[Skill] = FMath::CeilToInt(Remaining);
			}

			if (bHasReadCooldown && bCooling[Skill] && !bNow)
			{
				ReceiveSkillReady(Skill == 1);
			}
			bCooling[Skill] = bNow;
		}
		bHasReadCooldown = true;
	}

	// 값이 바뀔 때만 BP에 알린다. 쿨타임 중이 아니면 같은 값이라 부르지 않는다.
	// ASC가 없어도 처음 한 번은 알려서, 이전 아이템의 표시가 남지 않게 한다.
	if (!bHasSentCooldown || Progress[0] != SentProgress[0] || Progress[1] != SentProgress[1]
		|| Seconds[0] != SentSeconds[0] || Seconds[1] != SentSeconds[1])
	{
		bHasSentCooldown = true;
		for (int32 Skill = 0; Skill < 2; ++Skill)
		{
			SentProgress[Skill] = Progress[Skill];
			SentSeconds[Skill] = Seconds[Skill];
		}
		ReceiveCooldownChanged(Progress[0], Seconds[0], Progress[1], Seconds[1]);
	}
}

bool UMainHotbarSlotWidget::IsEquippedSlot() const
{
	const UMainInventoryComponent* InventoryComp = Cast<UMainInventoryComponent>(OwningComponent.Get());
	return InventoryComp && InventoryComp->EquippedSlotIndex == SlotIndex;
}
