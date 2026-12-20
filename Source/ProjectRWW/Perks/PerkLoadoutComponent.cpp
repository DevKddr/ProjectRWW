// Copyright Epic Games, Inc. All Rights Reserved.

#include "PerkLoadoutComponent.h"
#include "PerkDataManager.h"
#include "PlayerBaseStat/PlayerStatManager.h"
#include "Database/MainPlayerRecord.h"
#include "GAS/GameplayEffects/GE_Cooldown.h"
#include "GAS/MainGameplayTags.h"
#include "AbilitySystemComponent.h"
#include "Abilities/GameplayAbility.h"
#include "AbilitySystemGlobals.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Net/UnrealNetwork.h"
#include "Dom/JsonObject.h"
#include "Serialization/JsonWriter.h"
#include "Serialization/JsonSerializer.h"

namespace
{
	bool TryGetPerkSlotType(EPerkSlot PerkSlot, EPerkType& OutType)
	{
		switch (PerkSlot)
		{
		case EPerkSlot::Active_1:
			OutType = EPerkType::Active;
			return true;
		case EPerkSlot::Passive_1:
		case EPerkSlot::Passive_2:
			OutType = EPerkType::Passive;
			return true;
		}
		return false;
	}

	FString GetPerkSlotName(EPerkSlot PerkSlot)
	{
		return StaticEnum<EPerkSlot>()->GetNameStringByValue(static_cast<int64>(PerkSlot));
	}

	// 슬롯 이름을 키로 하는 JSON 객체. 예: {"Active_1":"PA_1","Passive_1":"PP_2"}
	FString SerializePerkSlots(const TArray<FPerkSlotEntry>& Entries)
	{
		const TSharedRef<FJsonObject> JsonObject = MakeShared<FJsonObject>();
		for (const FPerkSlotEntry& Entry : Entries)
		{
			JsonObject->SetStringField(GetPerkSlotName(Entry.Slot), Entry.PerkIndex.ToString());
		}

		FString Result;
		TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&Result);
		FJsonSerializer::Serialize(JsonObject, Writer);
		return Result;
	}

	void DeserializePerkSlots(const FString& Json, TArray<FPerkSlotEntry>& OutEntries)
	{
		OutEntries.Reset();

		TSharedPtr<FJsonObject> JsonObject;
		TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Json);
		if (!FJsonSerializer::Deserialize(Reader, JsonObject) || !JsonObject.IsValid())
		{
			return;
		}

		const UEnum* SlotEnum = StaticEnum<EPerkSlot>();
		for (const auto& Pair : JsonObject->Values)
		{
			const int64 SlotValue = SlotEnum->GetValueByNameString(FString(*Pair.Key));
			FString PerkCode;
			if (SlotValue == INDEX_NONE || !Pair.Value.IsValid() || !Pair.Value->TryGetString(PerkCode) || PerkCode.IsEmpty())
			{
				continue; // 없어진 슬롯이나 빈 값은 버린다.
			}

			FPerkSlotEntry& Entry = OutEntries.AddDefaulted_GetRef();
			Entry.Slot = static_cast<EPerkSlot>(SlotValue);
			Entry.PerkIndex = FName(*PerkCode);
		}
	}

	FString DescribePerkSlots(const TArray<FPerkSlotEntry>& Entries)
	{
		return FString::JoinBy(Entries, TEXT(", "), [](const FPerkSlotEntry& Entry)
		{
			return FString::Printf(TEXT("%s=%s"), *GetPerkSlotName(Entry.Slot), *Entry.PerkIndex.ToString());
		});
	}

	// 해금한 퍽 번호의 JSON 배열. 예: ["PP_TEST2"]
	FString SerializeOwnedPerks(const TArray<FName>& Perks)
	{
		TArray<TSharedPtr<FJsonValue>> Values;
		for (const FName& Perk : Perks)
		{
			Values.Add(MakeShared<FJsonValueString>(Perk.ToString()));
		}

		FString Result;
		TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&Result);
		FJsonSerializer::Serialize(Values, Writer);
		return Result;
	}

	void DeserializeOwnedPerks(const FString& Json, TArray<FName>& OutPerks)
	{
		OutPerks.Reset();

		TArray<TSharedPtr<FJsonValue>> Values;
		TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Json);
		if (!FJsonSerializer::Deserialize(Reader, Values))
		{
			return;
		}

		for (const TSharedPtr<FJsonValue>& Value : Values)
		{
			FString PerkCode;
			if (Value.IsValid() && Value->TryGetString(PerkCode) && !PerkCode.IsEmpty())
			{
				OutPerks.AddUnique(FName(*PerkCode));
			}
		}
	}

	// ASC는 PlayerState에 있다.
	UAbilitySystemComponent* GetOwnerAbilitySystem(const UActorComponent& Component)
	{
		const APlayerController* PC = Cast<APlayerController>(Component.GetOwner());
		return PC ? UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(PC->GetPlayerState<APlayerState>()) : nullptr;
	}

	// 태그만 다른 시간제 효과를 건다. 쿨다운과 활성화 시간이 함께 쓴다.
	FActiveGameplayEffectHandle ApplyTimedTag(UAbilitySystemComponent& ASC, const FGameplayTag& Tag, float Duration, bool bClearOnDeath)
	{
		const FGameplayEffectSpecHandle SpecHandle = ASC.MakeOutgoingSpec(UGE_Cooldown::StaticClass(), 1.0f, ASC.MakeEffectContext());
		if (!SpecHandle.IsValid())
		{
			return FActiveGameplayEffectHandle();
		}
		SpecHandle.Data->SetSetByCallerMagnitude(MainGameplayTags::Data_Cooldown_Duration.GetTag(), Duration);
		SpecHandle.Data->DynamicGrantedTags.AddTag(Tag);
		if (bClearOnDeath)
		{
			// 사망 정리(RemoveActiveEffectsWithTags)는 에셋 태그를 보므로 여기에 붙인다.
			SpecHandle.Data->AddDynamicAssetTag(MainGameplayTags::Effect_ClearOnDeath.GetTag());
		}
		return ASC.ApplyGameplayEffectSpecToSelf(*SpecHandle.Data.Get());
	}
}

