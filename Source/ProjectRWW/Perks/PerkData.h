// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "PerkData.generated.h"

UENUM(BlueprintType)
enum class EPerkType : uint8
{
	// JSON에서 type을 빠뜨리면 이 값이 된다. 어떤 슬롯에도 장착되지 않는다.
	None,
	Active,
	Passive
};

// perks.json 각 항목과 1:1 대응.
USTRUCT(BlueprintType)
struct FPerkData
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Perk")
	FName Index;

	UPROPERTY(BlueprintReadOnly, Category = "Perk")
	EPerkType Type = EPerkType::None;

	// 이름/설명의 문자열 테이블 키. 화면 표시를 만들 때 사용한다.
	UPROPERTY(BlueprintReadOnly, Category = "Perk")
	FName NameKey;

	UPROPERTY(BlueprintReadOnly, Category = "Perk")
	FName DescriptionKey;

	UPROPERTY(BlueprintReadOnly, Category = "Perk")
	FSoftObjectPath IconPath;

	// 칸 바탕, 바깥 게이지, 발동 효과에 쓰는 색("#RRGGBB"). 비어 있으면 위젯의 기본색을 쓴다.
	UPROPERTY(BlueprintReadOnly, Category = "Perk")
	FString IconColor;

	UPROPERTY(BlueprintReadOnly, Category = "Perk")
	float Cooldown = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "Perk")
	float ManaCost = 0.0f;

	// 장착에 드는 포인트. 장착한 퍽의 합계가 플레이어 한도(PerkCostLimit)를 넘으면 장착할 수 없다.
	UPROPERTY(BlueprintReadOnly, Category = "Perk")
	int32 EquipCost = 0;

	// true면 해금해야 장착할 수 있다(JSON 키 "locked", 빠뜨리면 처음부터 보유).
	// JSON 변환기가 이름으로 키를 찾으므로 b 접두사를 붙이지 않는다(WeaponData의 CanReload와 같은 방식).
	UPROPERTY(BlueprintReadOnly, Category = "Perk")
	bool Locked = false;

	// 액티브 칸에 장착하면 지급하는 C++ 어빌리티 클래스 이름(U 접두사 없이). 비어 있으면 지급하지 않는다.
	UPROPERTY(BlueprintReadOnly, Category = "Perk")
	FName AbilityClass;

	// 퍽마다 다른 밸런스 수치(이름 -> 값). TryGetParam으로 읽는다.
	UPROPERTY(BlueprintReadOnly, Category = "Perk")
	TMap<FName, float> Params;

	// 활성화 지속시간(초). 0이면 한 번 쓰고 바로 쿨다운인 퍽이다.
	float GetActiveDuration() const
	{
		const float* Found = Params.Find(TEXT("Duration"));
		return Found ? *Found : 0.0f;
	}

	// 활성화 중에 다시 사용하면 지속시간을 처음부터 다시 시작하는 퍽인지.
	bool CanRefresh() const
	{
		const float* Found = Params.Find(TEXT("RefreshOnReuse"));
		return Found && *Found > 0.0f;
	}

	// 수치를 이름으로 읽는다. 없으면 오타를 바로 찾도록 로그를 남기고 false를 돌려준다(OutValue는 그대로).
	bool TryGetParam(FName ParamName, float& OutValue) const
	{
		if (const float* Found = Params.Find(ParamName))
		{
			OutValue = *Found;
			return true;
		}
		UE_LOG(LogTemp, Warning, TEXT("[ProjectRWW][Perk] %s: 수치 '%s'가 없음"), *Index.ToString(), *ParamName.ToString());
		return false;
	}
};
