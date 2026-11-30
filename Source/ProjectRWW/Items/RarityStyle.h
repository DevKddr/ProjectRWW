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
