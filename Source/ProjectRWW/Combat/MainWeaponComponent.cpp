// Copyright Epic Games, Inc. All Rights Reserved.

#include "MainWeaponComponent.h"
#include "GameFramework/Actor.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/Character.h"
#include "GameFramework/Controller.h"
#include "Kismet/GameplayStatics.h"
#include "DrawDebugHelpers.h"
#include "Net/UnrealNetwork.h"
#include "Weapons/WeaponDataManager.h"
#include "Items/ItemDataManager.h"
#include "Items/ItemActor.h"
#include "TimerManager.h"
#include "Engine/SkeletalMesh.h"
#include "Components/SkeletalMeshComponent.h"
#include "Player/MainCharacter.h"
#include "Player/PlayerMovementComponent.h"
#include "Player/MainPlayerState.h"
#include "Player/MainPlayerController.h"
#include "GAS/GameplayEffects/GE_ManaCost.h"
#include "GAS/MainAttributeSet.h"
#include "GAS/MainGameplayTags.h"
#include "AbilitySystemComponent.h"
#include "Abilities/GameplayAbility.h"
#include "GAS/Abilities/MainGameplayAbility.h"

// 발사 궤적 디버그 선(명중 초록 / 빗나감 빨강) 표시 여부. 기본 꺼짐. 콘솔에서 rww.DebugFireLines 1 로 켠다.
static TAutoConsoleVariable<int32> CVarDebugFireLines(
	TEXT("rww.DebugFireLines"), 0,
	TEXT("1이면 발사 궤적 디버그 선을 그린다 (기본 0)."),
	ECVF_Default);

// 프레임/네트워크 지터로 발사 호출이 늦어져도, 그 지연이 이 한도 이하면 다음 발의 허용 시각을
// 뒤로 밀지 않는다. 늦은 호출 시각으로 일정을 다시 고정하면 바로 다음 정상 호출이 "너무 이르다"로
// 잘려서, 빠른 연사일수록 발사가 취소되는 문제가 있었다. 서버 검증과 클라 예측이 같이 쓴다.
static constexpr float MaxFireBacklogSeconds = 0.15f;

// 헤드샷 판정용. 뼈 충돌체(Physics Asset)를 가진 전신 메시 컴포넌트의 이름과, 그중 머리 뼈 이름.
// BP_MainCharacter에서 컴포넌트 이름을 바꾸면 여기도 같이 바꿔야 한다.
static const FName HitMeshComponentName(TEXT("FirstPersonMesh"));
static const FName HeadBoneName(TEXT("head"));

// 무기별 "원본 애니메이션에서 실제로 재장전이 끝나는 시점"(초, 고정값). weapons.json처럼
// 밸런스 목적으로 바뀌면 안 되는 값이라 데이터 파일이 아니라 코드에 직접 둔다.
// SG_1/SG_2(ReloadType: Single)은 재장전 방식이 완전히 달라서 이 필드 자체를 안 쓴다 -
// 표에서 빼서 조용히 폴백시키는 대신 0으로 명시해서, 실수로 호출되면 바로 티가 나게 한다.
struct FBaseReloadTime
{
	float Time = 0.0f;
	float TimeEmpty = 0.0f;
};

static const TMap<FName, FBaseReloadTime> BaseReloadTimeTable = {
	{ TEXT("P_1"),   { 2.5f, 3.3f } },
	{ TEXT("P_2"),   { 4.1f, 4.1f } },
	{ TEXT("AR_1"),  { 2.9f, 3.7f } },
	{ TEXT("AR_2"),  { 3.1f, 3.9f } },
	{ TEXT("SR_1"),  { 3.0f, 5.0f } },
	{ TEXT("SMG_1"), { 3.2f, 3.6f } },
	{ TEXT("SMG_2"), { 3.2f, 3.6f } },
	{ TEXT("SG_1"),  { 0.0f, 0.0f } },
	{ TEXT("SG_2"),  { 0.0f, 0.0f } },
	{ TEXT("DMR_1"), { 3.2f, 4.5f } },
	{ TEXT("MG_1"),  { 6.8f, 8.0f } },
};

UMainWeaponComponent::UMainWeaponComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	SetIsReplicatedByDefault(true);
}

void UMainWeaponComponent::BeginPlay()
{
	Super::BeginPlay();

	// 예전엔 여기서 디버그용으로 EquipWeapon(WeaponIndex, -1)을 무조건 호출했지만,
	// 이제 장착은 인벤토리(AMainPlayerController::OnPossess -> EquipItem)가 책임진다.
	// 스폰 직후엔 빈손이 맞는 상태다.
}

void UMainWeaponComponent::EquipVisual(UClass* ActorClass, TObjectPtr<AActor>& OutActiveActor)
{
	if (ActorClass)
	{
		FActorSpawnParameters SpawnParams;
		SpawnParams.Owner = GetOwner();
		SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

		AActor* NewActor = GetWorld()->SpawnActor<AActor>(ActorClass, SpawnParams);
		if (NewActor)
		{
			// AItemActor 파생 액터는 자기 ItemVisualData에서 부착 소켓/오프셋을 직접
			// 정의할 수 있다 - 무기 액터(AItemActor가 아님)는 이 분기를 안 타서
			// 기존 하드코딩 값("VB ik_hand_gun_pivot", 오프셋 0) 그대로 유지된다.
			FName SocketName = TEXT("VB ik_hand_gun_pivot");
			FVector OffsetLocation = FVector::ZeroVector;
			FRotator OffsetRotation = FRotator::ZeroRotator;
			if (const AItemActor* ItemActor = Cast<AItemActor>(NewActor))
			{
				SocketName = ItemActor->GetAttachSocketName();
				OffsetLocation = ItemActor->GetAttachOffsetLocation();
				OffsetRotation = ItemActor->GetAttachOffsetRotation();
			}

			if (USceneComponent* AttachTarget = WeaponMeshComponent->GetAttachParent())
			{
				// 스케일은 소켓 것을 따라가지 않게 한다 - IncludingScale로 부착하면
				// BP에서 설정한 아이템 메시 스케일이 매번 부착 시점에 소켓 스케일로
				// 덮어써져서 무시된다.
				NewActor->AttachToComponent(AttachTarget, FAttachmentTransformRules::SnapToTargetNotIncludingScale, SocketName);
				NewActor->AddActorLocalOffset(OffsetLocation);
				NewActor->AddActorLocalRotation(OffsetRotation);

				// [FirstPersonRender] 새로 붙은 무기/아이템 컴포넌트에도 First Person 렌더링을 적용한다(로컬 플레이어만).
				if (AMainCharacter* OwnerCharacter = Cast<AMainCharacter>(GetOwner()))
				{
					OwnerCharacter->ApplyFirstPersonRendering();
				}
			}

			if (OutActiveActor)
			{
				OutActiveActor->Destroy();
			}
			OutActiveActor = NewActor;
		}
	}
	else if (OutActiveActor)
	{
		OutActiveActor->Destroy();
		OutActiveActor = nullptr;
	}
}

void UMainWeaponComponent::ReleaseAimingForEquipChange()
{
	// 무기(또는 아이템)가 바뀌면 조준은 항상 풀린다.
	// 이 함수는 서버·오너 클라이언트·원격 클라이언트 모두에서 돌기 때문에 실행 주체별로 나눈다.
	//  - 서버/오너: SetAiming(false)를 직접 한다(서버 값은 복제된다).
	//  - 원격 클라이언트: 로컬로 바꾸지 않는다 - 서버 복제가 OnRep_IsAiming을 발동시켜야
	//    ReceiveADSChange(false) 연출이 나온다(값이 이미 같으면 OnRep이 안 돈다).
	//  - 오너: 서버가 먼저 풀어 복제된 경우는 OnRep_IsAiming이 ReceiveADSChange(false)를 부르고,
	//    아직 조준 중이면 여기서 직접 부른다.
	if (!bIsAiming)
	{
		return;
	}

	AMainCharacter* OwningCharacter = Cast<AMainCharacter>(GetOwner());
	const bool bLocallyControlled = OwningCharacter && OwningCharacter->IsLocallyControlled();

	if (GetOwner()->HasAuthority() || bLocallyControlled)
	{
		SetAiming(false);
	}
	if (bLocallyControlled)
	{
		if (UPlayerMovementComponent* Movement = OwningCharacter->GetPlayerMovement())
		{
			Movement->SetWantsToAim(false);
		}
		OwningCharacter->ReceiveADSChange(false);
	}
}

void UMainWeaponComponent::EquipWeapon(FName NewWeaponIndex, int32 SavedAmmo, int32 SlotIndex)
{
	// 원격 클라이언트에게 "장착이 다시 일어났다"는 걸 반드시 알리기 위한 트리거 -
	// ReplicationSequence 선언부 주석 참고.
	++ReplicationSequence;

	// 이전 무기가 예약해둔 발사(FullAuto 연사 타이머, 버스트 잔탄)를 정리한다 —
	// 안 하면 새 무기 스탯으로 이전 무기의 남은 발사가 뒤섞여 나갈 수 있다.
	StopFire();

	// ApplyWeaponStats()가 ADSSpeed를 바꾸기 전에 해제해야 ADSAlphaAtChange가 이전 무기 기준으로 계산된다.
	ReleaseAimingForEquipChange();

	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(BurstTimerHandle);
		World->GetTimerManager().ClearTimer(ClientBurstTimerHandle);
		World->GetTimerManager().ClearTimer(ReloadTimerHandle);
		World->GetTimerManager().ClearTimer(ReloadAmmoUpTimerHandle);
	}
	PendingBurstShotsRemaining = 0;
	ClientBurstShotsRemaining = 0;
	bIsReloading = false;
	bAmmoEmptyNotified = false;

	WeaponIndex = NewWeaponIndex;
	EquippedSlotIndex = SlotIndex;

	if (UGameInstance* GameInstance = GetWorld()->GetGameInstance())
	{
		if (UWeaponDataManager* WeaponDataManager = GameInstance->GetSubsystem<UWeaponDataManager>())
		{
			FWeaponItem WeaponData;
			if (WeaponDataManager->GetWeaponData(WeaponIndex, WeaponData))
			{
				WeaponType = WeaponData.WeaponType;
				ApplyWeaponStats(WeaponData.Stats);

				if (AMainCharacter* OwningCharacter = Cast<AMainCharacter>(GetOwner()))
				{
					OwningCharacter->ReceiveFireModeChange(FireMode);
				}
			}
			else
			{
				WeaponType = NAME_None;
				ApplyWeaponStats(FWeaponStats());
			}
		}
	}

	// -2는 OnRep_ReplicationSequence()가 클라이언트 재동기화용으로 넘기는 특수값이다 - 이때는
	// CurrentAmmo를 건드리지 않는다. CurrentAmmo는 자기 자신의 리플리케이션으로
	// 이미 정확한 값이 도착해 있어서, 여기서 다시 세팅하면 그 값을 덮어써버린다.
	if (SavedAmmo != -2)
	{
		CurrentAmmo = (SavedAmmo < 0) ? MagazineSize : FMath::Clamp(SavedAmmo, 0, MagazineSize);
	}
	EquippedTimeSeconds = FPlatformTime::Seconds();

	// 무기 Actor 스폰은 ItemDataManager(items.json) 담당 - WeaponDataManager는 스탯만 안다.
	// OnRep_ReplicationSequence를 통해 이 함수가 모든 클라이언트에서도 재실행되므로,
	// 여기서 세팅하면 다른 플레이어 화면에도 자연스럽게 반영된다.
	// WeaponMeshComponent는 블루프린트(BP_MainCharacter)가 컨스트럭션 스크립트에서
	// 채워줘야 하는 값이라, 아직 안 채워졌으면(초기화 순서 문제 등) 조용히 건너뛴다.
	if (WeaponMeshComponent)
	{
		if (UGameInstance* GameInstance = GetWorld()->GetGameInstance())
		{
			if (UItemDataManager* ItemDataManager = GameInstance->GetSubsystem<UItemDataManager>())
			{
				FItemData ItemData;
				if (ItemDataManager->GetItemData(WeaponIndex, ItemData))
				{
					// EquipTime은 이제 weapons.json이 아니라 items.json 쪽 값이다 -
					// 장착 애니메이션 재생 시간이자, 아래 IsEquipping() 계열 가드가
					// 참조하는 값이라 스폰 성공 여부와 무관하게 항상 갱신해야 한다.
					EquipTime = ItemData.EquipTime;

					// 무기 Actor 스폰/부착/헌것파괴는 EquipVisual()에 위임한다
					// (EquipItemVisual()과 공용).
					EquipVisual(ItemData.ActorClassPath.LoadSynchronous(), ActiveHandActor);
				}
				else if (ActiveHandActor)
				{
					ActiveHandActor->Destroy();
					ActiveHandActor = nullptr;
				}
			}
		}
	}

	// 무기 Actor 스폰이 끝난 뒤에 호출해야 BP의 ReceiveWeaponEquip 구현부에서
	// GetMainWeapon()으로 방금 스폰된 새 무기 Actor를 정확히 가져올 수 있다.
	// 무기 조회 성공 여부와 무관하게 항상 호출한다 - BP ReceiveWeaponEquip이 자체
	// Branch로 성공/실패(=빈손)를 다시 판단해서 각각 다른 TacticalViewSettings를
	// 적용해야 하는데, 여기서 실패 시 호출을 건너뛰면 빈손 분기가 아예 실행될
	// 기회가 없다.
	NotifyEquipToBlueprint(true);
}

