#include "MainGameMode.h"
#include "MainGameState.h"
#include "Player/MainPlayerController.h"
#include "Player/MainPlayerState.h"
#include "Player/MainCharacter.h"
#include "Combat/MainWeaponComponent.h"
#include "Database/MainSessionServerStatusRepository.h"
#include "Database/MainPlayerDataRepository.h"
#include "GameFramework/PlayerState.h"
#include "Kismet/GameplayStatics.h"
#include "Items/MainInventoryComponent.h"
#include "Items/InventorySlotSerialization.h"
#include "Core/MainNetworkSettings.h"
#include "Reward/RewardManager.h"
#include "Weapons/WeaponDataManager.h"
#include "Perks/PerkLoadoutComponent.h"
#include "Perks/PerkPassive.h"
#include "Perks/PerkSkill_PP_4.h"
#include "Perks/PerkSkill_PP_6.h"

AMainGameMode::AMainGameMode()
{
	GameStateClass = AMainGameState::StaticClass();
	PlayerControllerClass = AMainPlayerController::StaticClass();
	PlayerStateClass = AMainPlayerState::StaticClass();
	DefaultPawnClass = AMainCharacter::StaticClass();
}

void AMainGameMode::InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage)
{
	Super::InitGame(MapName, Options, ErrorMessage);

	FParse::Value(FCommandLine::Get(), TEXT("maxplayers="), CurrentMaxPlayers);

	int32 Port = 0;
	FParse::Value(FCommandLine::Get(), TEXT("port="), Port);

	// -serveraddress=를 안 주면 127.0.0.1:포트로 기본 동작 (로컬 테스트 편의용).
	FString ServerAddress = FString::Printf(TEXT("127.0.0.1:%d"), Port);
	FParse::Value(FCommandLine::Get(), TEXT("serveraddress="), ServerAddress);
	MySessionServerAddress = ServerAddress;

	StatusRepository = NewObject<UMainSessionServerStatusRepository>(this);
	PlayerDataRepository = NewObject<UMainPlayerDataRepository>(this);

	// 시작하자마자 DB에 자기 존재를 등록해둔다 — 로비가 이 서버를 배정 후보로 인식하려면
	// 첫 플레이어가 들어오기 전부터 DB에 행이 있어야 하기 때문 (인원 0으로 등록).
	StatusRepository->UpdatePlayerCount(MySessionServerAddress, 0, CurrentMaxPlayers);
}

FString AMainGameMode::InitNewPlayer(APlayerController* NewPlayerController, const FUniqueNetIdRepl& UniqueId, const FString& Options, const FString& Portal)
{
	// Super를 먼저 호출한다 — 내부적으로 Options의 "Name="을 파싱해서 ChangeName을 부르는데,
	// 이걸 우리보다 먼저 실행되게 해야 우리가 마지막에 덮어쓴 값이 살아남는다.
	// (로비 GameMode에서 겪었던 것과 동일한 이유)
	const FString ErrorMessage = Super::InitNewPlayer(NewPlayerController, UniqueId, Options, Portal);

	// 로비에서 넘겨준 "PlayerID" 옵션을 읽어서, Super가 끝난 뒤 마지막으로 이름을 설정한다.
	const FString ParsedPlayerID = UGameplayStatics::ParseOption(Options, TEXT("PlayerID"));
	if (!ParsedPlayerID.IsEmpty())
	{
		ChangeName(NewPlayerController, ParsedPlayerID, false);
	}

	return ErrorMessage;
}

void AMainGameMode::UpdatePlayerCount()
{
	if (StatusRepository && GameState)
	{
		const bool bSuccess = StatusRepository->UpdatePlayerCount(MySessionServerAddress, GameState->PlayerArray.Num(), CurrentMaxPlayers);
		UE_LOG(LogTemp, Log, TEXT("[ProjectRWW] 인원수 갱신 %s - 주소 %s, 인원 %d/%d"),
			bSuccess ? TEXT("성공") : TEXT("실패"),
			*MySessionServerAddress,
			GameState->PlayerArray.Num(),
			CurrentMaxPlayers);
	}
}