UPerkLoadoutComponent::UPerkLoadoutComponent()
{
	SetIsReplicatedByDefault(true);
}

void UPerkLoadoutComponent::LoadFromRecord(const FMainPlayerRecord& Record)
{
	DeserializePerkSlots(Record.PerkSlots, PerkSlots);
	DeserializeOwnedPerks(Record.OwnedPerks, OwnedPerks);

	UE_LOG(LogTemp, Log, TEXT("[ProjectRWW][Perk] 로드: %s - [%s]"), *Record.PlayerID, *DescribePerkSlots(PerkSlots));
	RefreshActivePerkAbility();
}

void UPerkLoadoutComponent::WriteToRecord(FMainPlayerRecord& Record) const
{
	Record.PerkSlots = SerializePerkSlots(PerkSlots);
	Record.OwnedPerks = SerializeOwnedPerks(OwnedPerks);
}

bool UPerkLoadoutComponent::EquipPerk(EPerkSlot PerkSlot, FName PerkIndex)
{
	if (!GetOwner() || !GetOwner()->HasAuthority())
	{
		return false;
	}

	const UGameInstance* GameInstance = GetWorld() ? GetWorld()->GetGameInstance() : nullptr;
	const UPerkDataManager* PerkDataManager = GameInstance ? GameInstance->GetSubsystem<UPerkDataManager>() : nullptr;
	FPerkData PerkData;
	if (!PerkDataManager || !PerkDataManager->GetPerkData(PerkIndex, PerkData))
	{
		UE_LOG(LogTemp, Warning, TEXT("[ProjectRWW][Perk] 장착 실패 - perks.json에 없는 퍽: %s"), *PerkIndex.ToString());
		return false;
	}

	// 화면은 잠긴 퍽에 요청을 보내지 않지만, 화면을 거치지 않은 요청(콘솔, 조작된 클라이언트)은 여기서 막는다.
	if (!IsPerkOwned(PerkIndex))
	{
		UE_LOG(LogTemp, Warning, TEXT("[ProjectRWW][Perk] 장착 실패 - 보유하지 않은 퍽: %s"), *PerkIndex.ToString());
		return false;
	}

	EPerkType SlotType;
	if (!TryGetPerkSlotType(PerkSlot, SlotType) || SlotType != PerkData.Type)
	{
		UE_LOG(LogTemp, Warning, TEXT("[ProjectRWW][Perk] 장착 실패 - %s 슬롯에 넣을 수 없는 퍽: %s"),
			*GetPerkSlotName(PerkSlot), *PerkIndex.ToString());
		return false;
	}

	if (PerkSlots.ContainsByPredicate([PerkIndex](const FPerkSlotEntry& Entry) { return Entry.PerkIndex == PerkIndex; }))
	{
		UE_LOG(LogTemp, Warning, TEXT("[ProjectRWW][Perk] 장착 실패 - 이미 장착한 퍽: %s"), *PerkIndex.ToString());
		return false;
	}

	// 비용 한도: 교체될 칸의 퍽은 빼고 새 퍽을 더한 최종 합계가 한도를 넘으면 실패한다.
	// 실패해도 기존 장착과 진행 중인 활성화는 그대로 둔다(아래 EndActivePerk보다 먼저 검사하는 이유).
	const int32 TotalAfter = SumEquipCost(PerkSlot) + PerkData.EquipCost;
	const int32 CostLimit = GetEquipCostLimit();
	if (TotalAfter > CostLimit)
	{
		// 임시 로그: 실패 연출(화면 애니메이션)을 만들면 이 로그 대신 본인 화면에 연출을 보낸다.
		UE_LOG(LogTemp, Warning, TEXT("[ProjectRWW][Perk] 장착 실패 - 비용 한도 초과: %s (합계 %d / 한도 %d)"),
			*PerkIndex.ToString(), TotalAfter, CostLimit);
		return false;
	}

	// 바꾸기 전에 진행 중인 활성화를 끝낸다(그 퍽의 쿨다운이 시작된다).
	EndActivePerk(PerkSlot);

	FPerkSlotEntry* Entry = PerkSlots.FindByPredicate([PerkSlot](const FPerkSlotEntry& Candidate) { return Candidate.Slot == PerkSlot; });
	if (!Entry)
	{
		Entry = &PerkSlots.AddDefaulted_GetRef();
		Entry->Slot = PerkSlot;
	}
	Entry->PerkIndex = PerkIndex;
	if (PerkSlot == EPerkSlot::Active_1)
	{
		RefreshActivePerkAbility();
	}

	UE_LOG(LogTemp, Log, TEXT("[ProjectRWW][Perk] 장착: %s - [%s]"), *GetNameSafe(GetOwner()), *DescribePerkSlots(PerkSlots));
	OnPerkSlotsChanged.Broadcast();
	return true;
}

