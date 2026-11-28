// Copyright Epic Games, Inc. All Rights Reserved.

#include "PerkLoadoutComponent.h"
#include "PerkDataManager.h"
#include "Database/MainPlayerRecord.h"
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
}

UPerkLoadoutComponent::UPerkLoadoutComponent()
{
	SetIsReplicatedByDefault(true);
}

void UPerkLoadoutComponent::LoadFromRecord(const FMainPlayerRecord& Record)
{
	DeserializePerkSlots(Record.PerkSlots, PerkSlots);

	UE_LOG(LogTemp, Log, TEXT("[ProjectRWW][Perk] 로드: %s - [%s]"), *Record.PlayerID, *DescribePerkSlots(PerkSlots));
}

void UPerkLoadoutComponent::WriteToRecord(FMainPlayerRecord& Record) const
{
	Record.PerkSlots = SerializePerkSlots(PerkSlots);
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

	FPerkSlotEntry* Entry = PerkSlots.FindByPredicate([PerkSlot](const FPerkSlotEntry& Candidate) { return Candidate.Slot == PerkSlot; });
	if (!Entry)
	{
		Entry = &PerkSlots.AddDefaulted_GetRef();
		Entry->Slot = PerkSlot;
	}
	Entry->PerkIndex = PerkIndex;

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

	UE_LOG(LogTemp, Log, TEXT("[ProjectRWW][Perk] 해제: %s - [%s]"), *GetNameSafe(GetOwner()), *DescribePerkSlots(PerkSlots));
	OnPerkSlotsChanged.Broadcast();
	return true;
}

FName UPerkLoadoutComponent::GetEquippedPerk(EPerkSlot PerkSlot) const
{
	const FPerkSlotEntry* Entry = PerkSlots.FindByPredicate([PerkSlot](const FPerkSlotEntry& Candidate) { return Candidate.Slot == PerkSlot; });
	return Entry ? Entry->PerkIndex : FName();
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

void UPerkLoadoutComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME_CONDITION(UPerkLoadoutComponent, PerkSlots, COND_OwnerOnly);
}
