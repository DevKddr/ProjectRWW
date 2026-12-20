// Copyright Epic Games, Inc. All Rights Reserved.

#include "PerkDataManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "JsonObjectConverter.h"
#include "Text/DescriptionFormat.h"

// 주의: Dashboard 에셋 수집 경로(Content/Core/*, Content/UI/*) 안에 두어야 한다(ST_Items와 같은 폴더).
const FName UPerkDataManager::PerkStringTableId = TEXT("/Game/Core/Text/ST_Perks.ST_Perks");

void UPerkDataManager::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	if (!LoadPerks())
	{
		UE_LOG(LogTemp, Error, TEXT("[PerkDataManager] 데이터 로드 실패"));
		return;
	}
	UE_LOG(LogTemp, Log, TEXT("[PerkDataManager] 로드 완료: 퍽 %d개"), PerkMap.Num());
}

bool UPerkDataManager::LoadPerks()
{
	const FString FullPath = FPaths::Combine(FPaths::ProjectContentDir(), TEXT("Data/output/perks.json"));
	FString JsonString;
	if (!FFileHelper::LoadFileToString(JsonString, *FullPath))
	{
		UE_LOG(LogTemp, Error, TEXT("[PerkDataManager] 파일 없음: %s"), *FullPath);
		return false;
	}

	TArray<FPerkData> Parsed;
	if (!FJsonObjectConverter::JsonArrayStringToUStruct(JsonString, &Parsed, 0, 0))
	{
		UE_LOG(LogTemp, Error, TEXT("[PerkDataManager] perks.json 파싱 실패"));
		return false;
	}

	PerkMap.Empty();
	PerkOrder.Empty();
	for (const FPerkData& Entry : Parsed)
	{
		PerkMap.Add(Entry.Index, Entry);
		PerkOrder.Add(Entry.Index);
	}
	return true;
}

FText UPerkDataManager::GetPerkNameText(FName Index) const
{
	const FPerkData* Found = PerkMap.Find(Index);
	if (!Found || Found->NameKey.IsNone())
	{
		return FText::GetEmpty();
	}
	// FindOrFullyLoad: 기본 정책은 문자열 표를 비동기로 로드하고 그 전엔 "<MISSING STRING TABLE ENTRY>"를 돌려준다.
	// 목록을 처음 그릴 때부터 올바른 문장이 나오도록 동기 로드한다(ItemDataManager와 같은 방식).
	return FText::FromStringTable(PerkStringTableId, Found->NameKey.ToString(), EStringTableLoadingPolicy::FindOrFullyLoad);
}

FText UPerkDataManager::GetPerkDescriptionText(FName Index) const
{
	const FPerkData* Found = PerkMap.Find(Index);
	if (!Found || Found->DescriptionKey.IsNone())
	{
		return FText::GetEmpty();
	}
	const FText Pattern = FText::FromStringTable(PerkStringTableId, Found->DescriptionKey.ToString(), EStringTableLoadingPolicy::FindOrFullyLoad);

	TMap<FName, float> Values = Found->Params;
	Values.Add(FName(TEXT("Cooldown")), Found->Cooldown);
	Values.Add(FName(TEXT("ManaCost")), Found->ManaCost);
	return DescriptionFormat::Format(Pattern, Values, Index.ToString());
}

void UPerkDataManager::GetPerksOfType(EPerkType Type, TArray<FPerkData>& OutPerks) const
{
	for (const FName& Index : PerkOrder)
	{
		const FPerkData* Found = PerkMap.Find(Index);
		if (Found && Found->Type == Type)
		{
			OutPerks.Add(*Found);
		}
	}
}

bool UPerkDataManager::GetPerkData(FName Index, FPerkData& OutData) const
{
	if (const FPerkData* Found = PerkMap.Find(Index))
	{
		OutData = *Found;
		return true;
	}
	return false;
}

bool UPerkDataManager::TryGetPerkParam(FName PerkIndex, FName ParamName, float& OutValue) const
{
	// GetPerkData처럼 구조체를 복사하지 않고 맵에서 바로 읽는다(피해를 받을 때마다 불리는 경로라서).
	const FPerkData* Found = PerkMap.Find(PerkIndex);
	return Found && Found->TryGetParam(ParamName, OutValue);
}