bool UPerkLoadoutComponent::UnequipPerk(EPerkSlot PerkSlot)
{
	if (!GetOwner() || !GetOwner()->HasAuthority())
	{
		return false;
	}

	const int32 RemovedCount = PerkSlots.RemoveAll([PerkSlot](const FPerkSlotEntry& Entry) { return Entry.Slot == PerkSlot; });
	if (RemovedCount == 0)
	{
		UE_LOG(LogTemp, Warning, TEXT("[ProjectRWW][Perk] 해제 실패 - 빈 슬롯: %s"), *GetPerkSlotName(PerkSlot));
		return false;
	}

	EndActivePerk(PerkSlot);
	if (PerkSlot == EPerkSlot::Active_1)
	{
		RefreshActivePerkAbility();
	}

	UE_LOG(LogTemp, Log, TEXT("[ProjectRWW][Perk] 해제: %s - [%s]"), *GetNameSafe(GetOwner()), *DescribePerkSlots(PerkSlots));
	OnPerkSlotsChanged.Broadcast();
	return true;
}

int32 UPerkLoadoutComponent::SumEquipCost(TOptional<EPerkSlot> ExcludeSlot) const
{
	const UGameInstance* GameInstance = GetWorld() ? GetWorld()->GetGameInstance() : nullptr;
	const UPerkDataManager* PerkDataManager = GameInstance ? GameInstance->GetSubsystem<UPerkDataManager>() : nullptr;
	if (!PerkDataManager)
	{
		return 0;
	}

	int32 Total = 0;
	for (const FPerkSlotEntry& Entry : PerkSlots)
	{
		const bool bExcluded = ExcludeSlot.IsSet() && Entry.Slot == ExcludeSlot.GetValue();
		FPerkData Data;
		if (!bExcluded && PerkDataManager->GetPerkData(Entry.PerkIndex, Data))
		{
			Total += Data.EquipCost;
		}
	}
	return Total;
}

int32 UPerkLoadoutComponent::GetEquippedCostTotal() const
{
	return SumEquipCost(TOptional<EPerkSlot>());
}

