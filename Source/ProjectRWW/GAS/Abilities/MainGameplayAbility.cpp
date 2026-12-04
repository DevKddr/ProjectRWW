#include "MainGameplayAbility.h"
#include "AbilitySystemComponent.h"
#include "GAS/GameplayEffects/GE_Cooldown.h"
#include "GAS/GameplayEffects/GE_ManaCost.h"
#include "GAS/MainAttributeSet.h"
#include "GAS/MainGameplayTags.h"
#include "Player/MainCharacter.h"
#include "Player/MainPlayerController.h"
#include "Skills/SkillDataManager.h"

void UMainGameplayAbility::ApplyCooldown(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo) const
{
	const float CooldownDuration = GetCurrentSkillCooldownDuration(ActorInfo);
	if (!CooldownTag.IsValid() || CooldownDuration <= 0.0f)
	{
		return;
	}

	FGameplayEffectSpecHandle SpecHandle = MakeOutgoingGameplayEffectSpec(UGE_Cooldown::StaticClass(), GetAbilityLevel(Handle, ActorInfo));
	if (SpecHandle.IsValid())
	{
		SpecHandle.Data->SetSetByCallerMagnitude(MainGameplayTags::Data_Cooldown_Duration.GetTag(), CooldownDuration);
		// 어떤 스킬의 쿨다운인지는 이 동적 태그로만 구분한다 - UGE_Cooldown 자체는 태그를
		// 하나도 하드코딩하지 않은 완전 범용 클래스라 스킬마다 새로 안 만들어도 된다.
		SpecHandle.Data->DynamicGrantedTags.AddTag(CooldownTag);
		FActiveGameplayEffectHandle ActiveHandle = ApplyGameplayEffectSpecToOwner(Handle, ActorInfo, ActivationInfo, SpecHandle);

		// 쿨다운이 자연 만료되는 순간(시간이 다 되어 GAS가 알아서 이 활성 이펙트를 제거하는
		// 시점)에 로그를 남긴다. 이 베이스 클래스에 한 번만 짜두면 I_1/I_2를 포함해 앞으로
		// 만들 모든 스킬이 자동으로 이 로그를 갖게 된다.
		if (UAbilitySystemComponent* ASC = ActorInfo ? ActorInfo->AbilitySystemComponent.Get() : nullptr)
		{
			if (FOnActiveGameplayEffectRemoved_Info* RemovedDelegate = ASC->OnGameplayEffectRemoved_InfoDelegate(ActiveHandle))
			{
				const FGameplayTag TagForLog = CooldownTag;
				RemovedDelegate->AddLambda([TagForLog](const FGameplayEffectRemovalInfo& RemovalInfo)
				{
					UE_LOG(LogTemp, Log, TEXT("[ProjectRWW] 쿨다운 종료: %s"), *TagForLog.ToString());
				});
			}
		}
	}
}

bool UMainGameplayAbility::CanActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayTagContainer* SourceTags, const FGameplayTagContainer* TargetTags, FGameplayTagContainer* OptionalRelevantTags) const
{
	FGameplayTagContainer FailureTags;
	if (!Super::CanActivateAbility(Handle, ActorInfo, SourceTags, TargetTags, &FailureTags))
	{
		// ActivateAbility()는 여기서 이미 거부되면 아예 호출되지 않는다 - 쿨다운/코스트/
		// 태그 요구사항 등 GAS 자체의 발동 전제조건 실패는 전부 여기서 잡힌다.
		UE_LOG(LogTemp, Log, TEXT("[ProjectRWW] 아이템 스킬 발동 실패(CanActivateAbility): %s, 사유 태그: %s"),
			*GetClass()->GetName(), *FailureTags.ToStringSimple());
		NotifyLocalSkillFailed(ActorInfo, false);
		return false;
	}
	// 장착 중, 시전 후 대기, 마나는 여기서 막아야 실패 사유를 한 곳에서 알릴 수 있다.
	if (IsStillEquipping(ActorInfo) || IsStillCasting(ActorInfo))
	{
		UE_LOG(LogTemp, Log, TEXT("[ProjectRWW] 아이템 스킬 발동 실패: 장착 중 또는 시전 중 (%s)"), *GetClass()->GetName());
		NotifyLocalSkillFailed(ActorInfo, false);
		return false;
	}
	if (!HasEnoughMana(ActorInfo))
	{
		UE_LOG(LogTemp, Log, TEXT("[ProjectRWW] 아이템 스킬 발동 실패: 마나 부족 (%s)"), *GetClass()->GetName());
		NotifyLocalSkillFailed(ActorInfo, true);
		return false;
	}
	return true;
}

