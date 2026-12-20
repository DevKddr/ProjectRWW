// Copyright Epic Games, Inc. All Rights Reserved.

#include "LootRegion.h"
#include "LootTableManager.h"
#include "Components/BoxComponent.h"
#include "Components/TextRenderComponent.h"

ALootRegion::ALootRegion()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = false;
	// 서버가 스폰 위치/테이블을 정하는 데이터일 뿐이라 클라이언트에는 필요 없다.
	bNetLoadOnClient = false;

#if WITH_EDITORONLY_DATA
	// World Partition 맵에서 서버는 플레이어(스트리밍 소스)가 없는 레이드 시작 시점에 스폰을 끝내므로,
	// 공간 로딩 액터면 이 데이터가 아직 로드되지 않아 스폰이 0개가 된다. 항상 로드되게 한다.
	bIsSpatiallyLoaded = false;
#endif

	Volume = CreateDefaultSubobject<UBoxComponent>(TEXT("Volume"));
	SetRootComponent(Volume);
	Volume->InitBoxExtent(FVector(500.0, 500.0, 200.0));
	// 포함 여부는 수학으로만 검사한다. 콜리전을 켜면 오버랩 비용만 생긴다.
	Volume->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Volume->SetGenerateOverlapEvents(false);
	// 에디터에서 지역 크기가 보이도록 선을 그리되 게임 화면에는 안 나오게 한다.
	Volume->SetHiddenInGame(true);
	Volume->ShapeColor = FColor(255, 170, 0);
	Volume->SetLineThickness(12.f);

#if WITH_EDITORONLY_DATA
	Label = CreateEditorOnlyDefaultSubobject<UTextRenderComponent>(TEXT("Label"));
	if (Label)
	{
		Label->SetupAttachment(Volume);
		Label->SetUsingAbsoluteScale(true);      // 박스 스케일에 글자가 찌그러지지 않게
		Label->SetUsingAbsoluteRotation(true);
		Label->SetWorldRotation(FRotator(90.f, 180.f, 0.f));   // 위에서 내려다볼 때 읽히도록 눕힌다
		Label->SetHorizontalAlignment(EHTA_Center);
		Label->SetVerticalAlignment(EVRTA_TextCenter);
		Label->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Label->SetHiddenInGame(true);
	}
#endif
}

void ALootRegion::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);

#if WITH_EDITORONLY_DATA
	// 같은 RegionId는 항상 같은 색, 다른 지역은 색상(Hue)이 달라진다.
	const FName Id = GetEffectiveRegionId();
	const uint8 Hue = static_cast<uint8>(FCrc::StrCrc32(*Id.ToString().ToLower()) % 256);
	const FColor Color = FLinearColor::MakeFromHSV8(Hue, 230, 255).ToFColor(true);
	Volume->ShapeColor = Color;
	Volume->MarkRenderStateDirty();

	if (Label)
	{
		const FVector Extent = Volume->GetUnscaledBoxExtent();
		const FVector Scaled = Volume->GetScaledBoxExtent();
		Label->SetRelativeLocation(FVector(0.0, 0.0, Extent.Z + 5.0));
		Label->SetWorldSize(FMath::Clamp(static_cast<float>(FMath::Min(Scaled.X, Scaled.Y)) * 0.25f, 60.f, 800.f));
		Label->SetTextRenderColor(Color);
		Label->SetText(FText::FromString(FString::Printf(TEXT("%s (P%d)"), *Id.ToString(), Priority)));
	}
#endif
}

FName ALootRegion::GetEffectiveRegionId() const
{
	return RegionId.IsNone() ? ULootTableManager::DefaultRegionId : RegionId;
}

bool ALootRegion::ContainsPoint(const FVector& WorldPoint) const
{
	// 회전만 되돌린 로컬 좌표(스케일 미적용)를 스케일 반영된 반치수와 비교한다.
	const FVector Local = Volume->GetComponentTransform().InverseTransformPositionNoScale(WorldPoint);
	const FVector Extent = Volume->GetScaledBoxExtent();
	return FMath::Abs(Local.X) <= Extent.X
		&& FMath::Abs(Local.Y) <= Extent.Y
		&& FMath::Abs(Local.Z) <= Extent.Z;
}

double ALootRegion::GetVolume() const
{
	const FVector Extent = Volume->GetScaledBoxExtent();
	return 8.0 * Extent.X * Extent.Y * Extent.Z;
}