void UMainWeaponComponent::ApplyWeaponStats(const FWeaponStats& Stats)
{
	Damage = Stats.Damage;
	PelletCount = Stats.PelletCount;
	HeadshotMultiplier = Stats.HeadshotMultiplier;
	FireRate_RPS = Stats.FireRate_RPS;
	FireMode = Stats.FireMode;
	BurstCount = Stats.BurstCount;
	BurstShotInterval = Stats.BurstShotInterval;
	MagazineSize = Stats.MagazineSize;
	ReloadTime = Stats.ReloadTime;
	ReloadTime_Empty = Stats.ReloadTime_Empty;
	ReloadTime_EmptyAmmoUp = Stats.ReloadTime_EmptyAmmoUp;
	ReloadType = Stats.ReloadType;
	ReloadTime_Start = Stats.ReloadTime_Start;
	ReloadTime_Loop = Stats.ReloadTime_Loop;
	ReloadTime_LoopAmmoUp = Stats.ReloadTime_LoopAmmoUp;
	ReloadTime_End = Stats.ReloadTime_End;
	CanReload = Stats.CanReload;
	WeaponReqMana = Stats.WeaponReqMana;
	ManaPerAmmo = Stats.ManaPerAmmo;
	MaxRange = Stats.MaxRange;
	DamageFalloffStart = Stats.DamageFalloffStart;
	DamageFalloffEnd = Stats.DamageFalloffEnd;
	DamageFalloffMin = Stats.DamageFalloffMin;
	IsHitscan = Stats.IsHitscan;
	ProjectileSpeed = Stats.ProjectileSpeed;
	CanADS = Stats.CanADS;
	ScopeZoomLevel = Stats.ScopeZoomLevel;
	SpreadHipfire = FVector2D(Stats.SpreadHipfireX, Stats.SpreadHipfireY);
	SpreadADS = FVector2D(Stats.SpreadADSX, Stats.SpreadADSY);
	SpreadIncreasePerShot = FVector2D(Stats.SpreadIncreasePerShotX, Stats.SpreadIncreasePerShotY);
	MaxSpreadBloomHipfire = FVector2D(Stats.MaxSpreadBloomHipfireX, Stats.MaxSpreadBloomHipfireY);
	MaxSpreadBloomADS = FVector2D(Stats.MaxSpreadBloomADSX, Stats.MaxSpreadBloomADSY);
	SpreadRecoveryDelay = Stats.SpreadRecoveryDelay;
	SpreadRecoveryRate = FVector2D(Stats.SpreadRecoveryRateX, Stats.SpreadRecoveryRateY);
	ADSSpeed = Stats.ADSSpeed;
	ADSMoveSpeedMultiplier = Stats.ADSMoveSpeedMultiplier;
	MoveSpeedMultiplier = Stats.MoveSpeedMultiplier;
}

void UMainWeaponComponent::UnequipWeapon()
{
	// "손에 든 것이 없으면 아이템 스킬 어빌리티도 없다"는 규칙을 여기 한 곳에 둔다 - 아이템 교체, 사망, 탈출 어느
	// 경로로 치우든 자동으로 적용된다. ASC는 PlayerState에 있어서 폰이 파괴돼도 살아남으므로, 홀드형 스킬이 실행 중이면
	// 회수하지 않을 때 죽은 뒤에도 틱하거나 연출을 붙들고 있게 된다. 회수하면 실행 중인 인스턴스가 EndAbility로 끝나면서
	// 정리된다. 아래 EquipWeapon(NAME_None)보다 먼저 불러야 EndAbility가 지금 아이템의 데이터를 읽을 수 있다.
	// ClearAbility는 서버에서만 동작하므로 서버일 때만 부른다.
	if (GetOwner() && GetOwner()->HasAuthority())
	{
		RevokeItemSkillAbilities();
	}

	// 타이머 정리 + WeaponType/스탯/메쉬 리셋을 EquipWeapon()의 조회 실패(else) 분기에
	// 그대로 위임한다 - 여기서 중복으로 다시 안 써도 됨. -2라 CurrentAmmo만 안 건드리므로
	// 그건 아래에서 직접 처리한다.
	EquipWeapon(NAME_None, -2);
	CurrentAmmo = 0;
	CurrentSpreadDegrees = FVector2D::ZeroVector;
}

void UMainWeaponComponent::OnRep_ReplicationSequence()
{
	// 무기와 아이템은 항상 배타적이라, 지금 뭐가 진짜 활성 상태인지(WeaponIndex)만
	// 보고 그쪽 함수 하나만 재실행하면 된다 - 두 트리거가 따로 있을 때는 어느 게
	// 먼저 도착하느냐에 따라 방금 스폰된 걸 반대쪽이 지워버리는 레이스가 있었는데,
	// 트리거를 하나로 합치면 그 레이스 자체가 없어진다(재실행이 항상 한 번만,
	// 항상 최종 상태 기준으로 일어나므로).
	if (HasWeaponEquipped())
	{
		EquipWeapon(WeaponIndex, -2, EquippedSlotIndex);
	}
	else
	{
		EquipItemVisual(ActiveItemIndex);
	}
}

void UMainWeaponComponent::EquipItemVisual(FName ItemIndex)
{
	// 원격 클라이언트에게 "장착이 다시 일어났다"는 걸 반드시 알리기 위한 트리거 -
	// EquipWeapon()과 공유하는 ReplicationSequence 선언부 주석 참고.
	++ReplicationSequence;

	ActiveItemIndex = ItemIndex;

	// 무기에서 아이템(맨손 포함)으로 바꿀 때도 조준을 풀어야 한다(EquipWeapon()과 같은 처리).
	ReleaseAimingForEquipChange();

	// 무기가 아닌 아이템(맨손 포함)을 들면 이동 배율은 항상 1.0이다. 서버는 UnequipWeapon()이 스탯을 리셋하지만
	// 클라이언트는 이 함수(EquipItemVisual)만 타서 옛 무기의 배율이 남으므로, 여기서 직접 맞춘다.
	MoveSpeedMultiplier = 1.0f;
	ADSMoveSpeedMultiplier = 1.0f;

	// EquipWeapon()은 이 시각을 기록하는데 여기는 빠져있었다 - 그래서 아이템 장착 시
	// IsStillEquipping()이 "마지막으로 무기를 장착했던 시각" 같은 엉뚱한 기준으로
	// 판단해버려 장착 가드가 무력화되는 버그가 있었다. 무기든 아이템이든 "언제
	// 장착했는지"는 똑같이 이 시각 하나로 관리해야 한다.
	EquippedTimeSeconds = FPlatformTime::Seconds();

	// 무기 Actor 스폰 로직(EquipWeapon())과 완전히 같은 패턴 - 새 걸 먼저 붙이고
	// 헌 걸 나중에 지워서 손이 비는 순간을 없앤다. WeaponMeshComponent는 무기든
	// 아이템이든 공통으로 쓰는 부착 대상(FirstPersonMesh)이다.
	if (!WeaponMeshComponent)
	{
		return;
	}

	UGameInstance* GameInstance = GetWorld() ? GetWorld()->GetGameInstance() : nullptr;
	UItemDataManager* ItemDataManager = GameInstance ? GameInstance->GetSubsystem<UItemDataManager>() : nullptr;
	if (!ItemDataManager)
	{
		return;
	}

	FItemData ItemData;
	if (ItemDataManager->GetItemData(ItemIndex, ItemData))
	{
		// EquipWeapon()은 이 값을 채우는데 여기는 빠져있었다 - 그래서 아이템 장착 시
		// WeaponComponent::EquipTime이 갱신 안 되고 마지막 무기 값(또는 0)에 머물러
		// 있었다. IsStillEquipping()이 이 값을 참조하는데, 갱신이 안 되니 장착 가드가
		// 무력화되는 버그가 있었다.
		EquipTime = ItemData.EquipTime;
		EquipVisual(ItemData.ActorClassPath.LoadSynchronous(), ActiveHandActor);
	}
	else if (ActiveHandActor)
	{
		ActiveHandActor->Destroy();
		ActiveHandActor = nullptr;
	}

	// 스폰이 끝난 뒤에 호출해야 BP의 ReceiveItemEquip 구현부에서 GetMainItem()으로
	// 방금 스폰된 새 아이템 Actor를 정확히 가져올 수 있다.
	NotifyEquipToBlueprint(false);
}