void UMainGameplayAbility::NotifyLocalSkillFailed(const FGameplayAbilityActorInfo* ActorInfo, bool bNotEnoughMana) const
{
	const AMainCharacter* Character = ActorInfo ? Cast<AMainCharacter>(ActorInfo->AvatarActor.Get()) : nullptr;
	if (Character && Character->IsLocallyControlled())
	{
		if (AMainPlayerController* PC = Cast<AMainPlayerController>(Character->GetController()))
		{
			PC->NotifySkillFailed(bNotEnoughMana, false);
		}
	}
}

const FGameplayTagContainer* UMainGameplayAbility::GetCooldownTags() const
{
	CachedCooldownTags.Reset();
	if (CooldownTag.IsValid())
	{
		CachedCooldownTags.AddTag(CooldownTag);
	}
	return &CachedCooldownTags;
}

const FSkillData* UMainGameplayAbility::FindMySkillData(const FGameplayAbilityActorInfo* ActorInfo) const
{
	const AActor* Avatar = ActorInfo ? ActorInfo->AvatarActor.Get() : nullptr;
	const UWorld* World = Avatar ? Avatar->GetWorld() : nullptr;
	const UGameInstance* GameInstance = World ? World->GetGameInstance() : nullptr;
	const USkillDataManager* SkillDataManager = GameInstance ? GameInstance->GetSubsystem<USkillDataManager>() : nullptr;
	return SkillDataManager ? SkillDataManager->FindSkill(GetClass()->GetFName()) : nullptr;
}

float UMainGameplayAbility::GetCurrentSkillCooldownDuration(const FGameplayAbilityActorInfo* ActorInfo) const
{
	const FSkillData* Skill = FindMySkillData(ActorInfo);
	return Skill ? Skill->Cooldown : 0.0f;
}

float UMainGameplayAbility::GetCurrentSkillManaCost(const FGameplayAbilityActorInfo* ActorInfo) const
{
	const FSkillData* Skill = FindMySkillData(ActorInfo);
	return Skill ? Skill->ManaCost : 0.0f;
}

float UMainGameplayAbility::GetCurrentSkillCastTime(const FGameplayAbilityActorInfo* ActorInfo) const
{
	const FSkillData* Skill = FindMySkillData(ActorInfo);
	return Skill ? Skill->CastTime : 0.0f;
}

float UMainGameplayAbility::GetCurrentSkillHoldTime(const FGameplayAbilityActorInfo* ActorInfo) const
{
	const FSkillData* Skill = FindMySkillData(ActorInfo);
	return Skill ? Skill->HoldTime : 0.0f;
}

float UMainGameplayAbility::GetCurrentSkillTickInterval(const FGameplayAbilityActorInfo* ActorInfo) const
{
	const FSkillData* Skill = FindMySkillData(ActorInfo);
	return Skill ? Skill->TickInterval : 0.0f;
}

float UMainGameplayAbility::GetSkillParam(FName Key, float DefaultValue) const
{
	const FSkillData* Skill = FindMySkillData(CurrentActorInfo);
	if (const float* Value = Skill ? Skill->Params.Find(Key) : nullptr)
	{
		return *Value;
	}

	UE_LOG(LogTemp, Warning, TEXT("[ProjectRWW] 스킬 수치 없음(기본값 %.2f 사용): %s.%s"),
		DefaultValue, *GetClass()->GetName(), *Key.ToString());
	return DefaultValue;
}