void AMainGameMode::PreLogin(const FString& Options, const FString& Address, const FUniqueNetIdRepl& UniqueId, FString& ErrorMessage)
{
	Super::PreLogin(Options, Address, UniqueId, ErrorMessage);

	// 정원 초과 시 접속 거부 — 동적 서버 생성 도입 전까지 비활성화.
	// 다시 켜려면 아래 두 줄만 주석 해제하면 됨.
	// if (GameState && GameState->PlayerArray.Num() >= CurrentMaxPlayers)
	// {
	// 	ErrorMessage = TEXT("서버 정원이 가득 찼습니다.");
	// }
}

void AMainGameMode::PostLogin(APlayerController* NewPlayer)
{
	// Super::PostLogin() 내부에서 RestartPlayer -> Possess -> OnPossess()가 실행되고,
	// 그 안에서 HandlePlayerSpawned()가 DB 로드/인벤토리 복원/장착까지 전부 처리한다.
	Super::PostLogin(NewPlayer);

	UE_LOG(LogTemp, Log, TEXT("[ProjectRWW] Player joined: %s"), *GetNameSafe(NewPlayer));
	UpdatePlayerCount();
}

void AMainGameMode::HandlePlayerSpawned(AMainPlayerController* PC)
{
	if (!PC || !PC->InventoryComponent)
	{
		return;
	}

	// 이번 생존의 시작 시각(최초 접속/리스폰 공통) - 사망 화면의 생존 시간 계산용.
	PC->LifeSpawnTime = GetWorld()->GetTimeSeconds();

	// 배열이 아직 0칸이면 이 컨트롤러로는 한 번도 초기화한 적이 없다는 뜻(완전히 최초 접속) -
	// 리스폰 때는 이미 36칸으로 맞춰져 있어 이 블록을 건너뛴다.
	// 로비에서 로드했던 걸 넘겨받는 게 아니라, 세션 서버가 같은 PlayerID로 독립적으로 다시 로드한다.
	if (PC->InventoryComponent->Slots.Num() == 0 && PlayerDataRepository)
	{
		const FString PlayerID = PC->PlayerState ? PC->PlayerState->GetPlayerName() : FString();
		PC->PlayerRecord = PlayerDataRepository->LoadPlayerData(PlayerID);
		UE_LOG(LogTemp, Log, TEXT("[ProjectRWW] 세션 접속: %s - KillCount %d, DeathCount %d"), *PlayerID, PC->PlayerRecord.KillCount, PC->PlayerRecord.DeathCount);

		// 저장된 데이터를 배열로 되돌린다. 최초 접속(Inventory="[]")이면 빈 배열이 나온다.
		DeserializeInventorySlots(PC->PlayerRecord.Inventory, PC->InventoryComponent->Slots);

		// 방어적 처리: 저장된 배열 길이가 36과 다르면 36칸으로 맞춘다 - 부족한 칸은
		// 기본값(빈 슬롯)으로 채워지고, 넘치는 칸은 잘린다.
		PC->InventoryComponent->Slots.SetNum(UMainInventoryComponent::InventorySlotCount);

		if (PC->PerkLoadoutComponent)
		{
			PC->PerkLoadoutComponent->LoadFromRecord(PC->PlayerRecord);

			// 패시브 퍽 효과를 걸고, 바뀐 최대치(현재 GAS 값)로 체력과 마나를 채운다.
			PerkPassive::Reload(*PC);
			if (AMainPlayerState* MainPS = PC->GetPlayerState<AMainPlayerState>())
			{
				MainPS->RefillStatsToFull();
			}
		}
	}

	// 새 폰은 빈손이다. 사망 때 리셋되지 않고 남은 이전 슬롯 번호 때문에 AddItem이 보상을
	// 자동 장착한 뒤 아래 EquipItem(0)이 한 번 더 도는 중복 장착과, 빈손에 대한 불필요한
	// 해제 호출을 막는다.
	PC->InventoryComponent->EquippedSlotIndex = -1;

	// 스폰 보상은 최초 접속/리스폰 모두 지급한다. 첫 빈 슬롯(보통 0번)에 들어간다.
	if (URewardManager* Rewards = GetGameInstance() ? GetGameInstance()->GetSubsystem<URewardManager>() : nullptr)
	{
		Rewards->GrantReward(PC, { TEXT("Spawn") });
	}

	// 1번 슬롯(인덱스 0)을 선택하고 그 안의 것을 장착한다. 비어있으면 UNARMED.
	PC->InventoryComponent->EquipItem(0);
}

