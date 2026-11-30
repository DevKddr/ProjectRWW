// Copyright Epic Games, Inc. All Rights Reserved.

#include "WeaponPanelWidget.h"
#include "Combat/MainWeaponComponent.h"
#include "Items/ItemDataManager.h"
#include "Player/MainCharacter.h"
#include "Weapons/WeaponDataManager.h"
#include "Engine/GameInstance.h"

void UWeaponPanelWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);

	const AMainCharacter* Character = Cast<AMainCharacter>(GetOwningPlayerPawn());
	const UMainWeaponComponent* Weapon = Character ? Character->WeaponComponent.Get() : nullptr;

	const bool bHasWeapon = Weapon && Weapon->HasWeaponEquipped() && Weapon->GetMagazineSize() > 0;
	if (!SentShown.IsSet() || SentShown.GetValue() != bHasWeapon)
	{
		SentShown = bHasWeapon;
		ReceiveShownChanged(bHasWeapon);
	}
	if (!bHasWeapon)
	{
		ShownWeapon = NAME_None;
		return;
	}

	const int32 Ammo = Weapon->GetCurrentAmmo();
	const int32 Magazine = Weapon->GetMagazineSize();

	if (Weapon->GetWeaponIndex() != ShownWeapon
		|| Weapon->GetFireMode() != ShownFireMode || Magazine != ShownMagazine
		|| Weapon->GetActiveWeaponActor() != ShownHandActor.Get())
	{
		SendWeaponInfo(*Weapon);
	}

	if (Ammo != ShownAmmo)
	{
		ShownAmmo = Ammo;
		ReceiveAmmoChanged(Ammo);
	}

	const float AmmoRatio = FMath::Clamp(static_cast<float>(Ammo) / Magazine, 0.0f, 1.0f);
	const bool bReloading = Weapon->IsReloading();
	if (bReloading && !bWasReloading)
	{
		ReloadStartRatio = AmmoRatio;
	}
	if (!bReloading && bWasReloading && Ammo >= Magazine)
	{
		ReceiveReloadCompleted();
	}
	bWasReloading = bReloading;

	// 탄창째 장전은 진행률만큼 부드럽게, 한 발씩 장전은 탄이 들어간 만큼 칸칸이 채운다.
	float Ratio = AmmoRatio;
	if (bReloading && !bSingleReload)
	{
		Ratio = FMath::Lerp(ReloadStartRatio, 1.0f, Weapon->GetReloadProgress());
	}

	if (!FMath::IsNearlyEqual(Ratio, SentRatio, 0.0005f) || bReloading != bSentReloading)
	{
		SentRatio = Ratio;
		bSentReloading = bReloading;
		ReceiveFillChanged(Ratio, bReloading);
	}
}

void UWeaponPanelWidget::SendWeaponInfo(const UMainWeaponComponent& Weapon)
{
	ShownWeapon = Weapon.GetWeaponIndex();
	ShownFireMode = Weapon.GetFireMode();
	ShownMagazine = Weapon.GetMagazineSize();
	ShownHandActor = Weapon.GetActiveWeaponActor();

	// 이전 총의 탄 수와 재장전 상태가 이어지지 않게 처음 상태로 돌린다.
	ShownAmmo = INDEX_NONE;
	bWasReloading = false;
	SentRatio = -1.0f;

	FText Name;
	bSingleReload = false;
	if (const UGameInstance* GameInstance = GetGameInstance())
	{
		if (const UItemDataManager* ItemDataManager = GameInstance->GetSubsystem<UItemDataManager>())
		{
			Name = ItemDataManager->GetItemNameText(ShownWeapon);
		}
		const UWeaponDataManager* WeaponDataManager = GameInstance->GetSubsystem<UWeaponDataManager>();
		FWeaponItem Data;
		if (WeaponDataManager && WeaponDataManager->GetWeaponData(ShownWeapon, Data))
		{
			bSingleReload = Data.Stats.ReloadType == TEXT("Single");
		}
	}

	ReceiveWeaponChanged(Name, ShownMagazine, ShownFireMode);
}
