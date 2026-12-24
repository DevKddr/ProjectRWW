// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "MainSlotContainerComponent.h"
#include "MainInventoryComponent.generated.h"

// AMainPlayerController에 붙는 인벤토리 시스템. 슬롯 배열/이동 자체는 부모
// (UMainSlotContainerComponent)가 담당하고, 여기서는 "장착"이라는 인벤토리 고유의
// 개념만 추가한다.
UCLASS(ClassGroup = (Custom), meta = (BlueprintSpawnableComponent))
class PROJECTRWW_API UMainInventoryComponent : public UMainSlotContainerComponent
{
	GENERATED_BODY()

public:
	// 인벤토리는 항상 이 크기로 고정된다(4행x9열, 앞 9칸이 핫바).
	static constexpr int32 InventorySlotCount = 36;

	// 앞쪽 몇 칸이 핫바인지. 그 뒤는 배낭이다.
	static constexpr int32 HotbarSlotCount = 9;

	// 지금 손에 장착 중인 아이템이 Slots의 몇 번 슬롯에서 왔는지. -1이면 빈손.
	// 장착 시각효과(Draw 몽타주 등)의 리플리케이션은 이제 MainWeaponComponent가
	// 전담한다(WeaponIndex/EquippedSlotIndex/ActiveItemIndex) - 여기서는 오너
	// 클라이언트의 핫바 UI가 "지금 몇 번 슬롯이 선택돼 있는지" 표시할 수 있도록
	// 리플리케이트만 하고, 재실행 로직(OnRep)은 두지 않는다. 이전에 OnRep에서
	// EquipItem()을 다시 불렀던 건 MainWeaponComponent 쪽 리플리케이션과 중복
	// 실행되어 아이템 Actor가 두 번 스폰/파괴되는 문제가 있었다.
	UPROPERTY(Replicated)
	int32 EquippedSlotIndex = -1;

	virtual int32 AddItem(FName ItemIndex, int32 InCurrentAmmo = -1) override;
	virtual FInventorySlot TakeSlot(int32 SlotIndex) override;
	virtual bool PlaceSlot(int32 SlotIndex, const FInventorySlot& SlotData) override;

	// 지정한 슬롯의 아이템을 장착한다. Category에 따라 분기 - 지금은 Weapon만 실제 동작.
	UFUNCTION(BlueprintCallable, Category = "Inventory")
	void EquipItem(int32 SlotIndex);

	// 지금 장착 중인 아이템을 손에서 내린다.
	UFUNCTION(BlueprintCallable, Category = "Inventory")
	void UnequipItem();

	// 클라이언트 -> 서버: 핫바 숫자키 등으로 슬롯의 아이템을 장착 요청.
	UFUNCTION(Server, Reliable)
	void Server_EquipItem(int32 SlotIndex);

	// 클라이언트 -> 서버: 배낭을 등급이 높은 순, 같으면 아이템 번호 순으로 앞에서부터 채운다. 핫바는 그대로 둔다.
	UFUNCTION(Server, Reliable)
	void Server_SortBag();

	// 클라이언트 -> 서버: 칸의 아이템을 캐릭터 앞 바닥에 내려놓는다.
	UFUNCTION(Server, Reliable)
	void Server_DropSlot(int32 SlotIndex);

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

private:
	// 소유자(PlayerController)가 지금 빙의한 폰의 MainWeaponComponent를 찾아 반환한다.
	// 폰이 없거나 타입이 다르면 nullptr. 사망 등으로 폰이 계속 교체되니 캐싱하지 않는다.
	class UMainWeaponComponent* GetWeaponComponent() const;

	// 소유자(PlayerController)가 지금 빙의한 폰을 AMainCharacter로 반환한다. 위
	// GetWeaponComponent()와 같은 이유로 캐싱하지 않는다.
	class AMainCharacter* GetMainCharacter() const;
};
