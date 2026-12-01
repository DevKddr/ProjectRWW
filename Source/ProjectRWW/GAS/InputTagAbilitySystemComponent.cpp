// Copyright Epic Games, Inc. All Rights Reserved.

#include "InputTagAbilitySystemComponent.h"
#include "Abilities/GameplayAbility.h"

void UInputTagAbilitySystemComponent::AbilityInputTagPressed(const FGameplayTag& InputTag)
{
	// 도는 중에 어빌리티 목록이 바뀌지 않게 잠근다.
	ABILITYLIST_SCOPE_LOCK();
	for (FGameplayAbilitySpec& Spec : ActivatableAbilities.Items)
	{
		if (!Spec.Ability || !Spec.GetDynamicSpecSourceTags().HasTagExact(InputTag))
		{
			continue;
		}
		Spec.InputPressed = true;
		if (Spec.IsActive())
		{
			AbilitySpecInputPressed(Spec);
			SendInputEvent(EAbilityGenericReplicatedEvent::InputPressed, Spec);
		}
		else
		{
			TryActivateAbility(Spec.Handle);
		}
	}
}

void UInputTagAbilitySystemComponent::AbilityInputTagReleased(const FGameplayTag& InputTag)
{
	ABILITYLIST_SCOPE_LOCK();
	for (FGameplayAbilitySpec& Spec : ActivatableAbilities.Items)
	{
		if (!Spec.Ability || !Spec.GetDynamicSpecSourceTags().HasTagExact(InputTag))
		{
			continue;
		}
		Spec.InputPressed = false;
		if (Spec.IsActive())
		{
			AbilitySpecInputReleased(Spec);
			SendInputEvent(EAbilityGenericReplicatedEvent::InputReleased, Spec);
		}
	}
}

void UInputTagAbilitySystemComponent::SendInputEvent(EAbilityGenericReplicatedEvent::Type EventType, const FGameplayAbilitySpec& Spec)
{
	const TArray<UGameplayAbility*> Instances = Spec.GetAbilityInstances();
	if (!Instances.IsEmpty())
	{
		InvokeReplicatedEvent(EventType, Spec.Handle, Instances.Last()->GetCurrentActivationInfo().GetActivationPredictionKey());
	}
}
