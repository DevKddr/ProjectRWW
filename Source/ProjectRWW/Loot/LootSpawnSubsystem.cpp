// Copyright Epic Games, Inc. All Rights Reserved.

#include "LootSpawnSubsystem.h"
#include "LootRegion.h"
#include "LootSpawnPoint.h"
#include "LootSettings.h"
#include "LootTableManager.h"
#include "Items/ItemPickupActor.h"
#include "Engine/World.h"
#include "Engine/GameInstance.h"
#include "Engine/HitResult.h"
#include "GameFramework/Pawn.h"
#include "Components/MeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Math/RotationMatrix.h"
#include "CollisionQueryParams.h"
#include "EngineUtils.h"
#include "HAL/IConsoleManager.h"

namespace
{
	// 콘솔 명령은 현재 월드의 서브시스템에 전달만 한다.
	void RespawnCommand(UWorld* World)
	{
		if (World)
		{
			if (ULootSpawnSubsystem* Subsystem = World->GetSubsystem<ULootSpawnSubsystem>())
			{
				Subsystem->RespawnAll();
			}
		}
	}

	void DumpCommand(UWorld* World)
	{
		if (World)
		{
			if (const ULootSpawnSubsystem* Subsystem = World->GetSubsystem<ULootSpawnSubsystem>())
			{
				Subsystem->DumpStats();
			}
		}
	}

	FAutoConsoleCommandWithWorld GLootRespawnCommand(
		TEXT("rww.Loot.Respawn"),
		TEXT("서버에서 루트 픽업을 모두 지우고 스폰 포인트 기준으로 다시 스폰한다."),
		FConsoleCommandWithWorldDelegate::CreateStatic(&RespawnCommand));

	FAutoConsoleCommandWithWorld GLootDumpCommand(
		TEXT("rww.Loot.Dump"),
		TEXT("루트 스폰 결과(지역별 포인트 수/스폰 수)를 로그로 출력한다."),
		FConsoleCommandWithWorldDelegate::CreateStatic(&DumpCommand));
}

bool ULootSpawnSubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
	if (!Super::ShouldCreateSubsystem(Outer))
	{
		return false;
	}
	// 에디터 프리뷰/에셋 에디터 월드에서는 만들지 않는다. 네트워크 모드는 이 시점에 확정이 안 될 수 있어서
	// 클라이언트 제외는 OnWorldBeginPlay에서 한다.
	const UWorld* World = Cast<UWorld>(Outer);
	return World && World->IsGameWorld();
}

void ULootSpawnSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);

	if (InWorld.GetNetMode() == NM_Client)
	{
		return;
	}
	SpawnAll();
}

void ULootSpawnSubsystem::Deinitialize()
{
	SpawnedPickups.Empty();
	Stats.Empty();
	Super::Deinitialize();
}

void ULootSpawnSubsystem::RespawnAll()
{
	UWorld* World = GetWorld();
	if (!World || World->GetNetMode() == NM_Client)
	{
		return;
	}
	ClearSpawned();
	SpawnAll();
}

void ULootSpawnSubsystem::ClearSpawned()
{
	for (const TWeakObjectPtr<AItemPickupActor>& Pickup : SpawnedPickups)
	{
		if (Pickup.IsValid())
		{
			Pickup->Destroy();
		}
	}
	SpawnedPickups.Empty();
	Stats.Empty();
}

