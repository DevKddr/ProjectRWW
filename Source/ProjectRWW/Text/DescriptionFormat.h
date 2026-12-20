// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"

// 데이터 설명 문장의 {이름}을 수치로 채운다. 스킬·퍽 설명이 같이 쓴다.
namespace DescriptionFormat
{
	// 이름 뒤에 _Pct((값-1)×100), _M(값÷100), _Abs(부호 뺀 값)를 붙이면 바꾼 값을 넣는다.
	FText Format(const FText& Pattern, const TMap<FName, float>& Values, const FString& OwnerName);
}
