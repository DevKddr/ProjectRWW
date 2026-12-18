// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "Engine/EngineTypes.h"
#include "Items/ItemPickupActor.h"
#include "LootSettings.generated.h"

// 루트 스폰 시스템이 "어떤 아이템을 어떤 픽업 BP로 월드에 만들지" 고르는 설정.
// Project Settings > ProjectRWW Loot Settings 에서 편집한다(Config/DefaultGame.ini에 저장됨).
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "ProjectRWW Loot Settings"))
class PROJECTRWW_API ULootSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	// 아이템 Index -> 그 아이템을 바닥에 놓을 때 쓰는 픽업 BP(메시/판정 구가 설정된 BP_Pickup_xxx).
	// 아이템마다 BP를 만드는 기존 방식을 그대로 쓰기 위한 매핑이다.
	UPROPERTY(Config, EditAnywhere, Category = "Loot")
	TMap<FName, TSoftClassPtr<AItemPickupActor>> PickupClassByItem;

	// 위 매핑에 없는 아이템에 쓸 픽업 BP. 비워 두면 매핑이 없는 아이템은 스폰하지 않고 경고만 남긴다.
	// 주의: 이 BP에는 아이템별 메시가 없으므로 임시 표시용(예: 상자 모양)으로만 쓸 것.
	UPROPERTY(Config, EditAnywhere, Category = "Loot")
	TSoftClassPtr<AItemPickupActor> DefaultPickupClass;

	// ---- 바닥 스냅 ----
	// 1차: 스폰 포인트 위에서 아래로 라인 트레이스를 쏴서 닿은 지점으로 픽업을 옮긴다.
	// 2차: 스폰한 픽업의 메시 바운드로 최저점을 구해, 메시가 바닥에 파묻히거나 떠 있지 않게 보정한다.

	// 끄면 포인트 위치/회전을 그대로 쓴다(기존 동작).
	UPROPERTY(Config, EditAnywhere, Category = "Loot|Ground")
	bool bSnapToGround = true;

	// 트레이스 시작점: 포인트에서 위로 이만큼(cm). 너무 크면 천장에 먼저 맞을 수 있다.
	UPROPERTY(Config, EditAnywhere, Category = "Loot|Ground", meta = (EditCondition = "bSnapToGround", ClampMin = "0"))
	float GroundTraceUp = 50.f;

	// 트레이스 끝점: 포인트에서 아래로 이만큼(cm). 바닥에 닿지 못하면 포인트 위치를 그대로 쓴다.
	UPROPERTY(Config, EditAnywhere, Category = "Loot|Ground", meta = (EditCondition = "bSnapToGround", ClampMin = "0"))
	float GroundTraceDown = 300.f;

	// 바닥으로 취급할 트레이스 채널. 픽업 메시는 콜리전이 없으므로 보통 Visibility면 된다.
	UPROPERTY(Config, EditAnywhere, Category = "Loot|Ground", meta = (EditCondition = "bSnapToGround"))
	TEnumAsByte<ECollisionChannel> GroundTraceChannel = ECC_Visibility;

	// 켜면 바닥 법선에 맞춰 픽업을 기울인다(yaw는 포인트 방향 유지).
	UPROPERTY(Config, EditAnywhere, Category = "Loot|Ground", meta = (EditCondition = "bSnapToGround"))
	bool bAlignToSurfaceNormal = true;

	// 이 각도(도)보다 가파른 면에서는 기울이지 않고 똑바로 세운다.
	UPROPERTY(Config, EditAnywhere, Category = "Loot|Ground", meta = (EditCondition = "bSnapToGround && bAlignToSurfaceNormal", ClampMin = "0", ClampMax = "90"))
	float MaxAlignSlopeDegrees = 35.f;

	// 2차 보정을 켠다. 메시의 최저점이 바닥에 닿도록 액터를 위/아래로 옮긴다.
	UPROPERTY(Config, EditAnywhere, Category = "Loot|Ground", meta = (EditCondition = "bSnapToGround"))
	bool bAdjustByMeshBounds = true;

	// 메시 최저점과 바닥 사이에 둘 간격(cm). Z-파이팅 방지용으로 아주 작게 띄운다.
	UPROPERTY(Config, EditAnywhere, Category = "Loot|Ground", meta = (EditCondition = "bSnapToGround && bAdjustByMeshBounds", ClampMin = "0"))
	float GroundClearance = 0.5f;

	// 2차 보정으로 한 번에 옮길 수 있는 최대 거리(cm). 메시 바운드가 비정상적으로 클 때의 안전장치.
	UPROPERTY(Config, EditAnywhere, Category = "Loot|Ground", meta = (EditCondition = "bSnapToGround && bAdjustByMeshBounds", ClampMin = "0"))
	float MaxBoundsCorrection = 100.f;
};
