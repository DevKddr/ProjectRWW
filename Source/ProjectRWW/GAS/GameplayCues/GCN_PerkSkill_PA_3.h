// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameplayCueNotify_BurstLatent.h"
#include "GCN_PerkSkill_PA_3.generated.h"

class UMaterialInstanceDynamic;
class UMaterialInterface;
class UPostProcessComponent;

// PA_3 탐지 파장. 스킬을 쓴 사람의 화면에서만 포스트 프로세스를 켜고 Radius를 키운다.
// 범위는 어빌리티가 RawMagnitude로 보낸다. BP 자식은 태그와 ScanMaterial만 지정한다.
UCLASS(Abstract)
class PROJECTRWW_API AGCN_PerkSkill_PA_3 : public AGameplayCueNotify_BurstLatent
{
	GENERATED_BODY()

public:
	AGCN_PerkSkill_PA_3();

	virtual void Tick(float DeltaSeconds) override;

protected:
	virtual bool OnExecute_Implementation(AActor* Target, const FGameplayCueParameters& Parameters) override;
	virtual bool Recycle() override;

	// 파장 머티리얼 (MI_PulseScan)
	UPROPERTY(EditDefaultsOnly, Category = "Scan")
	TObjectPtr<UMaterialInterface> ScanMaterial;

private:
	UPROPERTY()
	TObjectPtr<UPostProcessComponent> PostProcess;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> ScanMID;

	float CurrentRadius = 0.0f;
	float EndRadius = 0.0f;
};
