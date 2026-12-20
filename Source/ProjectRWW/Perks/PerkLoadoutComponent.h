// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "GameplayTagContainer.h"
#include "GameplayAbilitySpecHandle.h"
#include "PerkListEntry.h"
#include "PerkLoadoutComponent.generated.h"

struct FMainPlayerRecord;
struct FGameplayEffectRemovalInfo;

// 퍽 슬롯. 여기 있는 값 하나하나가 슬롯 하나다. 늘릴 때는 값을 추가하고 .cpp의 TryGetPerkSlotType에 case를 더한다.
// DB에는 이 이름으로 저장하므로, 이미 쓴 이름은 바꾸지 않는다.
UENUM(BlueprintType)
enum class EPerkSlot : uint8
{
	Active_1,
	Passive_1,
	Passive_2
};

// 장착한 퍽 하나.
USTRUCT(BlueprintType)
struct FPerkSlotEntry
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly)
	EPerkSlot Slot = EPerkSlot::Active_1;

	UPROPERTY(BlueprintReadOnly)
	FName PerkIndex;
};

// 서버에서 슬롯이 바뀌었을 때. 컴포넌트를 가진 컨트롤러가 받아서 DB에 저장한다.
DECLARE_MULTICAST_DELEGATE(FOnPerkSlotsChanged);

// 클라이언트에서 장착 목록이 복제되어 도착했을 때. 화면(장비 목록)이 연결해서 다시 그린다.
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnPerkLoadoutChanged);

// 플레이어가 장착한 퍽. 로비/인게임 PlayerController가 함께 쓴다.
UCLASS()
class PROJECTRWW_API UPerkLoadoutComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UPerkLoadoutComponent();

	// 서버 전용. DB에서 읽은 레코드로 슬롯을 채운다.
	void LoadFromRecord(const FMainPlayerRecord& Record);

	// 서버 전용. 지금 슬롯을 레코드의 저장용 문자열에 써 넣는다.
	void WriteToRecord(FMainPlayerRecord& Record) const;

	// 서버 전용. 슬롯 종류와 퍽 종류가 맞을 때만 장착한다. 이미 있던 퍽은 교체된다.
	bool EquipPerk(EPerkSlot PerkSlot, FName PerkIndex);

	// 서버 전용. 해당 슬롯을 비운다.
	bool UnequipPerk(EPerkSlot PerkSlot);

	// 해당 슬롯에 장착한 퍽. 빈 칸이면 None. 클라이언트에는 본인 것만 복제되어 온다.
	FName GetEquippedPerk(EPerkSlot PerkSlot) const;

	// 슬롯의 쿨다운 태그. 슬롯을 추가하면 이 함수에도 case를 더한다.
	static FGameplayTag GetCooldownTag(EPerkSlot PerkSlot);

	// 서버 전용. 장착한 퍽의 cooldown만큼 슬롯 쿨다운을 건다. 이미 도는 중이면 실패.
	// 서버가 발동하는 경우(패시브, 테스트)에 쓴다. 예측하는 액티브 퍽은 어빌리티에서 적용한다.
	bool StartPerkCooldown(EPerkSlot PerkSlot);

	// 이 퍽을 장착한 칸을 찾는다. 장착하지 않았으면 false.
	bool FindEquippedSlot(FName PerkIndex, EPerkSlot& OutSlot) const;

	// 지금 장착한 퍽의 비용 합계와 플레이어 한도. 화면 표시용으로도 쓴다.
	UFUNCTION(BlueprintPure, Category = "Perk")
	int32 GetEquippedCostTotal() const;

	UFUNCTION(BlueprintPure, Category = "Perk")
	int32 GetEquipCostLimit() const;

	// 슬롯의 "활성화 중" 태그. 슬롯을 추가하면 이 함수에도 case를 더한다.
	static FGameplayTag GetActiveTag(EPerkSlot PerkSlot);

	// 서버 전용. 퍽을 사용한다. 지속시간이 있으면 활성화한 뒤 끝날 때 쿨다운, 없으면 바로 쿨다운.
	bool ActivatePerk(EPerkSlot PerkSlot);

	// 클라이언트가 서버에 장착/해제를 요청한다. bClientCanChangeLoadout가 켜진 컴포넌트(로비 컨트롤러)만 서버가 받아 준다.
	UFUNCTION(Server, Reliable)
	void Server_EquipPerk(EPerkSlot PerkSlot, FName PerkIndex);   // PerkSlot: 장착할 칸, PerkIndex: 예 "PP_2"

	UFUNCTION(Server, Reliable)
	void Server_UnequipPerk(EPerkSlot PerkSlot);

	// 경기 중 클라이언트가 장착을 바꾸지 못하게 기본은 꺼 두고, 로비 컨트롤러가 생성자에서 켠다.
	UPROPERTY(EditDefaultsOnly, Category = "Perk")
	bool bClientCanChangeLoadout = false;

	// 장착 목록이 클라이언트에 도착할 때마다 방송한다. 화면이 연결해서 목록을 다시 그린다.
	UPROPERTY(BlueprintAssignable, Category = "Perk")
	FOnPerkLoadoutChanged OnLoadoutChanged;

	// SelectedSlot 칸을 기준으로 이 퍽의 상태. 서버의 EquipPerk와 같은 규칙이다(이미 장착, 보유, 포인트 한도).
	EPerkEntryState GetEntryState(EPerkSlot SelectedSlot, FName PerkIndex) const;

	// SelectedSlot 칸의 퍽은 빼고 센 비용 합계(그 칸을 바꿀 때 쓸 수 있는 포인트 계산용).
	int32 GetEquippedCostExcluding(EPerkSlot SelectedSlot) const;

	// 잠기지 않은 퍽이거나 해금 목록에 있으면 보유다. 서버는 원본, 클라이언트는 복제된 사본으로 판단한다.
	bool IsPerkOwned(FName PerkIndex) const;

	// 디버그 명령용. 출시 빌드에서는 서버가 무시한다.
	UFUNCTION(Server, Reliable)
	void Server_DebugEquipPerk(EPerkSlot PerkSlot, FName PerkIndex);

	UFUNCTION(Server, Reliable)
	void Server_DebugUnequipPerk(EPerkSlot PerkSlot);

	// 해금 수단(구매 등)을 만들기 전까지 퍽 해금은 이 디버그 명령으로만 한다.
	UFUNCTION(Server, Reliable)
	void Server_DebugUnlockPerk(FName PerkIndex);

	// 효과 없이 활성화와 쿨다운만 돌린다(연출 확인용).
	UFUNCTION(Server, Reliable)
	void Server_DebugTriggerPerk(EPerkSlot PerkSlot);

	// 서버 -> 본인 클라이언트. 남는 효과가 없는 퍽이 발동했음을 알린다.
	UFUNCTION(Client, Reliable)
	void Client_NotifyPerkTriggered(EPerkSlot PerkSlot);

	// 이 클라이언트가 받은 발동 알림 횟수. 위젯이 값이 늘었는지 확인한다.
	int32 GetTriggerCount(EPerkSlot PerkSlot) const;

	FOnPerkSlotsChanged OnPerkSlotsChanged;

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

