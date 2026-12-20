// Copyright Epic Games, Inc. All Rights Reserved.

#include "Text/DescriptionFormat.h"

namespace DescriptionFormat
{
	FText Format(const FText& Pattern, const TMap<FName, float>& Values, const FString& OwnerName)
	{
		// 문장에 적힌 이름을 기준으로 값을 찾는다. FText의 이름은 대소문자를 구분하는데, 패키지 빌드의 FName은
		// 대소문자를 보존하지 않을 수 있어 Values의 키를 그대로 문장에 넘기지 않는다.
		TArray<FString> ParameterNames;
		FText::GetFormatPatternParameters(Pattern, ParameterNames);

		FFormatNamedArguments Arguments;
		for (const FString& Name : ParameterNames)
		{
			// 데이터는 배율(1.2)·cm·음수로 저장되므로 문장에 쓰기 좋은 형태로 바꾸는 접미사를 받는다.
			FString BaseName = Name;
			enum class EConversion { None, Percent, Meter, Absolute };
			EConversion Conversion = EConversion::None;
			if (Name.EndsWith(TEXT("_Pct")))      { Conversion = EConversion::Percent;  BaseName = Name.LeftChop(4); }
			else if (Name.EndsWith(TEXT("_Abs"))) { Conversion = EConversion::Absolute; BaseName = Name.LeftChop(4); }
			else if (Name.EndsWith(TEXT("_M")))   { Conversion = EConversion::Meter;    BaseName = Name.LeftChop(2); }

			const float* Value = Values.Find(FName(*BaseName));
			if (!Value)
			{
				UE_LOG(LogTemp, Warning, TEXT("[DescriptionFormat] %s 설명의 {%s}에 넣을 값이 없음"), *OwnerName, *Name);
				continue;
			}

			float Shown = *Value;
			switch (Conversion)
			{
			case EConversion::Percent:  Shown = (Shown - 1.0f) * 100.0f; break;
			case EConversion::Meter:    Shown = Shown / 100.0f; break;
			case EConversion::Absolute: Shown = FMath::Abs(Shown); break;
			default: break;
			}
			Arguments.Add(Name, FText::AsNumber(Shown));
		}
		return FText::Format(Pattern, Arguments);
	}
}
