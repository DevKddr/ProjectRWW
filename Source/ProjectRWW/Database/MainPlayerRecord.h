// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "MainPlayerRecord.generated.h"

USTRUCT(BlueprintType)
struct FMainPlayerRecord
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly)
	FString PlayerID;

	// 화면에 표시되는 닉네임. PlayerID(식별자)와 분리되어 있어, 나중에 PlayerID가
	// 사용자 입력이 아닌 값(예: Steam UniqueId)으로 바뀌어도 이 필드는 그대로 쓸 수 있다.
	UPROPERTY(BlueprintReadOnly)
	FString PlayerName;

	UPROPERTY(BlueprintReadOnly)
	int32 KillCount = 0;

	UPROPERTY(BlueprintReadOnly)
	int32 DeathCount = 0;

	// 플레이어 개인 재화. 킬 보상 등으로 늘어나고 사망/탈출과 상관없이 유지된다.
	UPROPERTY(BlueprintReadOnly)
	int32 Credit = 0;

	// 아이템 스키마는 인벤토리 서브프로젝트에서 확정 전까지 JSON 문자열로만 다룬다.
	UPROPERTY(BlueprintReadOnly)
	FString Inventory = TEXT("[]");

	// 로비 창고 슬롯 배열을 직렬화한 문자열. Inventory와 동일한 포맷(위치 기반, ItemIndex만).
	UPROPERTY(BlueprintReadOnly)
	FString Storage = TEXT("[]");

	// 지금 창고 등급. storage_tiers.json에서 이 값으로 가로/세로 칸 수를 조회한다.
	UPROPERTY(BlueprintReadOnly)
	int32 StorageTier = 0;

	// 장착한 퍽을 직렬화한 문자열. 해석은 UPerkLoadoutComponent가 한다.
	UPROPERTY(BlueprintReadOnly)
	FString PerkSlots = TEXT("{}");

	// 해금한 퍽 번호의 JSON 배열. 해석은 UPerkLoadoutComponent가 한다.
	UPROPERTY(BlueprintReadOnly)
	FString OwnedPerks = TEXT("[]");
};