void ULootSpawnSubsystem::SpawnAll()
{
	UWorld* World = GetWorld();
	UGameInstance* GameInstance = World ? World->GetGameInstance() : nullptr;
	ULootTableManager* TableMgr = GameInstance ? GameInstance->GetSubsystem<ULootTableManager>() : nullptr;
	if (!TableMgr || !TableMgr->IsDataLoaded())
	{
		UE_LOG(LogTemp, Warning, TEXT("[LootSpawn] 루트 테이블 데이터가 없어 스폰하지 않음"));
		return;
	}

	TArray<ALootRegion*> Regions;
	for (TActorIterator<ALootRegion> It(World); It; ++It)
	{
		Regions.Add(*It);
	}

	Stats.Empty();
	int32 TotalPoints = 0;
	int32 TotalSpawned = 0;

	for (TActorIterator<ALootSpawnPoint> It(World); It; ++It)
	{
		const ALootSpawnPoint* Point = *It;
		if (!Point->bEnabled)
		{
			continue;
		}
		++TotalPoints;

		// 포인트의 TableOverride가 유효하면 지역보다 우선한다. 없는 이름이면 경고하고 지역을 따른다.
		FName TableId = NAME_None;
		float SpawnChance = 1.f;
		FName RegionUsed = ULootTableManager::DefaultRegionId;

		if (!Point->TableOverride.IsNone() && TableMgr->HasTable(Point->TableOverride))
		{
			TableId = Point->TableOverride;
			RegionUsed = FName(*FString::Printf(TEXT("Override:%s"), *Point->TableOverride.ToString()));
		}
		else
		{
			if (!Point->TableOverride.IsNone())
			{
				UE_LOG(LogTemp, Warning, TEXT("[LootSpawn] %s: TableOverride '%s'이(가) loot_tables.json에 없어 지역을 따름"),
					*Point->GetName(), *Point->TableOverride.ToString());
			}

			const FName RegionId = FindRegionIdForPoint(Point->GetActorLocation(), Regions);
			if (!TableMgr->ResolveRegion(RegionId, RegionUsed, TableId, SpawnChance))
			{
				UE_LOG(LogTemp, Error, TEXT("[LootSpawn] %s: Default 지역 데이터가 없어 건너뜀"), *Point->GetName());
				continue;
			}
		}

		FRegionStats& RegionStats = Stats.FindOrAdd(RegionUsed);
		++RegionStats.Points;

		if (SpawnChance < 1.f && FMath::FRand() > SpawnChance)
		{
			continue;
		}

		FName ItemIndex;
		if (!TableMgr->DrawItem(TableId, ItemIndex))
		{
			continue;
		}

		UClass* PickupClass = ResolvePickupClass(ItemIndex);
		if (!PickupClass)
		{
			continue;
		}

		if (SpawnPickup(PickupClass, ItemIndex, Point->GetActorTransform()))
		{
			++RegionStats.Spawned;
			++TotalSpawned;
		}
	}

	UE_LOG(LogTemp, Log, TEXT("[LootSpawn] 스폰 완료: 포인트 %d개 중 픽업 %d개 (지역 볼륨 %d개)"), TotalPoints, TotalSpawned, Regions.Num());
	DumpStats();
}

FName ULootSpawnSubsystem::FindRegionIdForPoint(const FVector& Location, const TArray<ALootRegion*>& Regions) const
{
	const ALootRegion* Best = nullptr;
	for (const ALootRegion* Region : Regions)
	{
		if (!Region->ContainsPoint(Location))
		{
			continue;
		}
		// 겹치면 Priority가 높은 쪽, 같으면 부피가 작은(더 구체적인) 쪽.
		if (!Best
			|| Region->Priority > Best->Priority
			|| (Region->Priority == Best->Priority && Region->GetVolume() < Best->GetVolume()))
		{
			Best = Region;
		}
	}

	// 어느 지역에도 안 들어 있으면 None -> ResolveRegion이 Default로 처리한다.
	return Best ? Best->GetEffectiveRegionId() : NAME_None;
}

UClass* ULootSpawnSubsystem::ResolvePickupClass(FName ItemIndex)
{
	const ULootSettings* Settings = GetDefault<ULootSettings>();
	if (const TSoftClassPtr<AItemPickupActor>* Mapped = Settings->PickupClassByItem.Find(ItemIndex))
	{
		if (UClass* Loaded = Mapped->LoadSynchronous())
		{
			return Loaded;
		}
	}
	if (UClass* Fallback = Settings->DefaultPickupClass.LoadSynchronous())
	{
		return Fallback;
	}

	if (!WarnedMissingPickupClass.Contains(ItemIndex))
	{
		WarnedMissingPickupClass.Add(ItemIndex);
		UE_LOG(LogTemp, Warning, TEXT("[LootSpawn] 아이템 '%s'의 픽업 BP가 없어 스폰하지 못함 (Project Settings > ProjectRWW Loot Settings)"), *ItemIndex.ToString());
	}
	return nullptr;
}

