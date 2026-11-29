// Copyright Epic Games, Inc. All Rights Reserved.

#include "ShieldSystem.h"
#include "AbilitySystemComponent.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "GAS/MainAttributeSet.h"
#include "GAS/MainGameplayTags.h"
#include "GAS/GameplayEffects/GE_Shield.h"

namespace
{
	struct FShieldEntry
	{
		FActiveGameplayEffectHandle Handle;
		float Amount = 0.0f;
		float Remaining = 0.0f; // 남은 시간(초). 깎는 순서를 정하는 기준.
	};

	// 걸려 있는 보호막을 깎는 순서(곧 만료되는 것부터)로 모은다.
	TArray<FShieldEntry> CollectShields(const UAbilitySystemComponent& ASC)
	{
		TArray<FShieldEntry> Entries;
		const UWorld* World = ASC.GetWorld();
		const float Now = World ? static_cast<float>(World->GetTimeSeconds()) : 0.0f;
		const FGameplayEffectQuery Query = FGameplayEffectQuery::MakeQuery_MatchAnyEffectTags(
			FGameplayTagContainer(MainGameplayTags::Effect_Shield.GetTag()));

		for (const FActiveGameplayEffectHandle& Handle : ASC.GetActiveEffects(Query))
		{
			if (const FActiveGameplayEffect* Effect = ASC.GetActiveGameplayEffect(Handle))
			{
				FShieldEntry& Entry = Entries.AddDefaulted_GetRef();
				Entry.Handle = Handle;
				Entry.Amount = Effect->Spec.GetSetByCallerMagnitude(MainGameplayTags::Data_Shield_Amount.GetTag(), false);
				// 영구 효과의 남은 시간은 -1로 나오므로, 가장 큰 값으로 바꿔 마지막에 깎는다.
				Entry.Remaining = Effect->GetDuration() == FGameplayEffectConstants::INFINITE_DURATION
					? TNumericLimits<float>::Max() : Effect->GetTimeRemaining(Now);
			}
		}

		Entries.StableSort([](const FShieldEntry& A, const FShieldEntry& B) { return A.Remaining < B.Remaining; });
		return Entries;
	}
}

void ShieldSystem::Grant(UAbilitySystemComponent& ASC, float Amount, float Duration)
{
	if (Amount <= 0.0f || !ASC.IsOwnerActorAuthoritative())
	{
		return;
	}

	const TSubclassOf<UGameplayEffect> EffectClass = Duration > 0.0f
		? UGE_ShieldTimed::StaticClass() : UGE_Shield::StaticClass();
	FGameplayEffectSpecHandle Spec = ASC.MakeOutgoingSpec(EffectClass, 1.0f, ASC.MakeEffectContext());
	Spec.Data->SetSetByCallerMagnitude(MainGameplayTags::Data_Shield_Amount.GetTag(), Amount);
	if (Duration > 0.0f)
	{
		Spec.Data->SetSetByCallerMagnitude(MainGameplayTags::Data_Shield_Duration.GetTag(), Duration);
	}
	Spec.Data->AddDynamicAssetTag(MainGameplayTags::Effect_Shield.GetTag());
	Spec.Data->AddDynamicAssetTag(MainGameplayTags::Effect_ClearOnDeath.GetTag());
	ASC.ApplyGameplayEffectSpecToSelf(*Spec.Data);

	float Total = 0.0f;
	for (const FShieldEntry& Entry : CollectShields(ASC))
	{
		Total += Entry.Amount;
	}
	const float Excess = Total - ASC.GetNumericAttribute(UMainAttributeSet::GetMaxShieldAttribute());
	if (Excess > 0.0f)
	{
		Consume(ASC, Excess);
	}

	if (AActor* OwnerActor = ASC.GetOwnerActor())
	{
		OwnerActor->ForceNetUpdate();
	}
}

float ShieldSystem::Consume(UAbilitySystemComponent& ASC, float Amount)
{
	float Left = Amount;
	for (const FShieldEntry& Entry : CollectShields(ASC))
	{
		if (Left <= 0.0f)
		{
			break;
		}

		const float Taken = FMath::Min(Entry.Amount, Left);
		Left -= Taken;

		const float NewAmount = Entry.Amount - Taken;
		if (NewAmount > KINDA_SMALL_NUMBER)
		{
			ASC.UpdateActiveGameplayEffectSetByCallerMagnitude(Entry.Handle, MainGameplayTags::Data_Shield_Amount.GetTag(), NewAmount);
		}
		else
		{
			ASC.RemoveActiveGameplayEffect(Entry.Handle);
		}
	}
	return Amount - Left;
}