void UMainWeaponComponent::NotifyEquipToBlueprint(bool bIsWeapon)
{
	const AMainCharacter* OwningCharacter = Cast<AMainCharacter>(GetOwner());
	if (!OwningCharacter || !OwningCharacter->HasActorBegunPlay())
	{
		return; // 폰이 BeginPlay 전 - 여기서는 보내지 않는다. BeginPlay 끝에서 현재 상태를 보낸다.
	}

	SendEquipEventToBlueprint(bIsWeapon);
}

void UMainWeaponComponent::SendEquipEventToBlueprint(bool bIsWeapon)
{
	AMainCharacter* OwningCharacter = Cast<AMainCharacter>(GetOwner());
	if (!OwningCharacter)
	{
		return;
	}

	if (bIsWeapon)
	{
		OwningCharacter->ReceiveWeaponEquip(WeaponIndex);
	}
	else
	{
		OwningCharacter->ReceiveItemEquip(ActiveItemIndex);
	}
}

void UMainWeaponComponent::SendCurrentEquipStateToBlueprint()
{
	// OnRep_ReplicationSequence와 같은 규칙 - 지금 진짜 활성 상태(무기 또는 아이템) 하나만 보낸다.
	// BeginPlay 도중이라 HasActorBegunPlay()가 아직 false이므로 검사 없이 바로 보낸다.
	if (HasWeaponEquipped())
	{
		SendEquipEventToBlueprint(true);
	}
	else if (!ActiveItemIndex.IsNone())
	{
		SendEquipEventToBlueprint(false);
	}
}

void UMainWeaponComponent::GrantItemSkillAbility(TSubclassOf<UGameplayAbility> SkillClass, EMainAbilityInputID InputID)
{
	FGameplayAbilitySpecHandle& TargetHandle = (InputID == EMainAbilityInputID::Primary)
		? GrantedPrimarySkillHandle
		: GrantedSecondarySkillHandle;

	AMainCharacter* OwnerCharacter = Cast<AMainCharacter>(GetOwner());
	AMainPlayerState* MainPS = OwnerCharacter ? OwnerCharacter->GetPlayerState<AMainPlayerState>() : nullptr;
	UAbilitySystemComponent* ASC = MainPS ? MainPS->GetAbilitySystemComponent() : nullptr;
	if (!ASC)
	{
		return;
	}

	if (TargetHandle.IsValid())
	{
		ASC->ClearAbility(TargetHandle);
		TargetHandle = FGameplayAbilitySpecHandle();
	}

	if (!SkillClass)
	{
		// 이 슬롯에 스킬이 없는 아이템 - 기존 것만 회수하고 끝.
		return;
	}

	// 쿨다운/마나 값은 더 이상 여기서 주입하지 않는다 - 어빌리티가 ActiveItemIndex를 보고
	// 스스로 조회한다(EquipTime/ReloadTime과 같은 패턴). 서버 인스턴스에만 값이 꽂히고
	// 클라이언트 예측 인스턴스는 못 받는 문제(Finding #1)가 이 방식 자체를 없애서 해결된다.
	TargetHandle = ASC->GiveAbility(FGameplayAbilitySpec(SkillClass, 1, static_cast<int32>(InputID), this));
}

void UMainWeaponComponent::RevokeItemSkillAbilities()
{
	AMainCharacter* OwnerCharacter = Cast<AMainCharacter>(GetOwner());
	AMainPlayerState* MainPS = OwnerCharacter ? OwnerCharacter->GetPlayerState<AMainPlayerState>() : nullptr;
	UAbilitySystemComponent* ASC = MainPS ? MainPS->GetAbilitySystemComponent() : nullptr;
	if (!ASC)
	{
		return;
	}

	if (GrantedPrimarySkillHandle.IsValid())
	{
		ASC->ClearAbility(GrantedPrimarySkillHandle);
		GrantedPrimarySkillHandle = FGameplayAbilitySpecHandle();
	}
	if (GrantedSecondarySkillHandle.IsValid())
	{
		ASC->ClearAbility(GrantedSecondarySkillHandle);
		GrantedSecondarySkillHandle = FGameplayAbilitySpecHandle();
	}
}

void UMainWeaponComponent::Multicast_DestroyWeaponActor_Implementation()
{
	if (ActiveHandActor)
	{
		ActiveHandActor->Destroy();
		ActiveHandActor = nullptr;
	}
}

float UMainWeaponComponent::GetFireRateRPS() const
{
	// 어트리뷰트가 아직 없으면(초기 타이밍) 배율 1.0.
	const AMainCharacter* Character = Cast<AMainCharacter>(GetOwner());
	const UMainAttributeSet* Attributes = Character ? Character->GetMainAttributeSet() : nullptr;
	const float Multiplier = Attributes ? Attributes->GetFireRateMultiplier() : 1.0f;
	return FireRate_RPS * Multiplier;
}

float UMainWeaponComponent::GetFireIntervalSeconds() const
{
	const float RPS = GetFireRateRPS();
	return RPS > 0.0f ? (1.0f / RPS) : 0.0f;
}

void UMainWeaponComponent::RefreshAutoFireTimer()
{
	UWorld* World = GetWorld();
	if (!World || FireMode != TEXT("FullAuto") || !World->GetTimerManager().IsTimerActive(AutoFireTimerHandle))
	{
		return;
	}

	// 간격이 거의 같으면 건드리지 않는다(타이머를 다시 걸면 박자가 초기화된다).
	const float WantedInterval = GetFireIntervalSeconds();
	if (FMath::IsNearlyEqual(WantedInterval, AutoFireIntervalSeconds, 0.001f))
	{
		return;
	}
	AutoFireIntervalSeconds = WantedInterval;
	World->GetTimerManager().SetTimer(AutoFireTimerHandle, this, &UMainWeaponComponent::RequestFire, WantedInterval, true, WantedInterval);
}

void UMainWeaponComponent::StartFire()
{
	if (!HasWeaponEquipped())
	{
		return;
	}

	RequestFire();

	// FullAuto는 버튼을 뗄 때까지 FireRate_RPS 간격으로 계속 쏴야 하므로 반복 타이머를 건다.
	// 첫 발은 위에서 이미 쐈으니, 타이머의 첫 실행은 한 박자 뒤로 미룬다(중복 발사 방지).
	if (FireMode == TEXT("FullAuto"))
	{
		if (UWorld* World = GetWorld())
		{
			AutoFireIntervalSeconds = GetFireIntervalSeconds();
			World->GetTimerManager().SetTimer(AutoFireTimerHandle, this, &UMainWeaponComponent::RequestFire, AutoFireIntervalSeconds, true, AutoFireIntervalSeconds);
		}
	}
}

void UMainWeaponComponent::StopFire(bool bCancelBurst)
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(AutoFireTimerHandle);

		if (bCancelBurst)
		{
			World->GetTimerManager().ClearTimer(ClientBurstTimerHandle);
		}
	}

	if (AMainCharacter* OwningCharacter = Cast<AMainCharacter>(GetOwner()))
	{
		OwningCharacter->ReceiveWeaponFireStopped();
	}
}

