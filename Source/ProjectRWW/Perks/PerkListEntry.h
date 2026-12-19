// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "PerkListEntry.generated.h"

class UTexture2D;

// 장비 화면 목록의 퍽 하나의 상태. 서버의 장착 검사(UPerkLoadoutComponent::EquipPerk)와 같은 규칙으로 계산한다.
UENUM(BlueprintType)
enum class EPerkEntryState : uint8
{
	Available,          // 선택한 칸에 장착할 수 있다
	Equipped,           // 선택한 칸에 장착 중(다시 누르면 해제)
	EquippedElsewhere,  // 다른 패시브 칸에 장착 중
	TooExpensive,       // 장착하면 포인트 한도를 넘는다
	Locked              // 보유하지 않았다(아직 쓰지 않는다. 퍽 지급을 만들 때 사용)
};

// 블루프린트가 항목 위젯에 그대로 표시만 하면 되도록 C++가 완성해서 주는 값.
USTRUCT(BlueprintType)
struct FPerkListEntry
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Perk")
	FName Index;                                          // 예: "PP_2"

	UPROPERTY(BlueprintReadOnly, Category = "Perk")
	FText Name;                                           // 예: "강화 체력" (ST_Perks에서 읽음)

	UPROPERTY(BlueprintReadOnly, Category = "Perk")
	FText Description;

	UPROPERTY(BlueprintReadOnly, Category = "Perk")
	TObjectPtr<UTexture2D> Icon = nullptr;

	UPROPERTY(BlueprintReadOnly, Category = "Perk")
	FLinearColor IconColor = FLinearColor::White;

	UPROPERTY(BlueprintReadOnly, Category = "Perk")
	int32 EquipCost = 0;                                  // 예: 3

	// 선택한 칸을 바꿀 때 쓸 수 있는 남은 포인트. "포인트가 부족합니다 (남은 N)"의 N.
	UPROPERTY(BlueprintReadOnly, Category = "Perk")
	int32 RemainingPoints = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Perk")
	EPerkEntryState State = EPerkEntryState::Available;
};