void UMainGameplayAbility::PreActivate(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo, FOnGameplayAbilityEnded::FDelegate* OnGameplayAbilityEndedDelegate,
	const FGameplayEventData* TriggerEventData)
{
	if (const UAbilitySystemComponent* ASC = ActorInfo ? ActorInfo->AbilitySystemComponent.Get() : nullptr)
	{
		if (const FGameplayAbilitySpec* Spec = ASC->FindAbilitySpecFromHandle(Handle))
		{
			SkillSlot = Spec->InputID == static_cast<int32>(EMainAbilityInputID::Secondary)
				? EMainAbilityInputID::Secondary : EMainAbilityInputID::Primary;
		}
	}

	Super::PreActivate(Handle, ActorInfo, ActivationInfo, OnGameplayAbilityEndedDelegate, TriggerEventData);
}

bool UMainGameplayAbility::HasEnoughMana(const FGameplayAbilityActorInfo* ActorInfo) const
{
	const float ManaCost = GetCurrentSkillManaCost(ActorInfo);
	if (ManaCost <= 0.0f)
	{
		return true;
	}

	UAbilitySystemComponent* ASC = ActorInfo ? ActorInfo->AbilitySystemComponent.Get() : nullptr;
	const UMainAttributeSet* AttrSet = ASC ? ASC->GetSet<UMainAttributeSet>() : nullptr;
	return ASC && AttrSet && AttrSet->GetMana() >= ManaCost;
}

void UMainGameplayAbility::ApplyManaCost(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo) const
{
	const float ManaCost = GetCurrentSkillManaCost(ActorInfo);
	if (ManaCost <= 0.0f)
	{
		return;
	}

	// ApplyCooldown()과 완전히 같은 패턴 - MakeOutgoingGameplayEffectSpec()으로 스펙을
	// 만들고 ApplyGameplayEffectSpecToOwner()로 적용해서 예측 키가 자동으로 붙게 한다.
	FGameplayEffectSpecHandle SpecHandle = MakeOutgoingGameplayEffectSpec(UGE_ManaCost::StaticClass(), GetAbilityLevel(Handle, ActorInfo));
	if (SpecHandle.IsValid())
	{
		SpecHandle.Data->SetSetByCallerMagnitude(MainGameplayTags::Data_ManaCost.GetTag(), -ManaCost);
		ApplyGameplayEffectSpecToOwner(Handle, ActorInfo, ActivationInfo, SpecHandle);
	}
}

bool UMainGameplayAbility::IsStillEquipping(const FGameplayAbilityActorInfo* ActorInfo) const
{
	const AMainCharacter* Character = ActorInfo ? Cast<AMainCharacter>(ActorInfo->AvatarActor.Get()) : nullptr;
	const UMainWeaponComponent* WeaponComp = Character ? Character->WeaponComponent : nullptr;
	if (!WeaponComp)
	{
		return false;
	}

	return FPlatformTime::Seconds() - WeaponComp->GetEquippedTimeSeconds() < WeaponComp->GetEquipTime();
}

bool UMainGameplayAbility::IsStillCasting(const FGameplayAbilityActorInfo* ActorInfo) const
{
	const AMainCharacter* Character = ActorInfo ? Cast<AMainCharacter>(ActorInfo->AvatarActor.Get()) : nullptr;
	const UMainWeaponComponent* WeaponComp = Character ? Character->WeaponComponent : nullptr;
	if (!WeaponComp)
	{
		return false;
	}

	return FPlatformTime::Seconds() < WeaponComp->GetSkillCastEndTimeSeconds();
}

void UMainGameplayAbility::NotifyLocalSkillUsed(const FGameplayAbilityActorInfo* ActorInfo) const
{
	const AMainCharacter* Character = ActorInfo ? Cast<AMainCharacter>(ActorInfo->AvatarActor.Get()) : nullptr;
	if (Character && Character->IsLocallyControlled())
	{
		if (AMainPlayerController* PC = Cast<AMainPlayerController>(Character->GetController()))
		{
			PC->AddItemSkillUse(SkillSlot == EMainAbilityInputID::Secondary);
		}
	}
}