bool ULootSpawnSubsystem::DropPickup(const APawn& Dropper, FName ItemIndex, int32 CurrentAmmo)
{
	UClass* PickupClass = ResolvePickupClass(ItemIndex);
	if (!PickupClass)
	{
		return false;
	}

	// 앞쪽 1m. 벽이 가로막으면 벽 앞에서 멈춘다.
	constexpr double DropDistance = 100.0;
	constexpr double WallGap = 20.0;
	const FRotator Facing(0.0, Dropper.GetActorRotation().Yaw, 0.0);
	const FVector Start = Dropper.GetActorLocation();
	FVector End = Start + Facing.Vector() * DropDistance;

	FCollisionQueryParams Params(SCENE_QUERY_STAT(LootDropTrace), false, &Dropper);
	TArray<AActor*> AttachedActors;
	Dropper.GetAttachedActors(AttachedActors, true, true);
	Params.AddIgnoredActors(AttachedActors);
	FHitResult Hit;
	if (GetWorld()->LineTraceSingleByChannel(Hit, Start, End, ECC_Visibility, Params))
	{
		End = Start + Facing.Vector() * FMath::Max(0.0, Hit.Distance - WallGap);
	}

	// 바닥은 SpawnPickup의 트레이스가 찾는다. 트레이스 시작점이 낮을 수 있어 캐릭터 중심 높이에서 넘긴다.
	return SpawnPickup(PickupClass, ItemIndex, FTransform(Facing, End), CurrentAmmo) != nullptr;
}

