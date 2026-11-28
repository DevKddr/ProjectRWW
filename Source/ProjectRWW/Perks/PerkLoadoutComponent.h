// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "PerkLoadoutComponent.generated.h"

struct FMainPlayerRecord;

// 퍽 슬롯. 여기 있는 값 하나하나가 슬롯 하나다. 늘릴 때는 값을 추가하고 .cpp의 TryGetPerkSlotType에 case를 더한다.
// DB에는 이 이름으로 저장하므로, 이미 쓴 이름은 바꾸지 않는다.
UENUM(BlueprintType)
enum class EPerkSlot : uint8
{
	Active_1,
	Passive_1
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

	// 디버그 명령용. 출시 빌드에서는 서버가 무시한다.
	UFUNCTION(Server, Reliable)
	void Server_DebugEquipPerk(EPerkSlot PerkSlot, FName PerkIndex);

	UFUNCTION(Server, Reliable)
	void Server_DebugUnequipPerk(EPerkSlot PerkSlot);

	FOnPerkSlotsChanged OnPerkSlotsChanged;

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

private:
	// 장착한 것만 담는다. 목록에 없는 슬롯은 빈 칸이다. (TMap은 복제가 안 돼서 배열을 쓴다)
	UPROPERTY(Replicated)
	TArray<FPerkSlotEntry> PerkSlots;
};