bool UMainGameplayAbility::TryCommitSkillActivation(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo)
{
	if (IsStillEquipping(ActorInfo))
	{
		UE_LOG(LogTemp, Log, TEXT("[ProjectRWW] 아이템 스킬 발동 실패: 장착 중 (%s)"), *GetClass()->GetName());
		EndAbility(Handle, ActorInfo, ActivationInfo, true, false);
		return false;
	}

	if (IsStillCasting(ActorInfo))
	{
		UE_LOG(LogTemp, Log, TEXT("[ProjectRWW] 아이템 스킬 발동 실패: 시전 중 (%s)"), *GetClass()->GetName());
		EndAbility(Handle, ActorInfo, ActivationInfo, true, false);
		return false;
	}

	if (!HasEnoughMana(ActorInfo))
	{
		UE_LOG(LogTemp, Log, TEXT("[ProjectRWW] 아이템 스킬 발동 실패: 마나 부족 (%s)"), *GetClass()->GetName());
		EndAbility(Handle, ActorInfo, ActivationInfo, true, false);
		return false;
	}

	if (!CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		UE_LOG(LogTemp, Log, TEXT("[ProjectRWW] 아이템 스킬 발동 실패: 쿨다운 중 (%s)"), *GetClass()->GetName());
		EndAbility(Handle, ActorInfo, ActivationInfo, true, false);
		return false;
	}

	UE_LOG(LogTemp, Log, TEXT("[ProjectRWW] 아이템 스킬 발동: %s"), *GetClass()->GetName());
	ApplyManaCost(Handle, ActorInfo, ActivationInfo);
	NotifyLocalSkillUsed(ActorInfo);

	// CastTime은 캐스트 종료 시각 기록(SetSkillCastEndTimeSeconds)이랑 GameplayCue로
	// 넘겨줄 값(RawMagnitude) 둘 다에 필요해서, 여기서 한 번만 조회해 공유한다.
	AMainCharacter* Character = ActorInfo ? Cast<AMainCharacter>(ActorInfo->AvatarActor.Get()) : nullptr;
	const float CastTime = GetCurrentSkillCastTime(ActorInfo);
	if (Character && Character->WeaponComponent)
	{
		Character->WeaponComponent->SetSkillCastEndTimeSeconds(FPlatformTime::Seconds() + CastTime);
	}

	// 스킬 발동을 모든 클라이언트(오너 포함 리모트 전부)에게 알리는 코스메틱 신호 -
	// 어빌리티 자체는 LocalPredicted라 오너+서버에서만 실행되므로, 다른 플레이어 화면에
	// 애니메이션을 보여주려면 GAS의 GameplayCue(멀티캐스트)를 거쳐야 한다. 실제 재생
	// 로직(몽타주 Use()/Use2() 호출)은 이 태그에 등록된 GameplayCueNotify_Static(BP)이 담당한다.
	if (UAbilitySystemComponent* ASC = ActorInfo ? ActorInfo->AbilitySystemComponent.Get() : nullptr)
	{
		FGameplayCueParameters CueParams;
		CueParams.Instigator = ActorInfo->AvatarActor.Get();
		// BP 쪽(GameplayCueNotify)이 이 값을 받아서 몽타주 재생 속도를 CastTime에 맞게
		// 역산한다 - PlayRate = 몽타주 원래 길이 / CastTime.
		CueParams.RawMagnitude = CastTime;

		const FGameplayTag CueTag = SkillSlot == EMainAbilityInputID::Primary
			? MainGameplayTags::GameplayCue_ItemSkill_Primary.GetTag()
			: MainGameplayTags::GameplayCue_ItemSkill_Secondary.GetTag();
		ASC->ExecuteGameplayCue(CueTag, CueParams);
	}

	return true;
}
