// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "WeaponPanelWidget.generated.h"

class UMainWeaponComponent;

// HUD 오른쪽 아래의 총기 표시. 무기 상태를 읽어 바뀐 값만 BP에 알린다. 색과 움직임은 BP가 맡는다.
UCLASS()
class PROJECTRWW_API UWeaponPanelWidget : public UUserWidget
{
	GENERATED_BODY()

protected:
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

	// 총을 들었는지가 바뀌었을 때. 맨손이나 아이템이면 false.
	UFUNCTION(BlueprintImplementableEvent, Category = "Weapon")
	void ReceiveShownChanged(bool bShown);

	// 든 총이 바뀌었을 때. FireMode는 "Single", "Burst", "FullAuto". 이어서 탄 수와 채움 비율이 온다.
	UFUNCTION(BlueprintImplementableEvent, Category = "Weapon")
	void ReceiveWeaponChanged(const FText& Name, int32 MagazineSize, FName FireMode);

	// 현재 탄 수가 바뀌었을 때.
	UFUNCTION(BlueprintImplementableEvent, Category = "Weapon")
	void ReceiveAmmoChanged(int32 Ammo);

	// 선이 나타낼 길이(0~1)나 재장전 여부가 바뀌었을 때. 재장전 중의 Ratio는 채워진 정도다.
	UFUNCTION(BlueprintImplementableEvent, Category = "Weapon")
	void ReceiveFillChanged(float Ratio, bool bReloading);

	// 재장전이 끝까지 완료됐을 때. 중간에 끊기면 오지 않는다.
	UFUNCTION(BlueprintImplementableEvent, Category = "Weapon")
	void ReceiveReloadCompleted();

private:
	// 총이 바뀐 순간의 내용을 만들어 BP에 보낸다.
	void SendWeaponInfo(const UMainWeaponComponent& Weapon);

	// 마지막으로 보낸 표시 여부. 값이 없으면 아직 보낸 적이 없다.
	TOptional<bool> SentShown;

	// 손에 든 총 액터는 장착할 때마다 새로 생긴다. 같은 종류의 총으로 바꾼 것을 알아채는 데 쓴다.
	TWeakObjectPtr<AActor> ShownHandActor;

	// 마지막으로 BP에 보낸 총. NAME_None이면 아직 보낸 적이 없거나 숨긴 상태다.
	FName ShownWeapon;
	FName ShownFireMode;
	int32 ShownMagazine = 0;
	int32 ShownAmmo = INDEX_NONE;

	// 한 발씩 장전하는 총인지. 총이 바뀔 때 한 번 확인한다.
	bool bSingleReload = false;
	bool bWasReloading = false;
	float ReloadStartRatio = 0.0f;

	// 마지막으로 보낸 채움 상태. -1이면 다시 보내야 한다.
	float SentRatio = -1.0f;
	bool bSentReloading = false;
};