int32 UPerkLoadoutComponent::GetEquipCostLimit() const
{
	const UGameInstance* GameInstance = GetWorld() ? GetWorld()->GetGameInstance() : nullptr;
	const UPlayerStatManager* StatManager = GameInstance ? GameInstance->GetSubsystem<UPlayerStatManager>() : nullptr;
	return StatManager ? StatManager->GetBaseStat().PerkCostLimit : 0;
}

void UPerkLoadoutComponent::Server_EquipPerk_Implementation(EPerkSlot PerkSlot, FName PerkIndex)
{
	// 비용 한도, 이미 장착, 슬롯 종류 검사는 EquipPerk가 한다.
	if (bClientCanChangeLoadout)
	{
		EquipPerk(PerkSlot, PerkIndex);
	}
}

void UPerkLoadoutComponent::Server_UnequipPerk_Implementation(EPerkSlot PerkSlot)
{
	if (bClientCanChangeLoadout)
	{
		UnequipPerk(PerkSlot);
	}
}

void UPerkLoadoutComponent::OnRep_PerkSlots()
{
	OnLoadoutChanged.Broadcast();
}

void UPerkLoadoutComponent::OnRep_OwnedPerks()
{
	// 잠금 표시도 장착 목록과 같은 신호로 다시 그린다.
	OnLoadoutChanged.Broadcast();
}

int32 UPerkLoadoutComponent::GetEquippedCostExcluding(EPerkSlot SelectedSlot) const
{
	return SumEquipCost(SelectedSlot);
}

bool UPerkLoadoutComponent::IsPerkOwned(FName PerkIndex) const
{
	const UGameInstance* GameInstance = GetWorld() ? GetWorld()->GetGameInstance() : nullptr;
	const UPerkDataManager* PerkDataManager = GameInstance ? GameInstance->GetSubsystem<UPerkDataManager>() : nullptr;
	FPerkData Data;
	if (!PerkDataManager || !PerkDataManager->GetPerkData(PerkIndex, Data))
	{
		return false;
	}
	return !Data.Locked || OwnedPerks.Contains(PerkIndex);
}

EPerkEntryState UPerkLoadoutComponent::GetEntryState(EPerkSlot SelectedSlot, FName PerkIndex) const
{
	if (GetEquippedPerk(SelectedSlot) == PerkIndex)
	{
		return EPerkEntryState::Equipped;
	}

	// 같은 칸은 위에서 걸렀으므로, 장착 중이면 다른 칸이다(서버의 "이미 장착한 퍽" 검사와 같은 규칙).
	EPerkSlot OtherSlot;
	if (FindEquippedSlot(PerkIndex, OtherSlot))
	{
		return EPerkEntryState::EquippedElsewhere;
	}

	if (!IsPerkOwned(PerkIndex))
	{
		return EPerkEntryState::Locked;
	}

	const UGameInstance* GameInstance = GetWorld() ? GetWorld()->GetGameInstance() : nullptr;
	const UPerkDataManager* PerkDataManager = GameInstance ? GameInstance->GetSubsystem<UPerkDataManager>() : nullptr;
	FPerkData Data;
	if (!PerkDataManager || !PerkDataManager->GetPerkData(PerkIndex, Data))
	{
		return EPerkEntryState::TooExpensive;
	}

	return SumEquipCost(SelectedSlot) + Data.EquipCost > GetEquipCostLimit()
		? EPerkEntryState::TooExpensive : EPerkEntryState::Available;
}

FName UPerkLoadoutComponent::GetEquippedPerk(EPerkSlot PerkSlot) const
{
	const FPerkSlotEntry* Entry = PerkSlots.FindByPredicate([PerkSlot](const FPerkSlotEntry& Candidate) { return Candidate.Slot == PerkSlot; });
	return Entry ? Entry->PerkIndex : FName();
}

bool UPerkLoadoutComponent::FindEquippedSlot(FName PerkIndex, EPerkSlot& OutSlot) const
{
	const FPerkSlotEntry* Entry = PerkSlots.FindByPredicate([PerkIndex](const FPerkSlotEntry& Candidate) { return Candidate.PerkIndex == PerkIndex; });
	if (!Entry)
	{
		return false;
	}
	OutSlot = Entry->Slot;
	return true;
}

