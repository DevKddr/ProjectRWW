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

private:
	bool LoadPerks();

	TMap<FName, FPerkData> PerkMap;
};
