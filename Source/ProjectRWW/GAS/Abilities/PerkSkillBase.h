// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Abilities/GameplayAbility.h"
#include "PerkSkillBase.generated.h"

struct FPerkData;

// 액티브 퍽 스킬의 공통 부분: 발동 조건, 쿨타임, 마나, 장착한 퍽 데이터 읽기.
// 수치(cooldown, manaCost, params)는 Active_1 칸에 장착한 퍽의 perks.json에서 읽는다.
// 자식은 ActivateAbility에서 CommitAbility를 부르고 자기 동작만 만든다.
UCLASS(Abstract)
class PROJECTRWW_API UGA_PerkSkillBase : public UGameplayAbility
{
	GENERATED_BODY()

public:
	UGA_PerkSkillBase();

	virtual bool CanActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayTagContainer* SourceTags = nullptr, const FGameplayTagContainer* TargetTags = nullptr,
		FGameplayTagContainer* OptionalRelevantTags = nullptr) const override;

	virtual const FGameplayTagContainer* GetCooldownTags() const override;
	virtual void ApplyCooldown(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo) const override;
	virtual bool CheckCost(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		FGameplayTagContainer* OptionalRelevantTags = nullptr) const override;
	virtual void ApplyCost(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo) const override;

protected:
	bool FindPerkData(const FGameplayAbilityActorInfo* ActorInfo, FPerkData& OutData) const;

private:
	FGameplayTagContainer CooldownTags;
};