FGameplayTag UPerkLoadoutComponent::GetCooldownTag(EPerkSlot PerkSlot)
{
	switch (PerkSlot)
	{
	case EPerkSlot::Active_1:
		return MainGameplayTags::Cooldown_Perk_Active_1.GetTag();
	case EPerkSlot::Passive_1:
		return MainGameplayTags::Cooldown_Perk_Passive_1.GetTag();
	case EPerkSlot::Passive_2:
		return MainGameplayTags::Cooldown_Perk_Passive_2.GetTag();
	}
	return FGameplayTag();
}

bool UPerkLoadoutComponent::StartPerkCooldown(EPerkSlot PerkSlot)
{
	if (!GetOwner() || !GetOwner()->HasAuthority())
	{
		return false;
	}

	const FName PerkIndex = GetEquippedPerk(PerkSlot);
	const UGameInstance* GameInstance = GetWorld() ? GetWorld()->GetGameInstance() : nullptr;
	const UPerkDataManager* PerkDataManager = GameInstance ? GameInstance->GetSubsystem<UPerkDataManager>() : nullptr;
	FPerkData PerkData;
	if (!PerkDataManager || !PerkDataManager->GetPerkData(PerkIndex, PerkData) || PerkData.Cooldown <= 0.0f)
	{
		UE_LOG(LogTemp, Warning, TEXT("[ProjectRWW][Perk] 쿨다운 실패 - 빈 슬롯이거나 쿨다운이 없는 퍽: %s"), *PerkIndex.ToString());
		return false;
	}

	UAbilitySystemComponent* ASC = GetOwnerAbilitySystem(*this);
	const FGameplayTag CooldownTag = GetCooldownTag(PerkSlot);
	if (!ASC || !CooldownTag.IsValid())
	{
		return false;
	}
	if (ASC->HasMatchingGameplayTag(CooldownTag))
	{
		UE_LOG(LogTemp, Warning, TEXT("[ProjectRWW][Perk] 쿨다운 실패 - 이미 도는 중: %s"), *GetPerkSlotName(PerkSlot));
		return false;
	}

	ApplyTimedTag(*ASC, CooldownTag, PerkData.Cooldown, false);

	UE_LOG(LogTemp, Log, TEXT("[ProjectRWW][Perk] 쿨다운 시작: %s %s %.1f초"),
		*GetPerkSlotName(PerkSlot), *PerkIndex.ToString(), PerkData.Cooldown);
	return true;
}

FGameplayTag UPerkLoadoutComponent::GetActiveTag(EPerkSlot PerkSlot)
{
	switch (PerkSlot)
	{
	case EPerkSlot::Active_1:
		return MainGameplayTags::State_PerkActive_Active_1.GetTag();
	case EPerkSlot::Passive_1:
		return MainGameplayTags::State_PerkActive_Passive_1.GetTag();
	case EPerkSlot::Passive_2:
		return MainGameplayTags::State_PerkActive_Passive_2.GetTag();
	}
	return FGameplayTag();
}

