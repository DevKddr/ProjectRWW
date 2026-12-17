// Copyright Epic Games, Inc. All Rights Reserved.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerState.h"
#include "AbilitySystemInterface.h"
#include "MainPlayerState.generated.h"

class UAbilitySystemComponent;
class UMainAttributeSet;

UCLASS()
class PROJECTRWW_API AMainPlayerState : public APlayerState, public IAbilitySystemInterface
{
	GENERATED_BODY()

public:
	AMainPlayerState();

	virtual UAbilitySystemComponent* GetAbilitySystemComponent() const override { return AbilitySystemComponent; }

	UFUNCTION(BlueprintPure, Category = "GAS")
	UMainAttributeSet* GetMainAttributeSet() const { return AttributeSet; }

	// 리스폰/회복용. JSON을 읽지 않고, 현재 GAS 최대치(걸려 있는 효과 반영)로 체력과 마나를 채우고
	// 남은 보호막을 지운다. 첫 스폰과 매 리스폰마다 AMainCharacter::PossessedBy()가 호출한다.
	// 서버에서만 호출되어야 한다.
	void RefillStatsToFull();

protected:
	virtual void BeginPlay() override;

	// 접속할 때 한 번만 호출한다(BeginPlay). PlayerBaseStat.json 값을 속성의 기본값으로 넣는다.
	// 퍽/버프 효과가 걸리기 전에 한 번만 해야 한다 - 효과가 걸린 뒤에 부르면 Init이 계산 결과를 덮어쓴다.
	void InitBaseStats();

	// 상시 회복 GameplayEffect(Health/Mana) 2개를 건다. raid 동안 딱 한 번만 호출되어야
	// 한다 - 두 번 부르면 회복 이펙트가 중복으로 쌓여 회복 속도가 배로 늘어난다.
	void SetupRegenEffects();

	UPROPERTY(VisibleAnywhere, Category = "GAS")
	TObjectPtr<UAbilitySystemComponent> AbilitySystemComponent;

	UPROPERTY(VisibleAnywhere, Category = "GAS")
	TObjectPtr<UMainAttributeSet> AttributeSet;
};
