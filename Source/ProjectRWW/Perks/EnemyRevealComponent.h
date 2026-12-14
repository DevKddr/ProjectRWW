// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "EnemyRevealComponent.generated.h"

class UMaterialInterface;

// 지정한 대상을 내 화면에서만 잠깐 붉게(벽 너머까지) 보여 준다. 누구를 왜 보여 주는지는 모른다.
UCLASS()
class PROJECTRWW_API UEnemyRevealComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UEnemyRevealComponent();

	// 서버에서 부른다. Viewer의 화면에 Target을 Delay초 뒤부터 Duration초 동안 보여 준다.
	static void RevealTo(AActor* Viewer, AActor* Target, float Delay, float Duration);

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

protected:
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	UPROPERTY(EditDefaultsOnly, Category = "Reveal")
	TObjectPtr<UMaterialInterface> RevealMaterial;

private:
	UFUNCTION(Client, Reliable)
	void Client_Reveal(AActor* Target, float Delay, float Duration);

	struct FRevealEntry
	{
		TWeakObjectPtr<AActor> Target;
		double StartTime = 0.0;
		double EndTime = 0.0;	};
	TArray<FRevealEntry> Entries;

	static void SetHighlighted(AActor& Target, bool bOn);
	void SetScreenEffect(bool bOn) const;
};