bool UPerkLoadoutComponent::ActivatePerk(EPerkSlot PerkSlot)
{
	if (!GetOwner() || !GetOwner()->HasAuthority())
	{
		return false;
	}

	const FName PerkIndex = GetEquippedPerk(PerkSlot);
	const UGameInstance* GameInstance = GetWorld() ? GetWorld()->GetGameInstance() : nullptr;
	const UPerkDataManager* PerkDataManager = GameInstance ? GameInstance->GetSubsystem<UPerkDataManager>() : nullptr;
	FPerkData PerkData;
	if (!PerkDataManager || !PerkDataManager->GetPerkData(PerkIndex, PerkData))
	{
		UE_LOG(LogTemp, Warning, TEXT("[ProjectRWW][Perk] 사용 실패 - 빈 슬롯: %s"), *GetPerkSlotName(PerkSlot));
		return false;
	}

	// 지속시간이 없는 퍽.
	if (PerkData.GetActiveDuration() <= 0.0f)
	{
		if (PerkData.Cooldown > 0.0f)
		{
			return StartPerkCooldown(PerkSlot);
		}

		// 쿨다운은 슬롯 단위라, 이전 퍽의 쿨다운이 남아 있으면 막는다.
		const UAbilitySystemComponent* OwnerASC = GetOwnerAbilitySystem(*this);
		if (!OwnerASC || OwnerASC->HasMatchingGameplayTag(GetCooldownTag(PerkSlot)))
		{
			UE_LOG(LogTemp, Warning, TEXT("[ProjectRWW][Perk] 사용 실패 - 쿨다운 중: %s"), *GetPerkSlotName(PerkSlot));
			return false;
		}

		Client_NotifyPerkTriggered(PerkSlot);
		UE_LOG(LogTemp, Log, TEXT("[ProjectRWW][Perk] 발동: %s %s"), *GetPerkSlotName(PerkSlot), *PerkIndex.ToString());
		return true;
	}

	UAbilitySystemComponent* ASC = GetOwnerAbilitySystem(*this);
	if (!ASC)
	{
		return false;
	}

	const FGameplayTag ActiveTag = GetActiveTag(PerkSlot);
	// 지금 걸려 있는 활성화 효과. 비어 있지 않으면 활성화 중이다.
	const TArray<FActiveGameplayEffectHandle> OldHandles = ASC->GetActiveEffects(
		FGameplayEffectQuery::MakeQuery_MatchAnyOwningTags(FGameplayTagContainer(ActiveTag)));
	const bool bRefresh = !OldHandles.IsEmpty();
	if (ASC->HasMatchingGameplayTag(GetCooldownTag(PerkSlot)) || (bRefresh && !PerkData.CanRefresh()))
	{
		UE_LOG(LogTemp, Warning, TEXT("[ProjectRWW][Perk] 사용 실패 - 활성화 중이거나 쿨다운 중: %s"), *GetPerkSlotName(PerkSlot));
		return false;
	}

	const FActiveGameplayEffectHandle Handle = ApplyTimedTag(*ASC, ActiveTag, PerkData.GetActiveDuration(), true);
	FOnActiveGameplayEffectRemoved_Info* RemovedDelegate = ASC->OnGameplayEffectRemoved_InfoDelegate(Handle);
	if (!RemovedDelegate)
	{
		return false;
	}
	// 끝날 때 퍽이 이미 해제됐을 수 있어 쿨다운 길이를 지금 넘겨 둔다.
	RemovedDelegate->AddUObject(this, &UPerkLoadoutComponent::HandleActiveEffectRemoved, PerkSlot, PerkData.Cooldown);

	// 새 효과를 먼저 걸고 이전 것을 지워서, 활성화 태그가 중간에 끊기지 않게 한다.
	for (const FActiveGameplayEffectHandle& OldHandle : OldHandles)
	{
		// 갱신은 활성화가 끝난 것이 아니므로, 쿨다운이 시작되지 않게 알림부터 해제한다.
		if (FOnActiveGameplayEffectRemoved_Info* OldDelegate = ASC->OnGameplayEffectRemoved_InfoDelegate(OldHandle))
		{
			OldDelegate->RemoveAll(this);
		}
		ASC->RemoveActiveGameplayEffect(OldHandle);
	}

	UE_LOG(LogTemp, Log, TEXT("[ProjectRWW][Perk] %s: %s %s %.1f초"), bRefresh ? TEXT("갱신") : TEXT("활성화"),
		*GetPerkSlotName(PerkSlot), *PerkIndex.ToString(), PerkData.GetActiveDuration());
	return true;
}

void UPerkLoadoutComponent::HandleActiveEffectRemoved(const FGameplayEffectRemovalInfo& RemovalInfo, EPerkSlot PerkSlot, float CooldownDuration)
{
	UAbilitySystemComponent* ASC = GetOwnerAbilitySystem(*this);
	if (!ASC || CooldownDuration <= 0.0f)
	{
		return;
	}
	ApplyTimedTag(*ASC, GetCooldownTag(PerkSlot), CooldownDuration, false);
	UE_LOG(LogTemp, Log, TEXT("[ProjectRWW][Perk] 활성화 종료, 쿨다운 시작: %s %.1f초"), *GetPerkSlotName(PerkSlot), CooldownDuration);
}

void UPerkLoadoutComponent::EndActivePerk(EPerkSlot PerkSlot)
{
	if (UAbilitySystemComponent* ASC = GetOwnerAbilitySystem(*this))
	{
		ASC->RemoveActiveEffectsWithGrantedTags(FGameplayTagContainer(GetActiveTag(PerkSlot)));
	}
}