void UMainWeaponComponent::RequestFire()
{
	// 연사 도중 연사속도 배율이 바뀌었으면(장판 진입/이탈 등) 자동 연사 타이머 간격을 새 값으로 맞춘다.
	RefreshAutoFireTimer();

	const APawn* OwnerPawn = Cast<APawn>(GetOwner());
	if (!OwnerPawn || !OwnerPawn->GetController())
	{
		return;
	}

	// 재장전 중에는 발사 예측(애니메이션)도 하지 않는다 - 서버가 어차피 거부한다.
	bool bJustCancelledSingleReload = false;
	if (bIsReloading)
	{
		// Single 타입은 ReloadStart 이후 언제든 발사가 재장전을 취소할 수 있다 - 로컬 예측
		// 타이머 체인만 끊고(EndSingleReload 없이) 아래로 흘러가 정상 발사 로직을 그대로 탄다.
		if (ReloadType == TEXT("Single"))
		{
			if (UWorld* World = GetWorld())
			{
				World->GetTimerManager().ClearTimer(ClientSingleReloadTimerHandle);
			}
			bIsReloading = false;
			bJustCancelledSingleReload = true; // 탄약이 아직 0이어도 서버에 요청을 보내야 서버도 취소한다.

			// 재장전 애니메이션(특히 Loop)이 중간에 기울어진 자세로 끝나도록 만들어져 있어서,
			// 그냥 끊으면 그 자세로 고정된다 - ReloadEnd를 재생해서 정자세로 풀어준다.
			if (AMainCharacter* OwningCharacter = Cast<AMainCharacter>(GetOwner()))
			{
				OwningCharacter->ReceiveReloadEnd();
			}
		}
		else
		{
			UE_LOG(LogTemp, Log, TEXT("[ProjectRWW][발사취소] 클라: 재장전 중이라 발사 안 함 (%s)"), *GetNameSafe(GetOwner()));
			return;
		}
	}

	AMainCharacter* OwningCharacter = Cast<AMainCharacter>(GetOwner());

	// 달리기 중에는 발사할 수 없다.
	if (OwningCharacter && OwningCharacter->IsSprinting())
	{
		UE_LOG(LogTemp, Log, TEXT("[ProjectRWW][발사취소] 클라: 달리기 중 (%s)"), *GetNameSafe(GetOwner()));
		return;
	}

	// 장착 시간이 아직 안 지났으면 예측도 하지 않는다 - 서버(ServerFire_Implementation)가
	// 어차피 거부하는데 여기서 먼저 애니메이션을 재생하면, 그 사이의 "쐈는데 서버는
	// 무시함" 불일치가 다른 조건들과 똑같이 재현된다.
	if (FPlatformTime::Seconds() - EquippedTimeSeconds < EquipTime)
	{
		UE_LOG(LogTemp, Log, TEXT("[ProjectRWW][발사취소] 클라: 장착 직후 (%s)"), *GetNameSafe(GetOwner()));
		return;
	}

	if (CurrentAmmo > 0)
	{
		bAmmoEmptyNotified = false;

		const double Now = FPlatformTime::Seconds();
		const float FireIntervalSeconds = GetFireIntervalSeconds();

		// 이번 호출에서 발사 간격 검사를 통과해 실제로 발사가 일어났는지. 간격이 안 찬 시도(예측 스킵)는
		// 서버 요청만 나가고 발사는 일어나지 않으므로, 저격소총의 발사 후 조준 해제는 이 값이 true일 때만 한다.
		bool bFiredThisCall = false;

		// 서버가 허용하는 실제 발사 간격보다 빠른 클릭은 애니메이션도 재생하지 않는다 -
		// 안 그러면 Semi에서 연타할 때 애니메이션만 매번 나오고 실제 발사(탄 소모/피격)는
		// 서버 쪽 간격 제한에 걸려 뒤처지는 불일치가 생긴다. 다만 이건 순전히 로컬
		// 예측(애니메이션)용 값이라 서버 판정과는 무관하므로, 프레임 지터로 인한
		// 오탐 스킵을 줄이려고 여기도 서버와 같은 비율만큼 살짝 일찍 허용한다.
		constexpr float ClientFireRateToleranceRatio = 0.1f;
		if (Now >= NextAllowedPredictedFireTimeSeconds - FireIntervalSeconds * ClientFireRateToleranceRatio)
		{
			// 다음 허용 시각을 "지금"이 아니라 "이전 허용 시각 + 간격"으로 고정한다 -
			// 프레임 지터로 이번 체크가 살짝 늦게 들어와도 오차가 누적되지 않고, 한 번
			// 밀린다고 다음 발까지 통째로 한 텀 더 밀리지 않는다. 다만 오래 안 쐈다가
			// 다시 쏘는 경우(트리거 첫 입력 포함)까지 밀린 발수만큼 몰아 쏘면 안 되므로
			// Now보다 과거로는 안 잡는다.
			NextAllowedPredictedFireTimeSeconds = FMath::Max(NextAllowedPredictedFireTimeSeconds, Now - MaxFireBacklogSeconds) + FireIntervalSeconds;
			bFiredThisCall = true;

			// 리슨 서버 호스트는 이 오브젝트가 곧 서버 권위 오브젝트이기도 해서 FireShot()에서
			// 이미 UpdateSpread()를 호출한다. 여기서 또 부르면 이중 계산되므로, 권한이 없을 때만
			// (원격 클라이언트일 때만) 크로스헤어 예측용으로 미리 계산한다.
			if (!OwnerPawn->HasAuthority())
			{
				UpdateSpread();

				// 로컬 예측: 서버의 실제 차감(--CurrentAmmo, ServerFire_Implementation)을
				// 기다리지 않고 즉시 반영한다. 안 그러면 마지막 한 발을 쏜 뒤 서버의 "탄
				// 없음" 소식이 리플리케이션으로 돌아오기 전까지, 클라이언트가 여전히
				// CurrentAmmo > 0으로 착각해서 애니메이션을 계속 재생해버린다. 나중에
				// 리플리케이션으로 서버의 진짜 값이 도착하면 그걸로 덮어써지므로 오차는
				// 자동 보정된다.
				--CurrentAmmo;
			}

			if (OwningCharacter)
			{
				OwningCharacter->ReceiveWeaponFire();
			}

			// FullAuto는 클라이언트 자신의 반복 입력(AutoFireTimerHandle)이 매 발마다
			// RequestFire()를 다시 불러서 애니메이션도 자연히 반복되지만, Burst는
			// RequestFire()가 트리거당 한 번뿐이라 나머지 발의 애니메이션을 놓친다.
			// 서버의 FireBurstShot()과 같은 타이밍으로 여기서 따로 재생해준다.
			if (FireMode == TEXT("Burst") && BurstCount > 1)
			{
				if (UWorld* World = GetWorld())
				{
					ClientBurstShotsRemaining = BurstCount - 1;

					const float Interval = BurstShotInterval > 0.0f ? BurstShotInterval : 0.05f;
					World->GetTimerManager().SetTimer(ClientBurstTimerHandle, this, &UMainWeaponComponent::PlayClientBurstShot, Interval, true);
				}
			}

			// Single(및 1점사 Burst)는 이 한 발로 사이클이 끝난다. 방아쇠를 계속 누르고 있어도
			// 더 이상 ReceiveWeaponFire()가 오지 않으므로, 여기서 Stop을 보내지 않으면 BP 반동
			// 컴포넌트의 IsFiring이 true로 남아 버튼을 뗄 때까지 반동이 회복되지 않는다.
			// Burst(2발 이상)는 PlayClientBurstShot()의 마지막 발에서 보낸다.
			const bool bMultiShotBurst = FireMode == TEXT("Burst") && BurstCount > 1;
			if (OwningCharacter && FireMode != TEXT("FullAuto") && !bMultiShotBurst)
			{
				OwningCharacter->ReceiveWeaponFireStopped();
			}
		}
		else
		{
			// 예측(애니메이션)만 생략하고 아래 ServerFire는 그대로 보내므로, 서버 로그의
			// "연사 간격 위반"과 짝을 맞춰 볼 수 있다.
			UE_LOG(LogTemp, Log, TEXT("[ProjectRWW][발사취소] 클라: 예측 스킵(서버 요청은 전송) (%s) 부족한 시간=%.1fms"),
				*GetNameSafe(GetOwner()), (NextAllowedPredictedFireTimeSeconds - Now) * 1000.0);
		}

		// 탄약이 있을 때만 서버에 발사 요청을 보낸다 - 어차피 서버(ServerFire_Implementation)가
		// CurrentAmmo<=0이면 거부하지만, 그건 RPC가 이미 나간 뒤라 대역폭 낭비다. FullAuto로
		// 빈 탄창에서 방아쇠를 계속 누르고 있으면 이 낭비가 매 간격마다 반복된다.
		FVector ViewLocation;
		FRotator ViewRotation;
		OwnerPawn->GetController()->GetPlayerViewPoint(ViewLocation, ViewRotation);

		ServerFire(ViewLocation, ViewRotation.Vector());

		// 저격소총(weapons.json의 WeaponType == SniperRifle)은 실제로 발사된 뒤 조준이 강제로 풀린다.
		// 발사 간격이 안 찬 시도(bFiredThisCall == false)는 해제하지 않는다.
		// 반드시 ServerFire 뒤에 해제해야 한다 - 서버가 탄 퍼짐을 ADS 상태(SpreadADS)로 계산한 다음에
		// Server_SetAiming(false)가 처리되도록 RPC 순서를 보장한다. 홀드/토글 입력 모두 StartADS/StopADS를
		// 거치므로 여기서 StopADS()만 부르면 된다 - 다시 조준하려면 입력을 새로 줘야 한다.
		// 저격소총 발사 후 ADS 강제 해제 스위치. 끄려면 false로 바꾼다.
		constexpr bool bReleaseADSAfterSniperShot = true;
		static const FName SniperRifleType(TEXT("SniperRifle"));
		if (bReleaseADSAfterSniperShot && bFiredThisCall && bIsAiming && WeaponType == SniperRifleType)
		{
			StopADS();
		}
	}
	else if (bJustCancelledSingleReload)
	{
		// 실제로 쏠 탄약은 없지만, 서버가 자기 쪽 Single 재장전 상태 머신을 취소할 수
		// 있게 요청은 그대로 보낸다 - 안 보내면 클라만 끊기고 서버는 계속 재장전을 진행한다.
		FVector ViewLocation;
		FRotator ViewRotation;
		OwnerPawn->GetController()->GetPlayerViewPoint(ViewLocation, ViewRotation);

		ServerFire(ViewLocation, ViewRotation.Vector());
	}
	else if (!bAmmoEmptyNotified)
	{
		bAmmoEmptyNotified = true;

		// 탄약이 떨어진 순간에도 Stop()을 호출해야 한다 - BP 쪽 RecoilComponent의
		// IsLooping이 켜진 채로 남아있으면, 우리가 더 이상 ReceiveWeaponFire()를 안
		// 불러도 Tick 기반 반동 애니메이션이 스스로 계속 재생된다. 버튼을 뗄 때만
		// 호출하던 ReceiveWeaponFireStopped()를 여기서도 호출해서 IsLooping을 꺼준다.
		if (OwningCharacter)
		{
			OwningCharacter->ReceiveWeaponFireStopped();
		}
	}
}

void UMainWeaponComponent::GetSpreadBounds(FVector2D& OutBase, FVector2D& OutMax) const
{
	const double ADSAlpha = GetADSAlpha();
	OutBase.X = FMath::Lerp(SpreadHipfire.X, SpreadADS.X, ADSAlpha);
	OutBase.Y = FMath::Lerp(SpreadHipfire.Y, SpreadADS.Y, ADSAlpha);
	OutMax.X = FMath::Max(FMath::Lerp(MaxSpreadBloomHipfire.X, MaxSpreadBloomADS.X, ADSAlpha), OutBase.X);
	OutMax.Y = FMath::Max(FMath::Lerp(MaxSpreadBloomHipfire.Y, MaxSpreadBloomADS.Y, ADSAlpha), OutBase.Y);
}

FVector2D UMainWeaponComponent::UpdateSpread()
{
	const UWorld* World = GetWorld();
	const double Now = World ? World->GetTimeSeconds() : 0.0;

	FVector2D BaseSpread = FVector2D::ZeroVector;
	FVector2D MaxSpread = FVector2D::ZeroVector;
	GetSpreadBounds(BaseSpread, MaxSpread);

	const double TimeSinceLastShot = Now - LastSpreadUpdateTimeSeconds;
	if (TimeSinceLastShot > SpreadRecoveryDelay)
	{
		// 회복은 축마다 자기 속도로 따로 진행한다.
		const double RecoveryTime = TimeSinceLastShot - SpreadRecoveryDelay;
		CurrentSpreadDegrees.X -= RecoveryTime * SpreadRecoveryRate.X;
		CurrentSpreadDegrees.Y -= RecoveryTime * SpreadRecoveryRate.Y;
	}
	LastSpreadUpdateTimeSeconds = Now;

	// 조준 전환 중에는 기본값/상한이 움직이므로 매번 범위 안으로 맞춘다.
	// 장착 직후의 0도 여기서 기본값이 되고, 회복도 기본값 아래로는 내려가지 않는다.
	CurrentSpreadDegrees.X = FMath::Clamp(CurrentSpreadDegrees.X, BaseSpread.X, MaxSpread.X);
	CurrentSpreadDegrees.Y = FMath::Clamp(CurrentSpreadDegrees.Y, BaseSpread.Y, MaxSpread.Y);
	const FVector2D ShotSpreadDegrees = CurrentSpreadDegrees;

	// 이번 발은 올리기 전 값으로 쏘고, 다음 발부터 반영한다.
	CurrentSpreadDegrees.X = FMath::Min(CurrentSpreadDegrees.X + SpreadIncreasePerShot.X, MaxSpread.X);
	CurrentSpreadDegrees.Y = FMath::Min(CurrentSpreadDegrees.Y + SpreadIncreasePerShot.Y, MaxSpread.Y);

	return ShotSpreadDegrees;
}

FVector UMainWeaponComponent::SampleSpreadDirection(const FVector& AimDirection, const FVector2D& SpreadDegrees)
{
	// 단위 원판에서 균등하게 한 점을 뽑는다(반지름은 sqrt로 보정해야 중심에 몰리지 않는다).
	const double Radius = FMath::Sqrt(FMath::FRand());
	const double Theta = 2.0 * UE_DOUBLE_PI * FMath::FRand();

	// 시선에 수직인 평면(접평면)에서 X = 좌우(Right), Y = 상하(Up) 반경으로 늘려 타원을 만든다.
	// 각도 -> 평면 거리는 tan으로 바꿔서, 화면 위에 그려지는 크로스헤어(tan 기반)와 모양이 일치한다.
	const double OffsetRight = Radius * FMath::Cos(Theta) * FMath::Tan(FMath::DegreesToRadians(SpreadDegrees.X));
	const double OffsetUp = Radius * FMath::Sin(Theta) * FMath::Tan(FMath::DegreesToRadians(SpreadDegrees.Y));

	const FRotationMatrix AimBasis(AimDirection.Rotation());
	const FVector Right = AimBasis.GetScaledAxis(EAxis::Y);
	const FVector Up = AimBasis.GetScaledAxis(EAxis::Z);

	return (AimDirection + Right * OffsetRight + Up * OffsetUp).GetSafeNormal();
}