void AMainGameMode::HandlePlayerDeath(APlayerController* Victim, AController* Killer)
{
	AMainPlayerController* VictimController = Cast<AMainPlayerController>(Victim);
	if (!VictimController || VictimController->bIsDead || VictimController->bHasExtracted)
	{
		return;
	}

	VictimController->PlayerRecord.DeathCount += 1;

	// 사망 시 인벤토리 전부 손실(익스트랙션 실패 페널티). 월드 드랍은 별도 과제.
	if (VictimController->InventoryComponent)
	{
		VictimController->InventoryComponent->Slots.Init(FInventorySlot(), UMainInventoryComponent::InventorySlotCount);
		VictimController->PlayerRecord.Inventory = SerializeInventorySlots(VictimController->InventoryComponent->Slots);
	}

	// 존 안에서 죽었을 수도 있으니, 남아있는 탈출 타이머가 나중에 발동해도
	// (리스폰으로 bIsDead가 다시 false가 되더라도) 무해하도록 꺼둔다.
	VictimController->bIsExtracting = false;

	VictimController->bIsDead = true;

	// 사망 화면용 처치자 정보 - 피해자 폰이 파괴되기 전에 거리를 구해둔다. 자살/자진 이탈이면 비운다.
	FString KillerNameText;
	FString KillerWeaponText;
	int32 KillDistanceM = 0;
	if (const AMainPlayerController* KillerPC = Cast<AMainPlayerController>(Killer))
	{
		if (KillerPC != VictimController)
		{
			KillerNameText = KillerPC->PlayerRecord.PlayerName.IsEmpty() ? KillerPC->PlayerRecord.PlayerID : KillerPC->PlayerRecord.PlayerName;
			if (const AMainCharacter* KillerChar = Cast<AMainCharacter>(KillerPC->GetPawn()))
			{
				if (KillerChar->WeaponComponent && KillerChar->WeaponComponent->HasWeaponEquipped())
				{
					if (const UWeaponDataManager* WeaponData = GetGameInstance() ? GetGameInstance()->GetSubsystem<UWeaponDataManager>() : nullptr)
					{
						KillerWeaponText = WeaponData->GetWeaponDisplayName(KillerChar->WeaponComponent->GetWeaponIndex()).ToString();
					}
				}
				if (const APawn* VictimPawnForDist = VictimController->GetPawn())
				{
					KillDistanceM = FMath::RoundToInt(FVector::Dist(KillerChar->GetActorLocation(), VictimPawnForDist->GetActorLocation()) / 100.0f);
				}
			}
		}
	}

	// 가해자가 있고 자기 자신이 아닐 때만 킬 카운트 반영 (자살/자진 이탈 등은 제외)
	AMainPlayerController* KillerController = Cast<AMainPlayerController>(Killer);
	if (KillerController && KillerController != VictimController)
	{
		KillerController->PlayerRecord.KillCount += 1;
		KillerController->KillStreak += 1;

		// 팝업에는 접속 ID가 아니라 닉네임을 보여준다. 닉네임이 없으면 ID를 쓴다.
		const FMainPlayerRecord& VictimRecord = VictimController->PlayerRecord;
		FKillNotice Notice;
		Notice.KillStreak = KillerController->KillStreak;
		Notice.VictimName = VictimRecord.PlayerName.IsEmpty() ? VictimRecord.PlayerID : VictimRecord.PlayerName;

		// 피해자 인벤토리는 이미 위에서 비웠다(사망 페널티) - 킬 보상은 가해자에게만 별도로 지급.
		if (URewardManager* Rewards = GetGameInstance() ? GetGameInstance()->GetSubsystem<URewardManager>() : nullptr)
		{
			TArray<FName> RewardIds = { TEXT("Kill") };

			// 연속 킬 보상은 표에 이번 숫자가 있을 때만 더한다.
			const FName StreakRewardId(*FString::Printf(TEXT("KillStreak_%d"), KillerController->KillStreak));
			if (Rewards->HasReward(StreakRewardId))
			{
				RewardIds.Add(StreakRewardId);
			}

			UE_LOG(LogTemp, Log, TEXT("[ProjectRWW] 킬 보상: %s %d연속 킬"),
				*KillerController->PlayerRecord.PlayerID, KillerController->KillStreak);
			Notice.Credit = Rewards->GrantReward(KillerController, RewardIds).Credit;
			KillerController->LifeCreditGained += Notice.Credit;
		}

		// 킬 확인 마커/소리와 처치 팝업 - 총 외의 킬(스킬 등)도 여기 한 곳에서, 지급이 끝난 뒤 한 번에 보낸다.
		KillerController->Client_OnKillConfirmed(Notice);

		// 처치 보상 퍽(PP_4, PP_6).
		PerkSkill_PP_4::OnKill(*KillerController);
		PerkSkill_PP_6::OnKill(*KillerController);
	}

	// Credit은 사망해도 유지하기로 했으므로 세션 중 획득분을 되돌리지 않는다.
	// (사망 시 잃는 재화가 생기면 여기서 되돌리는 처리를 추가한다)
	if (PlayerDataRepository)
	{
		const bool bSaveSuccess = PlayerDataRepository->SavePlayerData(VictimController->PlayerRecord);
		if (!bSaveSuccess)
		{
			UE_LOG(LogTemp, Error, TEXT("[ProjectRWW] 사망 정산 저장 실패: %s"), *VictimController->PlayerRecord.PlayerID);
		}
	}

	// 죽은 폰을 파괴한다 — 안 그러면 리스폰 시 RestartPlayer가 이미 폰을 가진
	// 컨트롤러를 만나게 되고, 기존 시체 액터도 맵에 영원히 남는다.
	if (APawn* VictimPawn = VictimController->GetPawn())
	{
		// 무기 Actor는 폰의 자식이 아니라 따로 스폰돼서 부착만 된 별개 Actor라,
		// 폰을 Destroy()해도 자동으로 같이 사라지지 않는다 - 먼저 손에서 내려서
		// UnequipWeapon()이 직접 Destroy()하게 한다.
		if (AMainCharacter* VictimCharacter = Cast<AMainCharacter>(VictimPawn))
		{
			if (VictimCharacter->WeaponComponent)
			{
				VictimCharacter->WeaponComponent->UnequipWeapon();

				// 위 UnequipWeapon()이 바꾼 WeaponIndex/EquippedSlotIndex는 바로 아래에서
				// 폰을 파괴해버리면 리플리케이션이 클라이언트에 전송될 시간도 없이 사라질
				// 수 있다. 그래서 각 클라이언트의 로컬 무기 Actor 정리를 리플리케이션에
				// 맡기지 않고 Multicast로 직접, 확실하게 지시한다.
				VictimCharacter->WeaponComponent->Multicast_DestroyWeaponActor();
			}
		}

		VictimController->UnPossess();
		VictimPawn->Destroy();
	}

	VictimController->Client_OnPlayerDied(VictimController->PlayerRecord, VictimController->KillStreak, VictimController->LifeDamageDealt, VictimController->LifeCreditGained, static_cast<float>(GetWorld()->GetTimeSeconds() - VictimController->LifeSpawnTime), KillerNameText, KillerWeaponText, KillDistanceM);
	VictimController->KillStreak = 0;
	VictimController->LifeDamageDealt = 0.0f;
	VictimController->LifeCreditGained = 0;
}

