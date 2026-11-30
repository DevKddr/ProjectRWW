// Copyright Epic Games, Inc. All Rights Reserved.

#include "SkillDataManager.h"
#include "GAS/Abilities/MainGameplayAbility.h"
#include "JsonObjectConverter.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

void USkillDataManager::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	if (LoadSkills())
	{
		UE_LOG(LogTemp, Log, TEXT("[SkillDataManager] 로드 완료: 스킬 %d개"), SkillMap.Num());
	}
	else
	{
		UE_LOG(LogTemp, Error, TEXT("[SkillDataManager] 데이터 로드 실패"));
	}
}

void USkillDataManager::Deinitialize()
{
	SkillMap.Empty();
	Super::Deinitialize();
}

bool USkillDataManager::LoadSkills()
{
	const FString FullPath = FPaths::Combine(FPaths::ProjectContentDir(), TEXT("Data/output/skills.json"));
	FString JsonString;
	if (!FFileHelper::LoadFileToString(JsonString, *FullPath))
	{
		UE_LOG(LogTemp, Error, TEXT("[SkillDataManager] 파일 없음: %s"), *FullPath);
		return false;
	}

	TArray<FSkillData> Parsed;
	if (!FJsonObjectConverter::JsonArrayStringToUStruct(JsonString, &Parsed, 0, 0))
	{
		UE_LOG(LogTemp, Error, TEXT("[SkillDataManager] skills.json 파싱 실패"));
		return false;
	}

	SkillMap.Empty();
	for (const FSkillData& Entry : Parsed)
	{
		if (SkillMap.Contains(Entry.SkillName))
		{
			UE_LOG(LogTemp, Warning, TEXT("[SkillDataManager] 스킬 이름 중복(뒤의 것을 사용): %s"), *Entry.SkillName.ToString());
		}
		SkillMap.Add(Entry.SkillName, Entry);
	}
	return true;
}

const FSkillData* USkillDataManager::FindSkill(FName SkillName) const
{
	return SkillMap.Find(SkillName);
}

UClass* USkillDataManager::FindSkillClass(FName SkillName) const
{
	if (SkillName.IsNone())
	{
		return nullptr;
	}

	if (!SkillMap.Contains(SkillName))
	{
		UE_LOG(LogTemp, Error, TEXT("[SkillDataManager] skills.json에 없는 스킬: %s"), *SkillName.ToString());
		return nullptr;
	}

	UClass* SkillClass = FindObject<UClass>(nullptr, *FString::Printf(TEXT("/Script/ProjectRWW.%s"), *SkillName.ToString()));
	if (!SkillClass || !SkillClass->IsChildOf(UMainGameplayAbility::StaticClass()))
	{
		UE_LOG(LogTemp, Error, TEXT("[SkillDataManager] 스킬 클래스가 없음: %s"), *SkillName.ToString());
		return nullptr;
	}
	return SkillClass;
}

FText USkillDataManager::GetSkillDescriptionText(FName SkillName) const
{
	const FSkillData* Skill = FindSkill(SkillName);
	if (!Skill || Skill->SkillDescriptionKey.IsNone())
	{
		return FText::GetEmpty();
	}

	const FText Pattern = FText::FromStringTable(FName(TEXT("/Game/Core/Text/ST_Skills.ST_Skills")),
		Skill->SkillDescriptionKey.ToString(), EStringTableLoadingPolicy::FindOrFullyLoad);

	TMap<FName, float> Values = Skill->Params;
	Values.Add(FName(TEXT("Cooldown")), Skill->Cooldown);
	Values.Add(FName(TEXT("ManaCost")), Skill->ManaCost);
	Values.Add(FName(TEXT("CastTime")), Skill->CastTime);
	Values.Add(FName(TEXT("HoldTime")), Skill->HoldTime);
	Values.Add(FName(TEXT("TickInterval")), Skill->TickInterval);

	// 문장에 적힌 이름을 기준으로 값을 찾는다. FText의 이름은 대소문자를 구분하는데, 패키지 빌드의 FName은
	// 대소문자를 보존하지 않을 수 있어 Params의 키를 그대로 문장에 넘기지 않는다.
	TArray<FString> ParameterNames;
	FText::GetFormatPatternParameters(Pattern, ParameterNames);

	FFormatNamedArguments Arguments;
	for (const FString& Name : ParameterNames)
	{
		if (const float* Value = Values.Find(FName(*Name)))
		{
			Arguments.Add(Name, FText::AsNumber(*Value));
		}
		else
		{
			UE_LOG(LogTemp, Warning, TEXT("[SkillDataManager] %s 설명의 {%s}에 넣을 값이 없음"), *SkillName.ToString(), *Name);
		}
	}
	return FText::Format(Pattern, Arguments);
}