FVector2D UMainWeaponComponent::GetCurrentSpreadDegreesXY() const
{
	FVector2D BaseSpread = FVector2D::ZeroVector;
	FVector2D MaxSpread = FVector2D::ZeroVector;
	GetSpreadBounds(BaseSpread, MaxSpread);

	// UpdateSpread()와 같은 회복 계산(상태는 바꾸지 않음) - UI의 Current/Max 비율이 실제 산포와 일치한다.
	FVector2D RecoveredSpread = CurrentSpreadDegrees;
	if (const UWorld* World = GetWorld())
	{
		const double TimeSinceLastShot = World->GetTimeSeconds() - LastSpreadUpdateTimeSeconds;
		if (TimeSinceLastShot > SpreadRecoveryDelay)
		{
			const double RecoveryTime = TimeSinceLastShot - SpreadRecoveryDelay;
			RecoveredSpread.X -= RecoveryTime * SpreadRecoveryRate.X;
			RecoveredSpread.Y -= RecoveryTime * SpreadRecoveryRate.Y;
		}
	}

	return FVector2D(FMath::Clamp(RecoveredSpread.X, BaseSpread.X, MaxSpread.X),
		FMath::Clamp(RecoveredSpread.Y, BaseSpread.Y, MaxSpread.Y));
}

FVector2D UMainWeaponComponent::GetMaxSpreadDegreesXY() const
{
	FVector2D BaseSpread = FVector2D::ZeroVector;
	FVector2D MaxSpread = FVector2D::ZeroVector;
	GetSpreadBounds(BaseSpread, MaxSpread);
	return MaxSpread;
}

float UMainWeaponComponent::GetCurrentSpreadDegrees() const
{
	const FVector2D Spread = GetCurrentSpreadDegreesXY();
	return static_cast<float>(FMath::Max(Spread.X, Spread.Y));
}

float UMainWeaponComponent::GetMaxSpreadDegrees() const
{
	const FVector2D Spread = GetMaxSpreadDegreesXY();
	return static_cast<float>(FMath::Max(Spread.X, Spread.Y));
}

void UMainWeaponComponent::RequestReload()
{
	if (!HasWeaponEquipped())
	{
		return;
	}

	// 장착 시간이 아직 안 지났으면 재장전 예측도 하지 않는다 - 서버(Server_Reload_Implementation)가
	// 어차피 거부한다.
	if (FPlatformTime::Seconds() - EquippedTimeSeconds < EquipTime)
	{
		return;
	}

	// 재장전 중엔 조준 상태일 수 없다 - 이미 조준 중이었다면 풀어준다.
	if (bIsAiming)
	{
		StopADS();
	}

	// 재장전을 시작하면 진행 중이던 연사를 확실히 끊는다 - 안 그러면 탄약 0일 때와
	// 같은 이유(IsLooping이 안 꺼짐)로 반동 애니메이션이 재장전 중에도 계속 남아있는다.
	StopFire();

	// 로컬 예측: 서버 응답을 기다리지 않고 즉시 재장전 연출을 시작한다.
	// Server_Reload_Implementation()의 진짜 가드와 맞춰서, 애니메이션만
	// 재생되고 실제로는 거부되는 상황을 줄인다.
	if (CanReload && CurrentAmmo < MagazineSize && !bIsReloading)
	{
		if (AMainCharacter* OwningCharacter = Cast<AMainCharacter>(GetOwner()))
		{
			OwningCharacter->ReceiveReloadStart();
		}

		// Single 타입은 서버와 같은 타이밍으로 로컬 예측 재생 체인을 시작한다.
		if (ReloadType == TEXT("Single"))
		{
			// 서버 BeginLoopStep()의 Empty Start 1발 선반영과 예측 횟수를 맞춘다.
			int32 EffectiveStartAmmo = CurrentAmmo;
			if (EffectiveStartAmmo == 0 && ReloadTime_EmptyAmmoUp >= 0.0f)
			{
				++EffectiveStartAmmo;
			}
			ReloadAmmoRemaining = MagazineSize - EffectiveStartAmmo;
			if (UWorld* World = GetWorld())
			{
				World->GetTimerManager().SetTimer(ClientSingleReloadTimerHandle, this, &UMainWeaponComponent::PlayClientReloadLoopStep, GetReloadStartTime(), false);
			}
		}
	}

	Server_Reload();
}

void UMainWeaponComponent::StartADS()
{
	if (!HasWeaponEquipped())
	{
		return;
	}

	// 재장전 중에는 조준할 수 없다.
	if (bIsReloading)
	{
		return;
	}

	AMainCharacter* OwningCharacter = Cast<AMainCharacter>(GetOwner());

	// 달리기 중에는 조준할 수 없다.
	if (OwningCharacter && OwningCharacter->IsSprinting())
	{
		return;
	}

	// 장착 시간이 아직 안 지났으면 조준 예측도 하지 않는다 - 서버(Server_SetAiming_Implementation)가
	// 어차피 거부한다.
	if (FPlatformTime::Seconds() - EquippedTimeSeconds < EquipTime)
	{
		return;
	}

	// 저격소총(WeaponType == SniperRifle)은 사격 애니메이션이 재생되는 동안 조준할 수 없다.
	// 사격 애니메이션 길이는 발사 간격(1 / FireRate_RPS)에 맞춰져 있어서(BP의 CalcFireMontageRate),
	// 다음 발사가 허용되는 시각(NextAllowedPredictedFireTimeSeconds) 전까지가 곧 애니메이션 구간이다.
	// 서버 쪽 Server_SetAiming은 막지 않는다 - 클라이언트가 막으면 서버로 요청이 가지 않고, 서버 시계와의
	// 미세한 차이로 클라이언트만 조준하고 서버는 거부하는 불일치를 피하기 위해서다.
	static const FName SniperRifleTypeForADS(TEXT("SniperRifle"));
	if (WeaponType == SniperRifleTypeForADS && FPlatformTime::Seconds() < NextAllowedPredictedFireTimeSeconds)
	{
		return;
	}

	// 로컬 예측: 서버 응답을 기다리지 않고 즉시 조준 연출을 시작할 수 있게 한다.
	SetAiming(true);
	Server_SetAiming(true);

	if (OwningCharacter)
	{
		// 이동 속도 계산에 쓰이는 조준 의도. StartADS의 모든 조기 반환(재장전/스프린트/장착 시간)을 통과했을 때만 켜진다.
		if (UPlayerMovementComponent* Movement = OwningCharacter->GetPlayerMovement())
		{
			Movement->SetWantsToAim(true);
		}
		OwningCharacter->ReceiveADSChange(true);
	}
}

void UMainWeaponComponent::StopADS()
{
	SetAiming(false);
	Server_SetAiming(false);

	if (AMainCharacter* OwningCharacter = Cast<AMainCharacter>(GetOwner()))
	{
		if (UPlayerMovementComponent* Movement = OwningCharacter->GetPlayerMovement())
		{
			Movement->SetWantsToAim(false);
		}
		OwningCharacter->ReceiveADSChange(false);
	}
}

void UMainWeaponComponent::Server_SetAiming_Implementation(bool bNewAiming)
{
	// 조준을 켜려는 요청이면 재장전 중인지, 장착 시간이 지났는지 확인한다. 조준 해제(false)는 항상 허용.
	// 스프린트 여부는 여기서 검사하지 않는다 - 서버의 IsSprinting()은 이동 패킷으로 오는 플래그라서 이 RPC보다
	// 늦게 도착할 수 있고(스프린트를 떼자마자 조준하면 잘못 거부됨), 속도 계산은 UPlayerMovementComponent::
	// IsAimingEffective()가 스프린트를 우선해서 이미 막고 있다. 클라이언트 StartADS도 스프린트 중이면 시작하지 않는다.
	if (bNewAiming)
	{
		if (bIsReloading)
		{
			return;
		}

		if (FPlatformTime::Seconds() - EquippedTimeSeconds < EquipTime)
		{
			return;
		}
	}

	SetAiming(bNewAiming);
}

void UMainWeaponComponent::ServerFire_Implementation(const FVector_NetQuantize& TraceStart, const FVector_NetQuantizeNormal& TraceDirection)
{
	// [발사취소] 로그는 발사가 어디서 잘리는지 추적하는 진단용이다. 원인이 확정되면 제거한다.

	// 재장전 중에는 발사를 거부한다 - 단, Single 타입은 재장전 취소가 먼저다. 탄약이
	// 아직 0(Empty Start 도중)이어도 취소 자체는 일어나야 하므로 탄약 체크보다 앞에 둔다.
	if (bIsReloading)
	{
		// 클라이언트 RequestFire()와 같은 정책 - Single 타입만 발사로 재장전을 취소할 수 있다.
		// 지금까지 채운 CurrentAmmo는 그대로 두고 서버 권위 타이머만 끊는다.
		if (ReloadType == TEXT("Single"))
		{
			if (UWorld* World = GetWorld())
			{
				World->GetTimerManager().ClearTimer(ReloadTimerHandle);
				World->GetTimerManager().ClearTimer(ReloadAmmoUpTimerHandle);
			}
			bIsReloading = false;
			bAmmoEmptyNotified = false;
			MulticastReloadEnd(); // 원격 클라이언트도 ReloadEnd로 기울어진 자세를 풀어준다.
		}
		else
		{
			UE_LOG(LogTemp, Log, TEXT("[ProjectRWW][발사취소] 서버: 재장전 중 (%s)"), *GetNameSafe(GetOwner()));
			return;
		}
	}

	if (CurrentAmmo <= 0)
	{
		UE_LOG(LogTemp, Log, TEXT("[ProjectRWW][발사취소] 서버: 탄약 없음 (%s)"), *GetNameSafe(GetOwner()));
		return;
	}

	// 스프린트 여부는 서버에서 검사하지 않는다 - 서버의 IsSprinting()은 이동 패킷으로 오는 플래그라서
	// 이 RPC보다 늦게 도착할 수 있다(스프린트를 풀자마자 쏘면 첫 발이 잘못 거부됨). 클라이언트의
	// RequestFire()가 이미 스프린트 중이면 발사를 보내지 않는다.

	const double Now = FPlatformTime::Seconds();
	const float FireIntervalSeconds = GetFireIntervalSeconds();

	// 네트워크 지연/지터로 클라이언트의 발사 요청이 서버에 도착하는 시각이 몇 ms
	// 늦어질(또는 일찍 도착할) 수 있다. 검사할 때만 간격의 10%만큼 살짝 일찍
	// 허용해서 지터로 인한 오탐 거부를 줄인다 - 다음 허용 시각(NextAllowedFireTimeSeconds)은
	// 항상 정확한 FireIntervalSeconds로 갱신되므로, 이 여유가 연사 속도 자체를
	// 앞당기지는 않는다.
	constexpr float ServerFireRateToleranceRatio = 0.1f;
	if (Now < NextAllowedFireTimeSeconds - FireIntervalSeconds * ServerFireRateToleranceRatio)
	{
		// "너무 이른 정도"가 허용오차를 넘은 만큼이 도착 지터/뭉침의 크기다.
		UE_LOG(LogTemp, Log, TEXT("[ProjectRWW][발사취소] 서버: 연사 간격 위반 (%s) 너무 이른 정도=%.1fms, 간격=%.1fms, 허용오차=%.1fms"),
			*GetNameSafe(GetOwner()),
			(NextAllowedFireTimeSeconds - Now) * 1000.0,
			FireIntervalSeconds * 1000.0,
			FireIntervalSeconds * ServerFireRateToleranceRatio * 1000.0);
		return;
	}

	if (Now - EquippedTimeSeconds < EquipTime)
	{
		UE_LOG(LogTemp, Log, TEXT("[ProjectRWW][발사취소] 서버: 장착 직후 (%s)"), *GetNameSafe(GetOwner()));
		return;
	}

	// 다음 허용 시각을 "지금"이 아니라 "이전 허용 시각 + 간격"으로 고정한다 -
	// 이유는 RequestFire()의 같은 패턴 주석 참고.
	NextAllowedFireTimeSeconds = FMath::Max(NextAllowedFireTimeSeconds, Now - MaxFireBacklogSeconds) + FireIntervalSeconds;
	--CurrentAmmo;
	FireShot(TraceStart, TraceDirection);

	// Burst는 첫 발 이후 나머지 (BurstCount - 1)발을 BurstShotInterval 간격으로 이어서 쏜다.
	// 조준 방향은 저장해두지 않고, FireBurstShot에서 매번 그 순간의 실시간 방향을 다시 읽는다.
	if (FireMode == TEXT("Burst") && BurstCount > 1)
	{
		if (UWorld* World = GetWorld())
		{
			PendingBurstShotsRemaining = BurstCount - 1;

			const float Interval = BurstShotInterval > 0.0f ? BurstShotInterval : 0.05f;
			World->GetTimerManager().SetTimer(BurstTimerHandle, this, &UMainWeaponComponent::FireBurstShot, Interval, true);
		}
	}
}