void AMainGameMode::HandleExtraction(APlayerController* Player)
{
	AMainPlayerController* MainPC = Cast<AMainPlayerController>(Player);
	if (!MainPC || MainPC->bIsDead || MainPC->bHasExtracted)
	{
		return;
	}

	MainPC->bHasExtracted = true;
	MainPC->bIsExtracting = false;

	// 사망과 달리 인벤토리를 그대로 유지한 채 직렬화해서 저장한다.
	if (MainPC->InventoryComponent)
	{
		MainPC->PlayerRecord.Inventory = SerializeInventorySlots(MainPC->InventoryComponent->Slots);
	}

	if (PlayerDataRepository)
	{
		const bool bSaveSuccess = PlayerDataRepository->SavePlayerData(MainPC->PlayerRecord);
		if (!bSaveSuccess)
		{
			UE_LOG(LogTemp, Error, TEXT("[ProjectRWW] 탈출 정산 저장 실패: %s"), *MainPC->PlayerRecord.PlayerID);
		}
	}

	// 지금은 UI 없이 바로 로비로 이동. 나중에 Client_OnPlayerExtracted RPC를
	// 추가하면 이 지점에서 같이 호출하면 된다.
	const FString LobbyAddress = GetDefault<UMainNetworkSettings>()->LobbyAddress;
	const FString TravelURL = FString::Printf(TEXT("%s?PlayerID=%s"), *LobbyAddress, *MainPC->PlayerRecord.PlayerID);
	MainPC->ClientTravel(TravelURL, ETravelType::TRAVEL_Absolute);

	// ClientTravel은 즉시 접속을 끊지 않으므로, 실제 이동이 지연되는 동안 폰이 서버에
	// 남아 데미지를 받으면 bHasExtracted 가드 때문에 사망 처리가 영구히 막혀버린다.
	// 폰을 여기서 바로 파괴해 그 가능성 자체를 없앤다(HandlePlayerDeath와 동일 패턴).
	if (APawn* Pawn = MainPC->GetPawn())
	{
		// 무기 Actor는 폰의 자식이 아니라 따로 스폰돼서 부착만 된 별개 Actor라,
		// 폰을 Destroy()해도 자동으로 같이 사라지지 않는다 - 먼저 손에서 내려서
		// UnequipWeapon()이 직접 Destroy()하게 한다.
		if (AMainCharacter* Character = Cast<AMainCharacter>(Pawn))
		{
			if (Character->WeaponComponent)
			{
				Character->WeaponComponent->UnequipWeapon();

				// HandlePlayerDeath()와 같은 이유 - 바로 아래에서 폰을 파괴하면
				// UnequipWeapon()이 바꾼 프로퍼티가 리플리케이션될 시간이 없을 수
				// 있어서, 각 클라이언트의 로컬 무기 Actor 정리를 확실하게 Multicast로
				// 직접 지시한다.
				Character->WeaponComponent->Multicast_DestroyWeaponActor();
			}
		}

		MainPC->UnPossess();
		Pawn->Destroy();
	}
}