private:
	// 활성화가 끝나면(시간 만료, 사망, 해제) 호출된다. 쿨다운을 건다.
	void HandleActiveEffectRemoved(const FGameplayEffectRemovalInfo& RemovalInfo, EPerkSlot PerkSlot, float CooldownDuration);

	// 슬롯을 비우거나 바꿀 때 진행 중인 활성화를 끝낸다.
	void EndActivePerk(EPerkSlot PerkSlot);

	// 서버 전용. 액티브 칸 퍽의 어빌리티를 지급하고, 이전에 지급한 것은 회수한다.
	void RefreshActivePerkAbility();

	// 장착한 퍽의 비용 합계. ExcludeSlot이 있으면 그 칸의 퍽은 뺀다(교체될 칸을 제외하고 계산할 때 쓴다).
	int32 SumEquipCost(TOptional<EPerkSlot> ExcludeSlot) const;

	// 서버에서만 쓴다.
	FGameplayAbilitySpecHandle ActivePerkAbilityHandle;

	// 장착한 것만 담는다. 목록에 없는 슬롯은 빈 칸이다. (TMap은 복제가 안 돼서 배열을 쓴다)
	UPROPERTY(ReplicatedUsing = OnRep_PerkSlots)
	TArray<FPerkSlotEntry> PerkSlots;

	UFUNCTION()
	void OnRep_PerkSlots();

	// 해금한 퍽. 본인 화면의 잠금 표시에 쓰므로 본인에게만 복제한다.
	UPROPERTY(ReplicatedUsing = OnRep_OwnedPerks)
	TArray<FName> OwnedPerks;

	UFUNCTION()
	void OnRep_OwnedPerks();

	// 클라이언트에서만 쓴다. 복제하지 않는다.
	TMap<EPerkSlot, int32> TriggerCounts;
};