void UMainWeaponComponent::FireBurstShot()
{
	UWorld* World = GetWorld();
	if (!World || PendingBurstShotsRemaining <= 0 || CurrentAmmo <= 0)
	{
		if (World)
		{
			World->GetTimerManager().ClearTimer(BurstTimerHandle);
		}
		return;
	}

	--PendingBurstShotsRemaining;
	--CurrentAmmo;

	const APawn* OwnerPawn = Cast<APawn>(GetOwner());
	if (OwnerPawn && OwnerPawn->GetController())
	{
		FVector ViewLocation;
		FRotator ViewRotation;
		OwnerPawn->GetController()->GetPlayerViewPoint(ViewLocation, ViewRotation);
		FireShot(ViewLocation, ViewRotation.Vector());
	}

	if (PendingBurstShotsRemaining <= 0)
	{
		World->GetTimerManager().ClearTimer(BurstTimerHandle);
	}
}

void UMainWeaponComponent::PlayClientBurstShot()
{
	UWorld* World = GetWorld();
	if (!World || ClientBurstShotsRemaining <= 0)
	{
		if (World)
		{
			World->GetTimerManager().ClearTimer(ClientBurstTimerHandle);
		}
		return;
	}

	--ClientBurstShotsRemaining;

	// 버스트의 2번째 발부터는 RequestFire()를 거치지 않아서, 원격 클라이언트의 퍼짐(크로스헤어) 예측이
	// 첫 발에서만 늘어났다. 서버는 FireBurstShot() → FireShot()에서 매 발마다 UpdateSpread()를 부르므로,
	// 클라이언트도 같은 시점에 한 번씩 예측해서 맞춘다. 리슨 서버 호스트는 이 오브젝트가 곧 서버 권위
	// 오브젝트라 FireShot()이 이미 부르므로 중복 계산하지 않도록 권한이 없을 때만 부른다(RequestFire와 같은 규칙).
	if (const APawn* BurstOwnerPawn = Cast<APawn>(GetOwner()))
	{
		if (!BurstOwnerPawn->HasAuthority())
		{
			UpdateSpread();
		}
	}

	if (AMainCharacter* OwningCharacter = Cast<AMainCharacter>(GetOwner()))
	{
		OwningCharacter->ReceiveWeaponFire();
	}

	if (ClientBurstShotsRemaining <= 0)
	{
		World->GetTimerManager().ClearTimer(ClientBurstTimerHandle);

		// 점사 한 사이클이 끝났다. 버튼을 계속 누르고 있어도 반동이 회복되도록 Stop을 보낸다
		// (RequestFire()의 Single 처리와 같은 이유).
		if (AMainCharacter* OwningCharacter = Cast<AMainCharacter>(GetOwner()))
		{
			OwningCharacter->ReceiveWeaponFireStopped();
		}
	}
}

void UMainWeaponComponent::FireShot(const FVector_NetQuantize& TraceStart, const FVector_NetQuantizeNormal& TraceDirection)
{
	// 이번 발의 산포각(X = 좌우, Y = 상하)을 정한다. 한 발(트리거 한 번)당 딱 한 번만 계산해야 한다 — 펠릿마다 다시
	// 계산하면 블룸이 펠릿 수만큼 잘못 누적된다. 펠릿은 모두 이 산포 타원 안에서 각자 방향을 뽑는다.
	const FVector2D SpreadDegrees = UpdateSpread();

	AController* InstigatorController = Cast<APawn>(GetOwner())->GetController();
	bool bAnyHit = false;
	TArray<FHitEffectData> HitEffects; // 펠릿마다의 명중 결과 - 루프가 끝난 뒤 멀티캐스트 한 번으로 보낸다.
	bool bAnyCharacterHit = false; // 이번 발사에서 캐릭터가 한 번이라도 맞았는지 - 타격 연출은 발사당 한 번만 보낸다.
	bool bAnyHeadshot = false;

	// 맞은 사람별 이번 발사의 총 피해량과 헤드샷 여부 - 샷건 펠릿이 여러 개 맞아도 피격 연출은 사람당 한 번만 보낸다.
	struct FVictimHit
	{
		float Damage = 0.0f;
		bool bHeadshot = false;
	};
	TMap<AMainPlayerController*, FVictimHit> VictimHits;

	// 펠릿마다 공용 산포각 안에서 독립적으로 방향을 뽑아 쏜다. 일반 무기는 PelletCount=1이라
	// 루프가 한 번만 돌고, 샷건은 같은 루프가 여러 번 돌 뿐 별도 필드나 경로가 없다.
	for (int32 PelletIndex = 0; PelletIndex < PelletCount; ++PelletIndex)
	{
		const FVector PelletDirection = SampleSpreadDirection(TraceDirection, SpreadDegrees);
		const FVector TraceEnd = TraceStart + PelletDirection * MaxRange;

		FHitResult HitResult;
		AActor* HitActor = nullptr;
		bool bHit = false;
		bool bHeadshot = false;
		bool bHitCharacter = false;
		FCollisionQueryParams QueryParams;
		QueryParams.AddIgnoredActor(GetOwner());
		QueryParams.bReturnPhysicalMaterial = true; // 명중 효과가 표면 종류(흙/콘크리트 등)를 구분하려면 필요하다.

		// 1차 판정은 캡슐(싸다)로 "어느 캐릭터가 맞았는지"만 찾고, 캐릭터가 맞았으면 2차로 그 전신 메시의
		// 뼈 충돌체를 쏴서 정확한 부위를 판정한다. 캡슐에만 스치고 몸엔 안 맞았으면 그 캐릭터를 무시하고
		// 같은 궤적으로 다시 쏴서 뒤의 벽/다른 캐릭터를 찾는다. 겹친 캐릭터가 많아도 무한히 돌지 않도록
		// 횟수를 제한한다.
		static constexpr int32 MaxPassThroughCount = 4;
		for (int32 Attempt = 0; Attempt < MaxPassThroughCount; ++Attempt)
		{
			FHitResult CapsuleHit;
			if (!GetWorld()->LineTraceSingleByChannel(CapsuleHit, TraceStart, TraceEnd, ECC_Pawn, QueryParams) || !CapsuleHit.GetActor())
			{
				break; // 아무것도 안 맞음
			}

			const ACharacter* HitCharacter = Cast<ACharacter>(CapsuleHit.GetActor());
			if (!HitCharacter)
			{
				// 벽, 파괴물 등 - 그대로 맞은 것으로 본다.
				HitResult = CapsuleHit;
				HitActor = CapsuleHit.GetActor();
				bHit = true;
				break;
			}

			USkeletalMeshComponent* HitMesh = nullptr;
			TArray<USkeletalMeshComponent*> CharacterMeshes;
			HitCharacter->GetComponents<USkeletalMeshComponent>(CharacterMeshes);
			for (USkeletalMeshComponent* MeshComp : CharacterMeshes)
			{
				if (MeshComp->GetFName() == HitMeshComponentName)
				{
					HitMesh = MeshComp;
					break;
				}
			}

			if (HitMesh)
			{
				// 전용 서버는 화면에 안 그려서 본 위치를 갱신하지 않으므로, 맞은 캐릭터만 이 순간에 갱신한다.
				HitMesh->RefreshBoneTransforms();

				FHitResult MeshHit;
				if (HitMesh->LineTraceComponent(MeshHit, TraceStart, TraceEnd, QueryParams))
				{
					HitResult = MeshHit; // 이펙트가 캡슐 표면이 아니라 몸의 명중 지점에 찍히게 한다.
					HitActor = CapsuleHit.GetActor();
					bHeadshot = (MeshHit.BoneName == HeadBoneName);
					bHitCharacter = true;
					bHit = true;
					break;
				}
			}

			// 몸에는 안 맞았다 - 이 캐릭터는 무시하고 같은 궤적으로 다시 쏜다.
			QueryParams.AddIgnoredActor(CapsuleHit.GetActor());
		}

		if (bHit)
		{
			const float HitDistance = FVector::Dist(TraceStart, HitResult.ImpactPoint);
			UE_LOG(LogTemp, Log, TEXT("[ProjectRWW] %s hit %s at distance %.1f (pellet %d/%d)%s"),
				*GetNameSafe(GetOwner()), *GetNameSafe(HitActor), HitDistance, PelletIndex + 1, PelletCount,
				bHeadshot ? TEXT(" HEADSHOT") : TEXT(""));

			// 부위 정보(BoneName 등)를 함께 넘기는 ApplyPointDamage를 쓴다 - 기존 OnTakeAnyDamage 바인딩도 그대로 호출된다.
			const float AppliedDamage = bHeadshot ? Damage * HeadshotMultiplier : Damage;
			const float ActualDamage = UGameplayStatics::ApplyPointDamage(HitActor, AppliedDamage, PelletDirection, HitResult, InstigatorController, GetOwner(), UDamageType::StaticClass());
			bAnyHit = true;

			// 퍽으로 막힌 총알(받은 피해 0)은 피격 연출과 타격 확인을 보내지 않는다. 막기 큐가 대신 알린다.
			if (bHitCharacter && ActualDamage > 0.0f)
			{
				bAnyCharacterHit = true;
				bAnyHeadshot |= bHeadshot;

				// 피해를 적용한 뒤에 컨트롤러를 얻는다 - 이 총알에 죽었다면 사망 처리가 컨트롤러를 폰에서 분리해서
				// null이 되고, 죽은 사람에게는 피격 연출을 보내지 않으니 그대로 건너뛰면 된다(사망 UI가 화면을 가져간다).
				if (const APawn* HitPawn = Cast<APawn>(HitActor))
				{
					if (AMainPlayerController* VictimController = Cast<AMainPlayerController>(HitPawn->GetController()))
					{
						FVictimHit& Entry = VictimHits.FindOrAdd(VictimController);
						Entry.Damage += AppliedDamage;
						Entry.bHeadshot |= bHeadshot;
					}
				}
			}
		}

		// 펠릿마다 각자의 궤적을 그려야 샷건 특유의 흩어지는 모습이 보인다 - 펠릿별 결과를 배열에 모아 두었다가
		// 루프가 끝난 뒤 한 번에 보낸다.
		FHitEffectData& Effect = HitEffects.AddDefaulted_GetRef();
		Effect.TraceEnd = bHit ? HitResult.ImpactPoint : TraceEnd;
		Effect.ImpactNormal = bHit ? HitResult.ImpactNormal : FVector::UpVector;
		Effect.Direction = PelletDirection;
		Effect.SurfaceType = UGameplayStatics::GetSurfaceType(HitResult);

		// 캐릭터가 아닌 물체가 물리 시뮬레이션 중이면 표시한다(서버가 물리를 돌리므로 정확히 안다).
		const UPrimitiveComponent* HitComponent = HitResult.GetComponent();
		Effect.bHitSimulatingObject = bHit && !bHitCharacter && HitComponent && HitComponent->IsSimulatingPhysics();
		Effect.bHit = bHit;
		Effect.bHitCharacter = bHitCharacter;
		Effect.bHeadshot = bHeadshot;
	}

	MulticastPlayFireEffects(TraceStart, HitEffects);

	// 쏜 사람에게는 타격 연출을, 맞은 사람들에게는 각자의 피격 연출을 보낸다(발사당 한 번씩).
	if (bAnyCharacterHit)
	{
		if (AMainPlayerController* ShooterController = Cast<AMainPlayerController>(InstigatorController))
		{
			ShooterController->Client_OnHitConfirmed(bAnyHeadshot);
		}
	}
	for (const TPair<AMainPlayerController*, FVictimHit>& Pair : VictimHits)
	{
		Pair.Key->Client_OnDamaged(GetOwner()->GetActorLocation(), Pair.Value.Damage, Pair.Value.bHeadshot);
	}

	if (!bAnyHit)
	{
		UE_LOG(LogTemp, Log, TEXT("[ProjectRWW] %s fired and missed"), *GetNameSafe(GetOwner()));
	}
}

