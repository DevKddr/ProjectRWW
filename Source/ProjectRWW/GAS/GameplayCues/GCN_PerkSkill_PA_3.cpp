// Copyright Epic Games, Inc. All Rights Reserved.

#include "GCN_PerkSkill_PA_3.h"
#include "Components/PostProcessComponent.h"
#include "GAS/Abilities/PerkSkill_PA_3.h"
#include "GameFramework/Pawn.h"
#include "Materials/MaterialInstanceDynamic.h"

AGCN_PerkSkill_PA_3::AGCN_PerkSkill_PA_3()
{
	PostProcess = CreateDefaultSubobject<UPostProcessComponent>(TEXT("PostProcess"));
	PostProcess->SetupAttachment(RootComponent);
	// 위치와 상관없이 화면 전체에 적용한다. 쓸 때만 켠다.
	PostProcess->bUnbound = true;
	PostProcess->bEnabled = false;
}

bool AGCN_PerkSkill_PA_3::OnExecute_Implementation(AActor* Target, const FGameplayCueParameters& Parameters)
{
	// 부모가 BP에 넣은 소리 같은 한 번짜리 연출을 재생한다.
	Super::OnExecute_Implementation(Target, Parameters);

	// 큐는 모든 클라이언트에 오지만, 파장은 자기가 조종하는 캐릭터가 쓴 것만 보여 준다.
	const APawn* Pawn = Cast<APawn>(Target);
	if (!Pawn || !Pawn->IsLocallyControlled() || !ScanMaterial)
	{
		GameplayCueFinishedCallback();
		return false;
	}

	if (!ScanMID)
	{
		ScanMID = UMaterialInstanceDynamic::Create(ScanMaterial, this);
		PostProcess->Settings.WeightedBlendables.Array.Add(FWeightedBlendable(1.0f, ScanMID));
	}

	// 범위보다 조금 더 키워 잔상이 서서히 사라지게 한다. 붉은 표시 시점도 같은 값을 쓴다.
	CurrentRadius = 0.0f;
	EndRadius = Parameters.RawMagnitude * UGA_PerkSkill_PA_3::WaveReachScale;

	// 중심은 쓴 순간의 위치에 고정한다. 캐릭터를 따라오지 않는다.
	ScanMID->SetVectorParameterValue(TEXT("Origin"), FLinearColor(Target->GetActorLocation()));
	ScanMID->SetScalarParameterValue(TEXT("MaxRadius"), Parameters.RawMagnitude);
	ScanMID->SetScalarParameterValue(TEXT("Radius"), CurrentRadius);

	// 큐 액터가 숨김 상태면 엔진이 포스트 프로세스도 끈 것으로 본다.
	SetActorHiddenInGame(false);
	PostProcess->bEnabled = true;
	SetActorTickEnabled(true);
	return false;
}

void AGCN_PerkSkill_PA_3::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	// 초당 EndRadius만큼 키운다. 범위가 달라져도 항상 1초에 끝난다.
	CurrentRadius += EndRadius * DeltaSeconds;
	if (!ScanMID || CurrentRadius >= EndRadius)
	{
		GameplayCueFinishedCallback();
		return;
	}
	ScanMID->SetScalarParameterValue(TEXT("Radius"), CurrentRadius);
}

bool AGCN_PerkSkill_PA_3::Recycle()
{
	// 큐 액터는 파괴되지 않고 재사용되므로 화면 효과와 Tick을 직접 끈다.
	SetActorTickEnabled(false);
	if (PostProcess)
	{
		PostProcess->bEnabled = false;
	}
	return Super::Recycle();
}