void UPerkLoadoutComponent::RefreshActivePerkAbility()
{
	UAbilitySystemComponent* ASC = GetOwnerAbilitySystem(*this);
	if (!ASC || !GetOwner()->HasAuthority())
	{
		return;
	}

	if (ActivePerkAbilityHandle.IsValid())
	{
		ASC->ClearAbility(ActivePerkAbilityHandle);
		ActivePerkAbilityHandle = FGameplayAbilitySpecHandle();
	}

	const UGameInstance* GameInstance = GetWorld() ? GetWorld()->GetGameInstance() : nullptr;
	const UPerkDataManager* PerkDataManager = GameInstance ? GameInstance->GetSubsystem<UPerkDataManager>() : nullptr;
	FPerkData PerkData;
	if (!PerkDataManager || !PerkDataManager->GetPerkData(GetEquippedPerk(EPerkSlot::Active_1), PerkData) || PerkData.AbilityClass.IsNone())
	{
		return;
	}

	// skills.json과 같은 규칙: 클래스 이름으로 이 모듈의 C++ 클래스를 찾는다.
	UClass* AbilityClass = FindObject<UClass>(nullptr, *FString::Printf(TEXT("/Script/ProjectRWW.%s"), *PerkData.AbilityClass.ToString()));
	if (!AbilityClass || !AbilityClass->IsChildOf(UGameplayAbility::StaticClass()))
	{
		UE_LOG(LogTemp, Error, TEXT("[ProjectRWW][Perk] 어빌리티 클래스가 없음: %s"), *PerkData.AbilityClass.ToString());
		return;
	}

	FGameplayAbilitySpec Spec(AbilityClass, 1);
	Spec.GetDynamicSpecSourceTags().AddTag(MainGameplayTags::InputTag_Perk_Active_1.GetTag());
	ActivePerkAbilityHandle = ASC->GiveAbility(Spec);
}

void UPerkLoadoutComponent::Server_DebugEquipPerk_Implementation(EPerkSlot PerkSlot, FName PerkIndex)
{
#if !UE_BUILD_SHIPPING
	EquipPerk(PerkSlot, PerkIndex);
#endif
}

void UPerkLoadoutComponent::Server_DebugUnequipPerk_Implementation(EPerkSlot PerkSlot)
{
#if !UE_BUILD_SHIPPING
	UnequipPerk(PerkSlot);
#endif
}

void UPerkLoadoutComponent::Server_DebugUnlockPerk_Implementation(FName PerkIndex)
{
#if !UE_BUILD_SHIPPING
	const UGameInstance* GameInstance = GetWorld() ? GetWorld()->GetGameInstance() : nullptr;
	const UPerkDataManager* PerkDataManager = GameInstance ? GameInstance->GetSubsystem<UPerkDataManager>() : nullptr;
	FPerkData Data;
	// 없는 퍽, 처음부터 열린 퍽, 이미 해금한 퍽은 목록에 넣지 않는다(DB에 쓸데없는 값이 쌓이지 않게).
	if (!PerkDataManager || !PerkDataManager->GetPerkData(PerkIndex, Data) || !Data.Locked || OwnedPerks.Contains(PerkIndex))
	{
		UE_LOG(LogTemp, Warning, TEXT("[ProjectRWW][Perk] 해금할 수 없는 퍽(없음/이미 보유): %s"), *PerkIndex.ToString());
		return;
	}

	OwnedPerks.Add(PerkIndex);
	UE_LOG(LogTemp, Log, TEXT("[ProjectRWW][Perk] 해금: %s - %s"), *GetNameSafe(GetOwner()), *PerkIndex.ToString());
	OnPerkSlotsChanged.Broadcast(); // 컨트롤러가 받아서 DB에 저장한다
#endif
}

void UPerkLoadoutComponent::Server_DebugTriggerPerk_Implementation(EPerkSlot PerkSlot)
{
#if !UE_BUILD_SHIPPING
	ActivatePerk(PerkSlot);
#endif
}

void UPerkLoadoutComponent::Client_NotifyPerkTriggered_Implementation(EPerkSlot PerkSlot)
{
	++TriggerCounts.FindOrAdd(PerkSlot);
}

int32 UPerkLoadoutComponent::GetTriggerCount(EPerkSlot PerkSlot) const
{
	return TriggerCounts.FindRef(PerkSlot);
}

void UPerkLoadoutComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME_CONDITION(UPerkLoadoutComponent, PerkSlots, COND_OwnerOnly);
	DOREPLIFETIME_CONDITION(UPerkLoadoutComponent, OwnedPerks, COND_OwnerOnly);
}