bool UMainWeaponComponent::ServerFire_Validate(const FVector_NetQuantize& TraceStart, const FVector_NetQuantizeNormal& TraceDirection)
{
	return true;
}

void UMainWeaponComponent::Server_Reload_Implementation()
{
	if (!CanReload || CurrentAmmo >= MagazineSize || bIsReloading)
	{
		return;
	}

	if (FPlatformTime::Seconds() - EquippedTimeSeconds < EquipTime)
	{
		return;
	}

	UGameInstance* GameInstance = GetWorld()->GetGameInstance();
	UWeaponDataManager* WeaponDataManager = GameInstance ? GameInstance->GetSubsystem<UWeaponDataManager>() : nullptr;

	float RequiredMana = 0.0f;
	if (!WeaponDataManager || !WeaponDataManager->GetRequiredReloadMana(WeaponIndex, CurrentAmmo, RequiredMana))
	{
		return;
	}

	AMainCharacter* OwnerCharacter = Cast<AMainCharacter>(GetOwner());
	AMainPlayerState* MainPS = OwnerCharacter ? OwnerCharacter->GetPlayerState<AMainPlayerState>() : nullptr;
	UAbilitySystemComponent* ASC = MainPS ? MainPS->GetAbilitySystemComponent() : nullptr;
	UMainAttributeSet* AttrSet = MainPS ? MainPS->GetMainAttributeSet() : nullptr;

	if (!ASC || !AttrSet || AttrSet->GetMana() < RequiredMana)
	{
		return;
	}

	FGameplayEffectContextHandle Context = ASC->MakeEffectContext();
	FGameplayEffectSpecHandle CostSpec = ASC->MakeOutgoingSpec(UGE_ManaCost::StaticClass(), 1.0f, Context);
	CostSpec.Data->SetSetByCallerMagnitude(MainGameplayTags::Data_ManaCost.GetTag(), -RequiredMana);
	ASC->ApplyGameplayEffectSpecToSelf(*CostSpec.Data);

	bIsReloading = true;
	SetAiming(false); // 재장전 중엔 조준 상태일 수 없다 - 서버 권위로 강제 해제
	                  // (리플리케이트되어 OnRep_IsAiming이 원격 클라이언트 조준 해제 연출도 처리한다).
	ReloadStartTimeSeconds = GetWorld()->GetTimeSeconds();

	if (ReloadType == TEXT("Single"))
	{
		int32 EffectiveStartAmmo = CurrentAmmo;
		if (EffectiveStartAmmo == 0)
		{
			++EffectiveStartAmmo;
		}
		ReloadTotalDuration = GetReloadStartTime() + (MagazineSize - EffectiveStartAmmo) * ReloadTime_Loop;
	}
	else
	{
		ReloadTotalDuration = GetEffectiveReloadTime();
	}

	if (UWorld* World = GetWorld())
	{
		// 진행 중이던 버스트의 남은 발을 여기서 확실히 끊는다 - 안 그러면
		// bIsReloading이 true가 된 뒤에도 FireBurstShot()이 이 값을 확인하지
		// 않아서 서버가 남은 발을 계속 실제로 쏴버린다(대미지/탄약 소모 포함).
		World->GetTimerManager().ClearTimer(BurstTimerHandle);
		PendingBurstShotsRemaining = 0;

		// 탄창이 완전히 빈 상태였다면(재장전 시작 시점 기준) 더 긴 ReloadTime_Empty를 쓴다 -
		// BP_TacticalShooterWeapon::OnReload의 GetEffectiveReloadTime() 호출과 반드시 같은
		// 값을 써야 애니메이션 도중에 탄창이 채워지는 어긋남이 생기지 않는다(로직은
		// GetEffectiveReloadTime()에 한 곳으로 모아 중복을 없앴다).
		if (ReloadType == TEXT("Single"))
		{
			StartSingleReload();
		}
		else
		{
			World->GetTimerManager().SetTimer(ReloadTimerHandle, this, &UMainWeaponComponent::CompleteReload, GetEffectiveReloadTime(), false);
		}
	}
}

void UMainWeaponComponent::CompleteReload()
{
	bIsReloading = false;
	CurrentAmmo = MagazineSize;
	bAmmoEmptyNotified = false;
}

void UMainWeaponComponent::StartSingleReload()
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().SetTimer(ReloadTimerHandle, this, &UMainWeaponComponent::BeginLoopStep, GetReloadStartTime(), false);

		// Empty Start가 탄약을 선반영하는 무기만(ReloadTime_EmptyAmmoUp >= 0) Start 애니메이션
		// 도중 별도 타이밍에 첫 발을 채운다. -1이면 이 무기는 Empty Start에 장전 동작이 없다는
		// 뜻이라 아무것도 안 하고, 첫 발은 그냥 첫 Loop에서 채워진다.
		if (CurrentAmmo == 0 && ReloadTime_EmptyAmmoUp >= 0.0f)
		{
			World->GetTimerManager().SetTimer(ReloadAmmoUpTimerHandle, this, &UMainWeaponComponent::IncrementReloadAmmo, ReloadTime_EmptyAmmoUp, false);
		}
	}
}

void UMainWeaponComponent::BeginLoopStep()
{
	// 발사로 이미 취소됐는데 타이머가 남아있던 경우의 방어 코드.
	if (!bIsReloading)
	{
		return;
	}

	MulticastReloadLoop(); // 원격 클라이언트에게 지금 이 루프 애니메이션을 재생하라고 알린다.

	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().SetTimer(ReloadAmmoUpTimerHandle, this, &UMainWeaponComponent::IncrementReloadAmmo, ReloadTime_LoopAmmoUp, false);
		World->GetTimerManager().SetTimer(ReloadTimerHandle, this, &UMainWeaponComponent::EndLoopStep, ReloadTime_Loop, false);
	}
}

void UMainWeaponComponent::EndLoopStep()
{
	if (!bIsReloading)
	{
		return;
	}

	if (CurrentAmmo >= MagazineSize)
	{
		// End는 Loop와 달리 여기서 더 대기할 이유가 없다 - 마지막 탄이 약실에 들어간
		// 순간 발사 가능해야 하고(Loop처럼 발사로 끊겨도 되는 후속 연출), End 애니메이션도
		// 그 즉시 재생돼야 한다(대기 후 재생하면 그 사이 아무 것도 안 보이는 공백이 생김).
		EndSingleReload();
	}
	else
	{
		// 다음 루프 애니메이션을 즉시 시작한다 - 여기서 또 ReloadTime_Loop초를 기다리면
		// 한 발당 ReloadTime_Loop가 두 번(이 대기 + BeginLoopStep이 여는 대기) 들어가서
		// 실제 재장전 속도가 의도한 것의 절반으로 느려진다.
		BeginLoopStep();
	}
}

void UMainWeaponComponent::IncrementReloadAmmo()
{
	if (!bIsReloading)
	{
		return;
	}

	++CurrentAmmo;
}

void UMainWeaponComponent::MulticastReloadLoop_Implementation()
{
	if (GetOwner() && !GetOwner()->HasLocalNetOwner())
	{
		if (AMainCharacter* OwningCharacter = Cast<AMainCharacter>(GetOwner()))
		{
			OwningCharacter->ReceiveReloadLoop();
		}
	}
}

void UMainWeaponComponent::EndSingleReload()
{
	bIsReloading = false;
	bAmmoEmptyNotified = false;
	MulticastReloadEnd();
}

void UMainWeaponComponent::PlayClientReloadLoopStep()
{
	if (!bIsReloading)
	{
		return;
	}

	if (AMainCharacter* OwningCharacter = Cast<AMainCharacter>(GetOwner()))
	{
		OwningCharacter->ReceiveReloadLoop();
	}

	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	--ReloadAmmoRemaining;
	if (ReloadAmmoRemaining > 0)
	{
		World->GetTimerManager().SetTimer(ClientSingleReloadTimerHandle, this, &UMainWeaponComponent::PlayClientReloadLoopStep, ReloadTime_Loop, false);
	}
	else
	{
		// 마지막 루프 애니메이션이 다 재생될 때까지(ReloadTime_Loop) 기다린 뒤 End를 즉시
		// 재생한다 - 서버(EndLoopStep -> EndSingleReload 즉시 호출)와 같은 타이밍.
		World->GetTimerManager().SetTimer(ClientSingleReloadTimerHandle, this, &UMainWeaponComponent::PlayClientReloadEndStep, ReloadTime_Loop, false);
	}
}