void AMainGameMode::Logout(AController* Exiting)
{
	// 살아있는 채로 접속이 끊기면(비정상 종료 포함) 사망과 동일하게 정산 처리한다.
	// bIsDead가 이미 true면 HandlePlayerDeath 내부에서 조기 리턴되어 중복 저장 안 됨.
	if (AMainPlayerController* ExitingController = Cast<AMainPlayerController>(Exiting))
	{
		if (!ExitingController->bIsDead && !ExitingController->bHasExtracted)
		{
			HandlePlayerDeath(ExitingController, nullptr);
		}
	}

	Super::Logout(Exiting);

	UE_LOG(LogTemp, Log, TEXT("[ProjectRWW] Player left: %s"), *GetNameSafe(Exiting));

	// Logout() 시점엔 Exiting이 아직 GameState->PlayerArray에서 안 빠진 상태라(PlayerState
	// 파괴 이후에나 빠짐), 공용 UpdatePlayerCount()를 그대로 쓰면 실제보다 1명 많게 집계된다.
	// 여기서만 예외적으로 하나 빼서 계산한다.
	if (StatusRepository && GameState)
	{
		const int32 PlayerCount = FMath::Max(GameState->PlayerArray.Num() - 1, 0);
		const bool bSuccess = StatusRepository->UpdatePlayerCount(MySessionServerAddress, PlayerCount, CurrentMaxPlayers);
		UE_LOG(LogTemp, Log, TEXT("[ProjectRWW] 인원수 갱신(퇴장) %s - 주소 %s, 인원 %d/%d"),
			bSuccess ? TEXT("성공") : TEXT("실패"), *MySessionServerAddress, PlayerCount, CurrentMaxPlayers);
	}
}

void AMainGameMode::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	// 서버가 정상적으로 꺼지는 경우, 로비가 죽은 서버로 플레이어를 계속 보내지 않도록
	// DB에서 자기 등록을 지운다. (크래시 같은 비정상 종료는 이걸로 못 잡음 — 별도 과제)
	if (StatusRepository)
	{
		StatusRepository->RemoveServer(MySessionServerAddress);
	}

	Super::EndPlay(EndPlayReason);
}
