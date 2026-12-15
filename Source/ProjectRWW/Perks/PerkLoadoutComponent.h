// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "GameplayTagContainer.h"
#include "GameplayAbilitySpecHandle.h"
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

	// 슬롯의 "활성화 중" 태그. 슬롯을 추가하면 이 함수에도 case를 더한다.
	static FGameplayTag GetActiveTag(EPerkSlot PerkSlot);

	// 서버 전용. 퍽을 사용한다. 지속시간이 있으면 활성화한 뒤 끝날 때 쿨다운, 없으면 바로 쿨다운.
	bool ActivatePerk(EPerkSlot PerkSlot);

	// 디버그 명령용. 출시 빌드에서는 서버가 무시한다.
	UFUNCTION(Server, Reliable)
	void Server_DebugEquipPerk(EPerkSlot PerkSlot, FName PerkIndex);

	UFUNCTION(Server, Reliable)
	void Server_DebugUnequipPerk(EPerkSlot PerkSlot);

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

	// 서버에서만 쓴다.
	FGameplayAbilitySpecHandle ActivePerkAbilityHandle;

	// 장착한 것만 담는다. 목록에 없는 슬롯은 빈 칸이다. (TMap은 복제가 안 돼서 배열을 쓴다)
	UPROPERTY(Replicated)
	TArray<FPerkSlotEntry> PerkSlots;

	// 클라이언트에서만 쓴다. 복제하지 않는다.
	TMap<EPerkSlot, int32> TriggerCounts;
};