void UMainWeaponComponent::PlayClientReloadEndStep()
{
	if (AMainCharacter* OwningCharacter = Cast<AMainCharacter>(GetOwner()))
	{
		OwningCharacter->ReceiveReloadEnd();
	}
}

void UMainWeaponComponent::MulticastReloadEnd_Implementation()
{
	if (GetOwner() && !GetOwner()->HasLocalNetOwner())
	{
		if (AMainCharacter* OwningCharacter = Cast<AMainCharacter>(GetOwner()))
		{
			OwningCharacter->ReceiveReloadEnd();
		}
	}
}

void UMainWeaponComponent::OnRep_IsReloading()
{
	if (bIsReloading)
	{
		if (UWorld* World = GetWorld())
		{
			ReloadStartTimeSeconds = World->GetTimeSeconds();
		}

		if (ReloadType == TEXT("Single"))
		{
			int32 EffectiveStartAmmo = CurrentAmmo;
			if (EffectiveStartAmmo == 0)
			{
				++EffectiveStartAmmo;
			}
			ReloadTotalDuration = GetReloadStartTime() + (MagazineSize - EffectiveStartAmmo) * ReloadTime_Loop;
		}
		else
		{
			ReloadTotalDuration = GetEffectiveReloadTime();
		}

		// 본인 클라이언트는 RequestReload()에서 이미 로컬 예측으로 애니메이션을
		// 시작했으니 여기서 또 부르면 안 된다 - 다른 플레이어의 재장전을 보는
		// 원격 클라이언트를 위한 경로다.
		if (GetOwner() && !GetOwner()->HasLocalNetOwner())
		{
			if (AMainCharacter* OwningCharacter = Cast<AMainCharacter>(GetOwner()))
			{
				OwningCharacter->ReceiveReloadStart();
			}
		}
	}
}

float UMainWeaponComponent::GetReloadProgress() const
{
	if (!bIsReloading || ReloadTotalDuration <= 0.0f)
	{
		return 0.0f;
	}

	const UWorld* World = GetWorld();
	if (!World)
	{
		return 0.0f;
	}

	const float ElapsedTime = World->GetTimeSeconds() - ReloadStartTimeSeconds;
	return FMath::Clamp(ElapsedTime / ReloadTotalDuration, 0.0f, 1.0f);
}

float UMainWeaponComponent::GetBaseReloadTime() const
{
	if (const FBaseReloadTime* Found = BaseReloadTimeTable.Find(WeaponIndex))
	{
		return Found->Time;
	}
	return ReloadTime; // 표에 없는 무기는 비율 1.0(원래 속도)으로 폴백
}

float UMainWeaponComponent::GetBaseReloadTime_Empty() const
{
	if (const FBaseReloadTime* Found = BaseReloadTimeTable.Find(WeaponIndex))
	{
		return Found->TimeEmpty;
	}
	return ReloadTime_Empty;
}

float UMainWeaponComponent::GetEffectiveReloadTime() const
{
	return (CurrentAmmo == 0 && ReloadTime_Empty > 0.0f) ? ReloadTime_Empty : ReloadTime;
}

float UMainWeaponComponent::GetReloadPlayRate() const
{
	const float BaseTime = (CurrentAmmo == 0 && ReloadTime_Empty > 0.0f) ? GetBaseReloadTime_Empty() : GetBaseReloadTime();
	return BaseTime / FMath::Max(GetEffectiveReloadTime(), 0.01f);
}

float UMainWeaponComponent::GetReloadStartTime() const
{
	return (CurrentAmmo == 0 && ReloadTime_Empty > 0.0f) ? ReloadTime_Empty : ReloadTime_Start;
}

void UMainWeaponComponent::MulticastPlayFireEffects_Implementation(const FVector_NetQuantize& TraceStart, const TArray<FHitEffectData>& Hits)
{
	AMainCharacter* ShooterCharacter = Cast<AMainCharacter>(GetOwner());

	for (const FHitEffectData& Hit : Hits)
	{
		if (CVarDebugFireLines.GetValueOnGameThread() != 0)
		{
			DrawDebugLine(GetWorld(), TraceStart, Hit.TraceEnd, Hit.bHit ? FColor::Green : FColor::Red, false, 20.0f, 0, 0.5f);
		}

		// [BulletTracer] begin
		// 탄도 궤적(Trail)은 맞았든 빗나갔든 탄마다 그려야 하므로 명중 여부와 상관없이 호출한다.
		// 전용 서버에는 화면이 없어서 건너뛴다(아래 명중 효과와 같은 판별).
		if (ShooterCharacter && GetWorld() && GetWorld()->GetNetMode() != NM_DedicatedServer)
		{
			ShooterCharacter->ReceiveBulletTracer(TraceStart, Hit.TraceEnd);
		}
		// [BulletTracer] end

		// 명중 효과는 화면이 있는 쪽에서만 의미가 있다. 쏜 사람 본인 화면에도 나오도록 오너 여부는 따지지 않는다
		// (발사 애니메이션과 달리 명중은 서버 판정 결과라 로컬 예측이 없다).
		// IsRunningDedicatedServer()는 에디터 PIE의 서버 월드에서는 false라서, 월드의 넷모드로 판별한다.
		if (Hit.bHit && ShooterCharacter && GetWorld() && GetWorld()->GetNetMode() != NM_DedicatedServer)
		{
			ShooterCharacter->ReceiveHitEffect(Hit.TraceEnd, Hit.ImpactNormal, Hit.Direction, Hit.SurfaceType, Hit.bHitCharacter, Hit.bHeadshot, Hit.bHitSimulatingObject);
		}
	}

	// 본인은 RequestFire()에서 이미 로컬 예측으로 재생했으니 원격 클라이언트일 때만
	// 재생한다. Single/Burst/FullAuto 전부 FireShot()을 거쳐 여기로 오므로, 실제
	// 발사 횟수와 정확히 맞아떨어진다.
	if (GetOwner() && !GetOwner()->HasLocalNetOwner())
	{
		if (AMainCharacter* OwningCharacter = Cast<AMainCharacter>(GetOwner()))
		{
			OwningCharacter->ReceiveWeaponFire();
		}
	}
}

void UMainWeaponComponent::Server_StopFire_Implementation()
{
	MulticastWeaponFireStopped();
}

void UMainWeaponComponent::MulticastWeaponFireStopped_Implementation()
{
	if (GetOwner() && !GetOwner()->HasLocalNetOwner())
	{
		if (AMainCharacter* OwningCharacter = Cast<AMainCharacter>(GetOwner()))
		{
			OwningCharacter->ReceiveWeaponFireStopped();
		}
	}
}

void UMainWeaponComponent::OnRep_IsAiming()
{
	// 복제로 이미 새 값이 덮어써진 상태라, 이전 상태 기준으로 전환 시점의 진행도를 복원한다.
	ADSAlphaAtChange = CalcADSAlpha(!bIsAiming);
	if (const UWorld* World = GetWorld())
	{
		ADSChangeTimeSeconds = World->GetTimeSeconds();
	}

	if (AMainCharacter* OwningCharacter = Cast<AMainCharacter>(GetOwner()))
	{
		if (!GetOwner()->HasLocalNetOwner())
		{
			OwningCharacter->ReceiveADSChange(bIsAiming);
		}
		else if (!bIsAiming)
		{
			// 서버가 강제로 조준을 풀었을 때(재장전 시작, 무기/아이템 교체 등) 오너도 의도 플래그를 꺼야 다음 이동 패킷이 "조준 아님"을 싣는다.
			if (UPlayerMovementComponent* Movement = OwningCharacter->GetPlayerMovement())
			{
				Movement->SetWantsToAim(false);
			}
			// 오너 본인이 StopADS()로 푼 경우는 서버 값과 로컬 값이 같아 OnRep이 오지 않으므로, 여기까지 왔다면
			// 서버가 강제로 푼 것이다. 이때 시점(ADS 연출)도 같이 풀지 않으면 우클릭을 뗄 때까지 ADS가 남는다.
			OwningCharacter->ReceiveADSChange(false);
		}
	}
}

float UMainWeaponComponent::CalcADSAlpha(bool bAimingState) const
{
	const float Target = bAimingState ? 1.0f : 0.0f;
	const UWorld* World = GetWorld();
	if (!World || ADSSpeed <= 0.0f)
	{
		return Target; // 시간이 0이면 즉시 전환
	}

	const float Delta = static_cast<float>(World->GetTimeSeconds() - ADSChangeTimeSeconds) / ADSSpeed;
	return bAimingState
		? FMath::Min(1.0f, ADSAlphaAtChange + Delta)
		: FMath::Max(0.0f, ADSAlphaAtChange - Delta);
}

float UMainWeaponComponent::GetADSAlpha() const
{
	return CalcADSAlpha(bIsAiming);
}

void UMainWeaponComponent::SetAiming(bool bNewAiming)
{
	if (bIsAiming == bNewAiming)
	{
		return;
	}

	ADSAlphaAtChange = GetADSAlpha(); // 값이 바뀌기 전에 계산해야 한다
	if (const UWorld* World = GetWorld())
	{
		ADSChangeTimeSeconds = World->GetTimeSeconds();
	}
	bIsAiming = bNewAiming;
}

void UMainWeaponComponent::OnRep_CurrentAmmo()
{
	// TODO: 탄약 UI 갱신 등, 클라이언트 반응 로직이 필요해지면 여기에 추가
	// (Single 타입 ReloadLoop 애니메이션 신호는 이제 MulticastReloadLoop()가 전담한다 -
	// 탄약은 그 루프가 끝난 뒤에야 바뀌므로 더 이상 여기서 트리거하면 안 된다.)
}

void UMainWeaponComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(UMainWeaponComponent, CurrentAmmo);
	DOREPLIFETIME(UMainWeaponComponent, MagazineSize);

	// 재장전/조준 애니메이션은 남에게도 보여야 하므로(OnRep_IsReloading/OnRep_IsAiming의
	// 원격 클라이언트 경로), 탄약 수치와 달리 전체 공개로 리플리케이트한다.
	DOREPLIFETIME(UMainWeaponComponent, bIsReloading);
	DOREPLIFETIME(UMainWeaponComponent, bIsAiming);

	DOREPLIFETIME(UMainWeaponComponent, WeaponIndex);

	// 읽기용 - 트리거 역할은 아래 ReplicationSequence가 담당한다.
	DOREPLIFETIME(UMainWeaponComponent, EquippedSlotIndex);
	DOREPLIFETIME(UMainWeaponComponent, ReplicationSequence);

	DOREPLIFETIME(UMainWeaponComponent, ActiveItemIndex);
}
