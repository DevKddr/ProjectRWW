// Copyright Epic Games, Inc. All Rights Reserved.
#include "MainAttributeSet.h"
#include "Net/UnrealNetwork.h"
#include "GameplayEffectExtension.h"
#include "MainGameplayTags.h"
#include "ShieldSystem.h"

UMainAttributeSet::UMainAttributeSet()
{
	// 곱셈 효과가 걸려도 0이 되지 않도록 기본값은 1.0이다(어트리뷰트 기본값은 0).
	InitFireRateMultiplier(1.0f);
}

void UMainAttributeSet::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME_CONDITION_NOTIFY(UMainAttributeSet, Health, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UMainAttributeSet, MaxHealth, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UMainAttributeSet, Shield, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UMainAttributeSet, MaxShield, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UMainAttributeSet, Mana, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UMainAttributeSet, MaxMana, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UMainAttributeSet, WalkSpeed, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UMainAttributeSet, RunSpeed, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UMainAttributeSet, JumpPower, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UMainAttributeSet, FireRateMultiplier, COND_None, REPNOTIFY_Always);
}

void UMainAttributeSet::PreAttributeChange(const FGameplayAttribute& Attribute, float& NewValue)
{
	Super::PreAttributeChange(Attribute, NewValue);

	// 클라이언트가 예측으로 먼저 적용한 회복/소모는 PostGameplayEffectExecute를 거치지 않는다.
	// 값이 바뀌기 직전인 여기서 잘라야, 화면의 체력이 잠깐 최대치를 넘었다가 줄어드는 일이 없다.
	// 최대값이 아직 복제되지 않은(0) 동안에는 자르지 않는다. 자르면 값이 0이 된다.
	if (Attribute == GetHealthAttribute() && GetMaxHealth() > 0.0f)
	{
		NewValue = FMath::Clamp(NewValue, 0.0f, GetMaxHealth());
	}
	else if (Attribute == GetManaAttribute() && GetMaxMana() > 0.0f)
	{
		NewValue = FMath::Clamp(NewValue, 0.0f, GetMaxMana());
	}
}

void UMainAttributeSet::PostGameplayEffectExecute(const FGameplayEffectModCallbackData& Data)
{
	Super::PostGameplayEffectExecute(Data);

	if (Data.EvaluatedData.Attribute == GetDamageAttribute())
	{
		const float LocalDamage = GetDamage();
		SetDamage(0.0f);

		if (LocalDamage > 0.0f)
		{
			// 보호막이 먼저 흡수하고, 남은 피해만 체력에 들어간다.
			UAbilitySystemComponent* ShieldASC = GetOwningAbilitySystemComponent();
			const float Absorbed = ShieldASC ? ShieldSystem::Consume(*ShieldASC, LocalDamage) : 0.0f;

			const float NewHealth = FMath::Clamp(GetHealth() - (LocalDamage - Absorbed), 0.0f, GetMaxHealth());
			SetHealth(NewHealth);

			// 체력이 바뀌면 소유자(PlayerState)를 바로 복제 대상으로 올린다 - 복제 빈도 설정을 기다리지 않는다.
			if (AActor* OwnerActor = Data.Target.GetOwnerActor())
			{
				OwnerActor->ForceNetUpdate();
			}

			if (NewHealth <= 0.0f)
			{
				const FGameplayEffectContextHandle Context = Data.EffectSpec.GetEffectContext();
				AController* Killer = Cast<AController>(Context.GetInstigator());
				AActor* Avatar = GetOwningAbilitySystemComponent() ? GetOwningAbilitySystemComponent()->GetAvatarActor() : nullptr;

				// 사망 시점에 남아있는 임시 효과(회복 지연 태그, 향후 버프/디버프 등)를
				// 전부 정리한다 - 태그 자체로 "정리 대상"만 표시하므로, 새 임시 효과를
				// 추가할 때 이 코드를 다시 건드릴 필요가 없다.
				if (UAbilitySystemComponent* ASC = GetOwningAbilitySystemComponent())
				{
					ASC->RemoveActiveEffectsWithTags(FGameplayTagContainer(MainGameplayTags::Effect_ClearOnDeath.GetTag()));
				}

				OnDeath.Broadcast(Avatar, Killer);
			}
		}
	}
	else if (Data.EvaluatedData.Attribute == GetHealthAttribute())
	{
		SetHealth(FMath::Clamp(GetHealth(), 0.0f, GetMaxHealth()));

		// 회복(자연 회복, 아이템 스킬 등 GameplayEffect로 체력이 오르는 모든 경로)도 여기를 지나므로
		// 헬퍼 함수 없이 이 한 곳에서 바로 복제 대상으로 올린다.
		if (AActor* OwnerActor = Data.Target.GetOwnerActor())
		{
			OwnerActor->ForceNetUpdate();
		}
	}
	else if (Data.EvaluatedData.Attribute == GetManaAttribute())
	{
		SetMana(FMath::Clamp(GetMana(), 0.0f, GetMaxMana()));

		// 마나도 같은 이유 - 홀드형 스킬이 틱마다 마나를 깎아도 HUD가 바로 따라오게 한다.
		if (AActor* OwnerActor = Data.Target.GetOwnerActor())
		{
			OwnerActor->ForceNetUpdate();
		}
	}
}

void UMainAttributeSet::OnRep_Health(const FGameplayAttributeData& OldValue)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UMainAttributeSet, Health, OldValue);
}
void UMainAttributeSet::OnRep_MaxHealth(const FGameplayAttributeData& OldValue)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UMainAttributeSet, MaxHealth, OldValue);
}
void UMainAttributeSet::OnRep_Shield(const FGameplayAttributeData& OldValue)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UMainAttributeSet, Shield, OldValue);
}
void UMainAttributeSet::OnRep_MaxShield(const FGameplayAttributeData& OldValue)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UMainAttributeSet, MaxShield, OldValue);
}
void UMainAttributeSet::OnRep_Mana(const FGameplayAttributeData& OldValue)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UMainAttributeSet, Mana, OldValue);
}
void UMainAttributeSet::OnRep_MaxMana(const FGameplayAttributeData& OldValue)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UMainAttributeSet, MaxMana, OldValue);
}
void UMainAttributeSet::OnRep_WalkSpeed(const FGameplayAttributeData& OldValue)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UMainAttributeSet, WalkSpeed, OldValue);
	OnMovementAttributesChanged.Broadcast();
}
void UMainAttributeSet::OnRep_RunSpeed(const FGameplayAttributeData& OldValue)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UMainAttributeSet, RunSpeed, OldValue);
	OnMovementAttributesChanged.Broadcast();
}
void UMainAttributeSet::OnRep_JumpPower(const FGameplayAttributeData& OldValue)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UMainAttributeSet, JumpPower, OldValue);
	OnMovementAttributesChanged.Broadcast();
}
void UMainAttributeSet::OnRep_FireRateMultiplier(const FGameplayAttributeData& OldValue)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UMainAttributeSet, FireRateMultiplier, OldValue);
}
