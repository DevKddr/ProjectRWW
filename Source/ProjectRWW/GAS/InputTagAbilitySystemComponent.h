// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "AbilitySystemComponent.h"
#include "InputTagAbilitySystemComponent.generated.h"

// 입력 번호(InputID) 대신 태그로 어빌리티에 키 입력을 전달한다. 번호 방식(아이템 스킬)도 그대로 동작한다.
UCLASS()
class PROJECTRWW_API UInputTagAbilitySystemComponent : public UAbilitySystemComponent
{
	GENERATED_BODY()

public:
	// 부여할 때 이 태그를 얹은 어빌리티에 누름/뗌을 알린다. 꺼져 있으면 누를 때 발동한다.
	void AbilityInputTagPressed(const FGameplayTag& InputTag);
	void AbilityInputTagReleased(const FGameplayTag& InputTag);

private:
	// 누름/뗌을 기다리는 어빌리티 태스크에 알린다(엔진의 AbilityLocalInputPressed와 같은 방식).
	void SendInputEvent(EAbilityGenericReplicatedEvent::Type EventType, const FGameplayAbilitySpec& Spec);
};
