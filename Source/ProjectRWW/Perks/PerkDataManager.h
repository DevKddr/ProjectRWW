// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "PerkData.h"
#include "PerkDataManager.generated.h"

// perks.json 전용 매니저. 서버와 클라이언트 모두에서 읽는다(클라이언트는 나중에 UI 표시용).
UCLASS()
class PROJECTRWW_API UPerkDataManager : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;

	UFUNCTION(BlueprintCallable, Category = "PerkData")
	bool GetPerkData(FName Index, FPerkData& OutData) const;

	// 퍽의 수치 하나를 이름으로 읽는다. 퍽이 없거나 수치 이름이 없으면 false(수치 이름이 없을 때의 로그는 TryGetParam이 남긴다).
	bool TryGetPerkParam(FName PerkIndex, FName ParamName, float& OutValue) const;

	// 퍽 이름/설명. 문장은 ST_Perks 문자열 표에서 현재 언어로 읽는다. 퍽이 없거나 키가 비어 있으면 빈 텍스트.
	FText GetPerkNameText(FName Index) const;
	FText GetPerkDescriptionText(FName Index) const;

	// 한 종류(액티브/패시브)의 퍽을 perks.json에 적힌 순서대로 돌려준다(TMap은 순서가 없어 PerkOrder를 따로 둔다).
	void GetPerksOfType(EPerkType Type, TArray<FPerkData>& OutPerks) const;

	// 퍽 이름/설명이 들어 있는 문자열 표 에셋 경로(ST_Perks.csv를 가져와서 만든다).
	static const FName PerkStringTableId;

private:
	bool LoadPerks();

	TMap<FName, FPerkData> PerkMap;
	TArray<FName> PerkOrder;   // perks.json에 적힌 순서
};
