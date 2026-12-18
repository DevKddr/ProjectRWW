// Copyright Epic Games, Inc. All Rights Reserved.

#include "PerkDataManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "JsonObjectConverter.h"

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
	for (const FPerkData& Entry : Parsed)
	{
		PerkMap.Add(Entry.Index, Entry);
	}
	return true;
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
