// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "SkillData.h"
#include "SkillDataManager.generated.h"

// skills.json 전용 매니저. 스킬 수치를 이름으로 찾고, 이름에 해당하는 어빌리티 클래스를 돌려준다.
UCLASS()
class PROJECTRWW_API USkillDataManager : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	// 등록된 스킬의 수치. 없으면 nullptr.
	const FSkillData* FindSkill(FName SkillName) const;

	// 아이템에 붙일 어빌리티 클래스. 이름이 비어 있으면 nullptr(스킬 없음).
	// 등록되지 않았거나 클래스가 없으면 오류 로그를 남기고 nullptr.
	UClass* FindSkillClass(FName SkillName) const;

	// 효과 설명. 문장의 {HealAmount} 같은 자리를 이 스킬의 수치로 채운다. 키가 없으면 빈 글자.
	FText GetSkillDescriptionText(FName SkillName) const;

private:
	bool LoadSkills();

	TMap<FName, FSkillData> SkillMap;
};