AItemPickupActor* ULootSpawnSubsystem::SpawnPickup(UClass* PickupClass, FName ItemIndex, const FTransform& PointTransform, int32 CurrentAmmo)
{
	UWorld* World = GetWorld();
	const ULootSettings* Settings = GetDefault<ULootSettings>();

	FVector Location = PointTransform.GetLocation();
	FQuat Rotation = PointTransform.GetRotation();
	FVector Up = FVector::UpVector;
	FVector GroundPoint = Location;
	bool bGrounded = false;

	// 1차 보정: 라인 트레이스로 바닥 위치/기울기를 구한다. 못 맞추면 포인트 위치를 그대로 쓴다.
	if (Settings->bSnapToGround)
	{
		FHitResult Hit;
		if (TraceGround(Location, Hit))
		{
			bGrounded = true;
			GroundPoint = Hit.ImpactPoint;
			Location = GroundPoint;

			if (Settings->bAlignToSurfaceNormal)
			{
				// 너무 가파른 면(벽 등)에서는 기울이지 않는다: 법선의 Z가 허용 각도의 cos 이상일 때만.
				const double MinNormalZ = FMath::Cos(FMath::DegreesToRadians(static_cast<double>(Settings->MaxAlignSlopeDegrees)));
				if (Hit.ImpactNormal.Z >= MinNormalZ)
				{
					Up = Hit.ImpactNormal.GetSafeNormal();
					Rotation = FRotationMatrix::MakeFromZX(Up, Rotation.GetForwardVector()).ToQuat();
				}
			}
		}
		else
		{
			UE_LOG(LogTemp, Warning, TEXT("[LootSpawn] 아이템 '%s': 바닥 트레이스 실패(%.0f 위 ~ %.0f 아래) - 포인트 위치를 그대로 사용 (%s)"),
				*ItemIndex.ToString(), Settings->GroundTraceUp, Settings->GroundTraceDown, *Location.ToCompactString());
		}
	}

	// 위치와 회전만 쓰고 스케일은 1로 둔다 - 포인트의 스케일이 픽업 판정 구에 영향을 주지 않게.
	const FTransform SpawnTransform(Rotation, Location, FVector::OneVector);

	// Deferred로 만들어서 BeginPlay/최초 리플리케이션 전에 ItemIndex를 채운다.
	AItemPickupActor* Pickup = World->SpawnActorDeferred<AItemPickupActor>(
		PickupClass, SpawnTransform, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (!Pickup)
	{
		return nullptr;
	}

	Pickup->ItemIndex = ItemIndex;
	Pickup->CurrentAmmo = CurrentAmmo;
	Pickup->FinishSpawning(SpawnTransform);

	// 2차 보정: BP 컴포넌트(메시)가 만들어진 뒤라야 바운드를 알 수 있어서 FinishSpawning 이후에 한다.
	// 같은 프레임, 최초 리플리케이션 전이므로 클라이언트에는 보정된 위치가 처음부터 전달된다.
	if (bGrounded && Settings->bAdjustByMeshBounds)
	{
		AdjustToMeshBounds(Pickup, GroundPoint, Up);
	}

	SpawnedPickups.Add(Pickup);
	return Pickup;
}

bool ULootSpawnSubsystem::TraceGround(const FVector& PointLocation, FHitResult& OutHit) const
{
	const UWorld* World = GetWorld();
	if (!World)
	{
		return false;
	}

	const ULootSettings* Settings = GetDefault<ULootSettings>();
	const FVector Start = PointLocation + FVector::UpVector * Settings->GroundTraceUp;
	const FVector End = PointLocation - FVector::UpVector * Settings->GroundTraceDown;

	// 복잡한 콜리전(삼각형)으로 맞춰야 울퉁불퉁한 바닥에서도 정확하다. 레이드 시작 시 1회라 비용은 문제 없다.
	FCollisionQueryParams Params(SCENE_QUERY_STAT(LootGroundTrace), /*bInTraceComplex=*/true);
	for (const TWeakObjectPtr<AItemPickupActor>& Other : SpawnedPickups)
	{
		if (Other.IsValid())
		{
			Params.AddIgnoredActor(Other.Get()); // 다른 픽업 위에 얹히지 않게
		}
	}

	// 시작점이 이미 지오메트리 안(bStartPenetrating)이면 ImpactPoint를 믿을 수 없으므로 실패로 본다.
	return World->LineTraceSingleByChannel(OutHit, Start, End, Settings->GroundTraceChannel.GetValue(), Params)
		&& !OutHit.bStartPenetrating;
}

void ULootSpawnSubsystem::AdjustToMeshBounds(AItemPickupActor* Pickup, const FVector& GroundPoint, const FVector& Up) const
{
	const ULootSettings* Settings = GetDefault<ULootSettings>();

	// 보이는 메시(Static/Skeletal)의 로컬 박스 8꼭짓점을 월드로 옮겨, Up 방향으로 가장 낮은 점을 찾는다.
	// 월드 AABB 대신 회전이 반영된 꼭짓점을 쓰므로 법선에 맞춰 기울어진 픽업에서도 정확하다.
	// 판정 구(PickupSphere)는 메시가 아니라서 자동으로 제외된다.
	double LowestHeight = TNumericLimits<double>::Max();
	bool bFoundMesh = false;

	TInlineComponentArray<UMeshComponent*> MeshComponents;
	Pickup->GetComponents<UMeshComponent>(MeshComponents);
	for (const UMeshComponent* Mesh : MeshComponents)
	{
		if (!Mesh || !Mesh->IsVisible() || Mesh->bHiddenInGame)
		{
			continue;
		}
		if (const UStaticMeshComponent* StaticMeshComp = Cast<UStaticMeshComponent>(Mesh))
		{
			if (!StaticMeshComp->GetStaticMesh())
			{
				continue;
			}
		}

		const FBoxSphereBounds LocalBounds = Mesh->CalcBounds(FTransform::Identity);
		const FTransform& LocalToWorld = Mesh->GetComponentTransform();
		for (int32 Corner = 0; Corner < 8; ++Corner)
		{
			const FVector Sign((Corner & 1) ? 1.0 : -1.0, (Corner & 2) ? 1.0 : -1.0, (Corner & 4) ? 1.0 : -1.0);
			const FVector WorldCorner = LocalToWorld.TransformPosition(LocalBounds.Origin + LocalBounds.BoxExtent * Sign);
			LowestHeight = FMath::Min(LowestHeight, FVector::DotProduct(WorldCorner - GroundPoint, Up));
			bFoundMesh = true;
		}
	}

	if (!bFoundMesh)
	{
		UE_LOG(LogTemp, Warning, TEXT("[LootSpawn] %s: 보이는 메시가 없어 바운드 보정을 건너뜀"), *Pickup->GetName());
		return;
	}

	// LowestHeight < 0 이면 바닥에 파묻혀 있고, > 0 이면 떠 있다. Clearance만큼 띄운 위치로 맞춘다.
	const double Correction = FMath::Clamp(
		static_cast<double>(Settings->GroundClearance) - LowestHeight,
		-static_cast<double>(Settings->MaxBoundsCorrection),
		static_cast<double>(Settings->MaxBoundsCorrection));
	if (!FMath::IsNearlyZero(Correction, 0.01))
	{
		Pickup->AddActorWorldOffset(Up * Correction);
	}
}

void ULootSpawnSubsystem::DumpStats() const
{
	for (const TPair<FName, FRegionStats>& Pair : Stats)
	{
		UE_LOG(LogTemp, Log, TEXT("[LootSpawn]   지역 %-24s 포인트 %3d / 스폰 %3d"), *Pair.Key.ToString(), Pair.Value.Points, Pair.Value.Spawned);
	}
}
