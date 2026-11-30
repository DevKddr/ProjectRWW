// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "SkillData.generated.h"

// skills.json의 항목 하나와 1:1 대응. 스킬 수치는 아이템이나 주/보조 칸과 상관없이 스킬마다 한 번만 둔다.
USTRUCT(BlueprintType)
struct FSkillData
{
	GENERATED_BODY()

	// 스킬 클래스 이름(예: "GA_ItemSkill_I_1_Primary").
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skill")
	FName SkillName;

	// 정보 패널의 효과 설명. 문자열 표 ST_Skills의 키(skills.json의 "skillDescriptionKey").
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skill")
	FName SkillDescriptionKey;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skill")
	float Cooldown = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skill")
	float ManaCost = 0.0f;

	// 스킬을 쓴 뒤 다른 스킬을 막는 시간(초). 사용 애니메이션 재생 시간으로도 쓴다.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skill")
	float CastTime = 0.0f;

	// 홀드형 스킬만 쓴다. Hold는 최대 유지 시간, Charge는 풀 충전 시간, Cast는 발동까지 눌러야 하는 시간.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skill")
	float HoldTime = 0.0f;

	// Hold 스킬이 효과를 반복하는 간격(초). 0이면 틱 없이 시작/종료만 동작한다.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skill")
	float TickInterval = 0.0f;

	// 스킬마다 다른 효과 수치(이름 -> 값). 스킬 클래스가 이름으로 읽는다.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skill")
	TMap<FName, float> Params;
};
