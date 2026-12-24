// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"

// 희귀도(티어)의 색과 이름 키. 정보 패널과 칸이 모두 여기서 받는다. 티어를 추가하면 이 파일만 고친다.
namespace RarityStyle
{
	// 모르는 희귀도나 빈 칸은 흰색.
	inline FLinearColor GetColor(FName RarityId)
	{
		if (RarityId == TEXT("Common"))
		{
			return FLinearColor::FromSRGBColor(FColor(176, 176, 176));
		}
		if (RarityId == TEXT("Rare"))
		{
			return FLinearColor::FromSRGBColor(FColor(59, 130, 246));
		}
		if (RarityId == TEXT("Epic"))
		{
			return FLinearColor::FromSRGBColor(FColor(168, 85, 247));
		}
		return FLinearColor::White;
	}

	// 정렬에 쓰는 순위. 높을수록 좋은 등급이고, 모르는 희귀도는 0.
	inline int32 GetRank(FName RarityId)
	{
		if (RarityId == TEXT("Common"))
		{
			return 1;
		}
		if (RarityId == TEXT("Rare"))
		{
			return 2;
		}
		if (RarityId == TEXT("Epic"))
		{
			return 3;
		}
		return 0;
	}

	// 문자열 표 ST_UI의 키. 모르는 희귀도는 nullptr.
	inline const TCHAR* GetNameKey(FName RarityId)
	{
		if (RarityId == TEXT("Common"))
		{
			return TEXT("Rarity.Common");
		}
		if (RarityId == TEXT("Rare"))
		{
			return TEXT("Rarity.Rare");
		}
		if (RarityId == TEXT("Epic"))
		{
			return TEXT("Rarity.Epic");
		}
		return nullptr;
	}
}
