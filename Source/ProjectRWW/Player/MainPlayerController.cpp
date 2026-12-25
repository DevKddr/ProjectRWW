// Copyright Epic Games, Inc. All Rights Reserved.

#include "MainPlayerController.h"
#include "MainDeathWidget.h"
#include "DeathScreenWidget.h"
#include "MainHUDWidget.h"
#include "InteractionHUDWidget.h"
#include "Core/MainNetworkSettings.h"
#include "Core/MainGameMode.h"
#include "Database/MainPlayerDataRepository.h"
#include "Map/MainMapMarker.h"
#include "Map/MainMapMarkerComponent.h"
#include "Map/MainMapWidget.h"
#include "Kismet/GameplayStatics.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "InputActionValue.h"
#include "Blueprint/UserWidget.h"
#include "Blueprint/WidgetBlueprintLibrary.h"
#include "Items/ItemDataManager.h"
#include "Combat/HitFeedbackComponent.h"
#include "Player/MainCharacter.h"
#include "Items/MainInventoryComponent.h"
#include "Items/MainInventoryScreenWidget.h"
#include "Items/MainSlotGridWidget.h"
#include "Net/UnrealNetwork.h"
#include "InputCoreTypes.h"
#include "Framework/Application/SlateApplication.h"
#include "Widgets/SViewport.h"
#include "Engine/GameViewportClient.h"
#include "Engine/LocalPlayer.h"
#include "TimerManager.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "GameFramework/DamageType.h"
#include "MainPlayerState.h"
#include "AbilitySystemComponent.h"
#include "GAS/ShieldSystem.h"
#include "GAS/MainAttributeSet.h"
#include "GAS/InputTagAbilitySystemComponent.h"
#include "Perks/PerkPassive.h"

AMainPlayerController::AMainPlayerController()
{
	InventoryComponent = CreateDefaultSubobject<UMainInventoryComponent>(TEXT("InventoryComponent"));
	PerkLoadoutComponent = CreateDefaultSubobject<UPerkLoadoutComponent>(TEXT("PerkLoadoutComponent"));
	HitFeedbackComponent = CreateDefaultSubobject<UHitFeedbackComponent>(TEXT("HitFeedbackComponent"));
}

void AMainPlayerController::PostInitializeComponents()
{
	Super::PostInitializeComponents();

	PerkLoadoutComponent->OnPerkSlotsChanged.AddUObject(this, &AMainPlayerController::HandlePerkSlotsChanged);
}

void AMainPlayerController::HandlePerkSlotsChanged()
{
	// 장착이 바뀌면 패시브 퍽 효과를 새 장착 상태에 맞게 다시 건다.
	PerkPassive::Reload(*this);

	// 접속 데이터를 읽기 전이면 저장하지 않는다(빈 기록이 DB를 덮어쓰지 않게).
	if (PlayerRecord.PlayerID.IsEmpty())
	{
		return;
	}

	PerkLoadoutComponent->WriteToRecord(PlayerRecord);

	AMainGameMode* GameMode = GetWorld()->GetAuthGameMode<AMainGameMode>();
	UMainPlayerDataRepository* Repository = GameMode ? GameMode->GetPlayerDataRepository() : nullptr;
	if (Repository && !Repository->SavePlayerData(PlayerRecord))
	{
		UE_LOG(LogTemp, Error, TEXT("[ProjectRWW] 퍽 저장 실패: %s"), *PlayerRecord.PlayerID);
	}
}

void AMainPlayerController::OnPossess(APawn* InPawn)
{
	Super::OnPossess(InPawn);

	// 원격 클라이언트는 폰 BeginPlay가 끝났다는 신호(Server_NotifyPawnReady)를 기다린다.
	// 리슨 서버 호스트는 기다릴 클라이언트가 따로 없으므로 바로 실행한다.
	// DB 로드/인벤토리 복원/스폰 보상/장착은 GameMode::HandlePlayerSpawned()가 처리한다.
	bSpawnInitPending = true;
	if (IsLocalController())
	{
		bSpawnInitPending = false;
		if (AMainGameMode* GameMode = GetWorld()->GetAuthGameMode<AMainGameMode>())
		{
			GameMode->HandlePlayerSpawned(this);
		}
	}
}

void AMainPlayerController::Server_NotifyPawnReady_Implementation(APawn* ReadyPawn)
{
	// 클라이언트가 보낸 값은 믿지 않는다 - 대기 중이고 지금 빙의한 폰일 때만 처리한다.
	if (!bSpawnInitPending || !ReadyPawn || ReadyPawn != GetPawn())
	{
		return;
	}
	bSpawnInitPending = false;

	if (AMainGameMode* GameMode = GetWorld()->GetAuthGameMode<AMainGameMode>())
	{
		GameMode->HandlePlayerSpawned(this);
	}
}

void AMainPlayerController::ClientRestart_Implementation(APawn* NewPawn)
{
	Super::ClientRestart_Implementation(NewPawn);

	// HUD는 소유 클라이언트에서만 띄운다 (서버/다른 클라이언트에서 실행되면 안 됨).
	// 최초 스폰이든 사망 후 리스폰이든 이 함수가 항상 다시 불리므로, HUD 생성/재표시를
	// 여기 한 곳에만 두면 BeginPlay에 따로 만들어둘 필요가 없다.
	if (IsLocalController() && HUDWidgetClass)
	{
		if (!HUDWidgetInstance)
		{
			HUDWidgetInstance = CreateWidget<UMainHUDWidget>(this, HUDWidgetClass);
		}

		if (HUDWidgetInstance && !HUDWidgetInstance->IsInViewport())
		{
			HUDWidgetInstance->AddToViewport();
		}
	}

	if (IsLocalController())
	{
		HitFeedbackComponent->StartFeedback();
	}

	// 줍기 마커도 HUD와 생명주기를 같이한다. 나중에 추가된 위젯이 위에 그려지므로 HUD 위에,
	// 인벤토리/지도 창(사용자가 나중에 여는 것) 아래에 놓인다.
	if (IsLocalController() && InteractionHUDWidgetClass)
	{
		if (!InteractionHUDWidgetInstance)
		{
			InteractionHUDWidgetInstance = CreateWidget<UInteractionHUDWidget>(this, InteractionHUDWidgetClass);
		}

		if (InteractionHUDWidgetInstance && !InteractionHUDWidgetInstance->IsInViewport())
		{
			InteractionHUDWidgetInstance->AddToViewport();
		}
	}

	// 핫바는 HUD와 생명주기를 같이한다 - 사망/리스폰 때 같이 없어졌다 다시 생김.
	if (IsLocalController() && HotbarWidgetClass)
	{
		if (!HotbarWidgetInstance)
		{
			HotbarWidgetInstance = CreateWidget<UMainSlotGridWidget>(this, HotbarWidgetClass);
			HotbarWidgetInstance->SetContainerComponent(InventoryComponent);
		}

		if (HotbarWidgetInstance && !HotbarWidgetInstance->IsInViewport())
		{
			HotbarWidgetInstance->AddToViewport(1);  // 인벤토리 창보다 앞
		}
	}
}

void AMainPlayerController::CloseAllGameplayUI()
{
	// 드래그 중에 어떤 UI든 강제로 닫힐 수 있는 지점(사망, 나중엔 창고 닫기 등)이라
	// 맨 앞에서 한 번에 처리한다. 드래그 중이 아니면 아무 일도 안 하니 항상 호출해도 안전하다.
	UWidgetBlueprintLibrary::CancelDragDrop();

	HitFeedbackComponent->StopFeedback();

	if (HUDWidgetInstance)
	{
		// 충전 중에 사망 등으로 HUD가 떨어지면 진행도 링이 켜진 채 남을 수 있어 먼저 끈다.
		HUDWidgetInstance->HideSkillProgress();
		// 사망하면 아이템을 잃으므로 획득 팝업도 바로 비운다.
		HUDWidgetInstance->ClearItemPopup();
		// 사망하면 연속 킬이 끊기므로 처치 팝업도 바로 비운다.
		HUDWidgetInstance->ClearKillPopup();
		HUDWidgetInstance->RemoveFromParent();
	}

	if (InteractionHUDWidgetInstance)
	{
		InteractionHUDWidgetInstance->RemoveFromParent();
	}

	if (HotbarWidgetInstance)
	{
		HotbarWidgetInstance->RemoveFromParent();
	}

	if (InventoryWidgetInstance && InventoryWidgetInstance->IsInViewport())
	{
		InventoryWidgetInstance->RemoveFromParent();
	}

	if (MapWidgetInstance && MapWidgetInstance->IsInViewport())
	{
		MapWidgetInstance->RemoveFromParent();
	}

	// 사망 등으로 UI를 정리할 때 Esc 메뉴가 남아 있으면 같이 닫는다.
	// 입력 모드/커서는 호출한 쪽(사망 UI 등)이 직접 정하므로 여기서는 위젯만 제거한다.
	if (MenuWidgetInstance && MenuWidgetInstance->IsInViewport())
	{
		MenuWidgetInstance->RemoveFromParent();
	}

	// 위젯을 모두 직접 제거했으므로 "열린 패널" 상태도 비운다(리스폰 뒤 상태 불일치 방지).
	ActivePanel = EMainUIPanel::None;
}

void AMainPlayerController::Client_OnHitConfirmed_Implementation(bool bHeadshot)
{
	if (HUDWidgetInstance)
	{
		HUDWidgetInstance->ReceiveHitConfirmed(bHeadshot);
	}
}

void AMainPlayerController::Client_OnDamaged_Implementation(const FVector_NetQuantize& SourceLocation, float Damage, bool bHeadshot)
{
	if (HUDWidgetInstance)
	{
		HUDWidgetInstance->ReceiveDamaged(SourceLocation, Damage, bHeadshot);
	}
}

void AMainPlayerController::Client_OnHitFeedback_Implementation(const FVector_NetQuantize& SourceLocation, EHitFeedbackKind Kind)
{
	HitFeedbackComponent->NotifyHit(SourceLocation, Kind);
}

void AMainPlayerController::RWW_DeathTest()
{
	FMainPlayerRecord Record;
	Record.Credit = 5380;
	Client_OnPlayerDied(Record, 3, 1240.f, 180, 161.f, TEXT("Viper_07"), TEXT("M4A1"), 42);
}

void AMainPlayerController::RWW_HitTest()
{
	Server_DebugHit(HitFeedbackComponent->GetDebugHitDamage(), FMath::FRandRange(-180.0f, 180.0f));
}

void AMainPlayerController::RWW_HitBurst()
{
	HitFeedbackComponent->ToggleDebugBurst();
}

void AMainPlayerController::RWW_HitHeal()
{
	HitFeedbackComponent->StopDebugBurst();
	Server_RunDebugAction(2); // 체력/마나 가득 채우기
}

void AMainPlayerController::RWW_ShieldCharge()
{
	HitFeedbackComponent->StopDebugBurst();
	// 한 번에 25씩 영구 보호막을 준다.
	Server_RunDebugAction(3);
	Server_RunDebugAction(3);
}

void AMainPlayerController::RWW_ShieldBreak()
{
	HitFeedbackComponent->StopDebugBurst();
	const AMainCharacter* DebugCharacter = Cast<AMainCharacter>(GetPawn());
	const UMainAttributeSet* Attributes = DebugCharacter ? DebugCharacter->GetMainAttributeSet() : nullptr;
	if (Attributes && Attributes->GetShield() > 0.0f)
	{
		Server_DebugHit(Attributes->GetShield(), FMath::FRandRange(-180.0f, 180.0f));
	}
}

void AMainPlayerController::Server_DebugHit_Implementation(float Damage, float SourceYawOffset)
{
#if !UE_BUILD_SHIPPING
	if (AMainCharacter* ControlledCharacter = Cast<AMainCharacter>(GetPawn()))
	{
		const FRotator SourceRotation(0.0f, GetControlRotation().Yaw + SourceYawOffset, 0.0f);
		ControlledCharacter->DebugDamageSource = ControlledCharacter->GetActorLocation() + SourceRotation.Vector() * 1000.0f;
		UGameplayStatics::ApplyDamage(ControlledCharacter, Damage, this, ControlledCharacter, UDamageType::StaticClass());
		// 이 피해로 죽었어도 객체는 남아 있으므로 되돌려 둔다.
		ControlledCharacter->DebugDamageSource.Reset();
	}
#endif
}

void AMainPlayerController::Client_OnKillConfirmed_Implementation(const FKillNotice& Notice)
{
	if (HUDWidgetInstance)
	{
		HUDWidgetInstance->ReceiveKillConfirmed();
		HUDWidgetInstance->ShowKillPopup(Notice);
	}
}

void AMainPlayerController::Client_OnItemAcquired_Implementation(FName ItemIndex)
{
	const UItemDataManager* ItemMgr = GetGameInstance() ? GetGameInstance()->GetSubsystem<UItemDataManager>() : nullptr;
	const FString ItemName = ItemMgr ? ItemMgr->GetItemNameText(ItemIndex).ToString() : FString();
	UE_LOG(LogTemp, Log, TEXT("[ProjectRWW] 아이템 획득: %s (%s)"), *ItemIndex.ToString(), *ItemName);

	if (HUDWidgetInstance)
	{
		HUDWidgetInstance->ShowItemPopup(ItemIndex);
	}
}

void AMainPlayerController::ShowSkillProgress(float DurationSeconds)
{
	if (HUDWidgetInstance)
	{
		HUDWidgetInstance->ShowSkillProgress(DurationSeconds);
	}
}

void AMainPlayerController::HideSkillProgress()
{
	if (HUDWidgetInstance)
	{
		HUDWidgetInstance->HideSkillProgress();
	}
}

void AMainPlayerController::Client_OnPlayerDied_Implementation(const FMainPlayerRecord& Record, int32 FinalKillStreak, float DamageDealt, int32 CreditGained, float AliveSeconds, const FString& KillerName, const FString& KillerWeapon, int32 KillDistanceM)
{
	// 사망 시엔 사망 UI만 남기고 다른 목적으로 열려있던 UI는 전부 닫는다.
	CloseAllGameplayUI();

	TSubclassOf<UMainDeathWidget> WidgetClass = bUseDeathScreenUI ? TSubclassOf<UMainDeathWidget>(UDeathScreenWidget::StaticClass()) : DeathWidgetClass;
	if (WidgetClass)
	{
		DeathWidgetInstance = CreateWidget<UMainDeathWidget>(this, WidgetClass);
		if (DeathWidgetInstance)
		{
			DeathWidgetInstance->PlayerRecord = Record;
			DeathWidgetInstance->FinalKillStreak = FinalKillStreak;
			if (UDeathScreenWidget* Screen = Cast<UDeathScreenWidget>(DeathWidgetInstance))
			{
				// 처치·연속 처치·가한 피해·크레딧은 실제 값. 나머지(처치자, 생존 시간 등)는 아직 더미.
				FDeathScreenData Data = UDeathScreenWidget::MakeDummyData();
				Data.CreditTotal = Record.Credit;
				Data.Kills = FinalKillStreak;   // 사망 때 리셋되므로 이번 생존의 처치 수와 같다
				Data.Streak = FinalKillStreak;
				Data.Damage = FMath::RoundToInt(DamageDealt);
				Data.CreditGain = CreditGained;
				Data.AliveSec = FMath::Max(0, FMath::FloorToInt(AliveSeconds));
				Data.KillerName = FText::FromString(KillerName);
				Data.WeaponName = FText::FromString(KillerWeapon);
				Data.HitPart = FText::GetEmpty();
				Data.DistanceM = KillDistanceM;
				Data.CreditPerKill = 0;   // 0이면 상세 문구를 "처치 N회"로 표시
				Screen->Show(Data);   // 내부에서 AddToViewport
			}
			else
			{
				DeathWidgetInstance->AddToViewport();
			}
			FInputModeUIOnly InputMode;
			InputMode.SetWidgetToFocus(DeathWidgetInstance->TakeWidget());   // Space / Esc 입력을 받기 위해
			SetInputMode(InputMode);
			SetShowMouseCursor(true);
		}
	}
}

void AMainPlayerController::Server_RequestRespawn_Implementation()
{
	if (!bIsDead)
	{
		return;
	}

	bIsDead = false;

	if (AGameModeBase* GameMode = GetWorld()->GetAuthGameMode())
	{
		GameMode->RestartPlayer(this);
	}
}

void AMainPlayerController::Server_RequestReturnToLobby_Implementation()
{
	// 살아있는 채로 로비 복귀를 요청하면, 자진 이탈로 간주해 사망과 동일하게 정산한다.
	if (!bIsDead)
	{
		if (AMainGameMode* GameMode = GetWorld()->GetAuthGameMode<AMainGameMode>())
		{
			GameMode->HandlePlayerDeath(this, nullptr);
		}
	}

	const FString LobbyAddress = GetDefault<UMainNetworkSettings>()->LobbyAddress;
	const FString TravelURL = FString::Printf(TEXT("%s?PlayerID=%s"), *LobbyAddress, *PlayerRecord.PlayerID);
	ClientTravel(TravelURL, ETravelType::TRAVEL_Absolute);
}

void AMainPlayerController::RWW_SpawnExtractionMarker(float X, float Y, float Z)
{
	if (!HasAuthority())
	{
		UE_LOG(LogTemp, Warning, TEXT("[ProjectRWW] RWW_SpawnExtractionMarker ignored: not server authority"));
		return;
	}

	FActorSpawnParameters SpawnParams;
	AMainMapMarker* NewMarker = GetWorld()->SpawnActor<AMainMapMarker>(FVector(X, Y, Z), FRotator::ZeroRotator, SpawnParams);

	if (NewMarker && NewMarker->MarkerComponent)
	{
		NewMarker->MarkerComponent->MarkerType = EMainMapMarkerType::Extraction;
		NewMarker->MarkerComponent->DisplayName = FText::FromString(TEXT("Test Extraction Point"));
		NewMarker->MarkerComponent->IconTint = FLinearColor::Green;

		UE_LOG(LogTemp, Log, TEXT("[ProjectRWW] Spawned %s at (%.1f, %.1f, %.1f)"), *GetNameSafe(NewMarker), X, Y, Z);
	}
	else
	{
		UE_LOG(LogTemp, Error, TEXT("[ProjectRWW] Failed to spawn AMainMapMarker at (%.1f, %.1f, %.1f)"), X, Y, Z);
	}
}

void AMainPlayerController::RWW_ClearMapMarkers()
{
	if (!HasAuthority())
	{
		UE_LOG(LogTemp, Warning, TEXT("[ProjectRWW] RWW_ClearMapMarkers ignored: not server authority"));
		return;
	}

	TArray<AActor*> FoundMarkers;
	UGameplayStatics::GetAllActorsOfClass(GetWorld(), AMainMapMarker::StaticClass(), FoundMarkers);

	for (AActor* Marker : FoundMarkers)
	{
		Marker->Destroy();
	}

	UE_LOG(LogTemp, Log, TEXT("[ProjectRWW] Cleared %d map marker(s)"), FoundMarkers.Num());
}

void AMainPlayerController::RWW_AddItem(const FString& ItemIndex)
{
	if (InventoryComponent)
	{
		// AddItem()을 직접 부르지 않고 RPC를 거친다 - 클라이언트에서 이 명령어를
		// 입력해도 항상 서버의 진짜 데이터에 반영되게 하기 위함.
		InventoryComponent->Server_AddItem(FName(*ItemIndex));
	}
}

void AMainPlayerController::RWW_EquipPerk(EPerkSlot PerkSlot, const FString& PerkIndex)
{
	if (PerkLoadoutComponent)
	{
		PerkLoadoutComponent->Server_DebugEquipPerk(PerkSlot, FName(*PerkIndex));
	}
}

void AMainPlayerController::RWW_UnequipPerk(EPerkSlot PerkSlot)
{
	if (PerkLoadoutComponent)
	{
		PerkLoadoutComponent->Server_DebugUnequipPerk(PerkSlot);
	}
}

void AMainPlayerController::RWW_TriggerPerk(EPerkSlot PerkSlot)
{
	if (PerkLoadoutComponent)
	{
		PerkLoadoutComponent->Server_DebugTriggerPerk(PerkSlot);
	}
}

void AMainPlayerController::OnDebugRunKey()
{
	Server_RunDebugAction(DebugActionIndex);
}

void AMainPlayerController::OnDebugNextKey()
{
	DebugActionIndex = (DebugActionIndex + 1) % DebugActionCount;

	static const TCHAR* ActionNames[DebugActionCount] = { TEXT("자신에게 데미지 10"), TEXT("자신 즉시 사망"), TEXT("체력/마나 가득 채우기"), TEXT("영구 보호막 25"), TEXT("10초 보호막 25") };
	const FString Message = FString::Printf(TEXT("[디버그] F7 동작 %d: %s"), DebugActionIndex, ActionNames[DebugActionIndex]);
	UE_LOG(LogTemp, Log, TEXT("[ProjectRWW]%s"), *Message);
	if (GEngine)
	{
		GEngine->AddOnScreenDebugMessage(INDEX_NONE, 3.0f, FColor::Yellow, Message);
	}
}

void AMainPlayerController::Server_RunDebugAction_Implementation(int32 ActionIndex)
{
#if !UE_BUILD_SHIPPING
	// 서버에서만 실행된다. 대상은 항상 이 컨트롤러의 폰(자기 자신)이다.
	APawn* ControlledPawn = GetPawn();
	if (!ControlledPawn)
	{
		return;
	}

	switch (ActionIndex)
	{
	case 0: // 자신에게 데미지 10 -실제 피격과 같은 경로(TakeAnyDamage → OnTakeAnyDamage_GAS)를 탄다.
	{
		// 사망하면 폰이 바뀔 수 있어 위치를 먼저 구한다. 정면에서 맞은 것으로 표시된다.
		const FVector SourceLocation = ControlledPawn->GetActorLocation() + ControlledPawn->GetActorForwardVector() * 100.0f;
		AMainCharacter* DebugCharacter = Cast<AMainCharacter>(ControlledPawn);
		if (DebugCharacter)
		{
			DebugCharacter->DebugDamageSource = SourceLocation;
		}
		UGameplayStatics::ApplyDamage(ControlledPawn, 10.0f, this, ControlledPawn, UDamageType::StaticClass());
		if (DebugCharacter)
		{
			DebugCharacter->DebugDamageSource.Reset();
		}
		// 총에 맞을 때와 같은 피격 알림(소리, 방향 표시).
		Client_OnDamaged(SourceLocation, 10.0f, false);
		break;
	}

	case 1: // 자신 즉시 사망 - 충분히 큰 데미지로 사망 경로(HandlePlayerDeath)를 그대로 태운다.
		UGameplayStatics::ApplyDamage(ControlledPawn, 100000.0f, this, ControlledPawn, UDamageType::StaticClass());
		break;

	case 2: // 체력/마나 가득 채우기
		if (AMainPlayerState* MainPS = GetPlayerState<AMainPlayerState>())
		{
			MainPS->RefillStatsToFull();
			MainPS->ForceNetUpdate();
		}
		break;

	case 3: // 영구 보호막 25
	case 4: // 10초 보호막 25
		if (AMainPlayerState* MainPS = GetPlayerState<AMainPlayerState>())
		{
			if (UAbilitySystemComponent* ASC = MainPS->GetAbilitySystemComponent())
			{
				ShieldSystem::Grant(*ASC, 25.0f, ActionIndex == 4 ? 10.0f : 0.0f);
			}
		}
		break;

	default:
		break;
	}
#endif
}

void AMainPlayerController::NotifySkillFailed(bool bNotEnoughMana, bool bPerk)
{
	if (!IsLocalController())
	{
		return;
	}
	if (!bPerk)
	{
		OnItemSkillFailed.Broadcast();
	}
	if (HUDWidgetInstance)
	{
		HUDWidgetInstance->ReceiveSkillFailed(bNotEnoughMana, bPerk);
	}
}

void AMainPlayerController::SetGameplayMappingEnabled(bool bEnabled)
{
	UEnhancedInputLocalPlayerSubsystem* Subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(GetLocalPlayer());
	if (!Subsystem || !GameplayMappingContext)
	{
		return;
	}

	if (bEnabled)
	{
		Subsystem->AddMappingContext(GameplayMappingContext, 0);
	}
	else
	{
		Subsystem->RemoveMappingContext(GameplayMappingContext);
	}
}

void AMainPlayerController::AddGameplayInputBlock(const UUserWidget* Widget)
{
	GameplayInputBlockers.Add(Widget);
	RefreshGameplayMapping();
}

void AMainPlayerController::RemoveGameplayInputBlock(const UUserWidget* Widget)
{
	// 이미 빠진 위젯이면 다시 적용하지 않는다. 다시 적용하면 누르고 있는 발사가 떼는 입력을 잃는다.
	if (GameplayInputBlockers.Remove(Widget) > 0)
	{
		RefreshGameplayMapping();
	}
}

void AMainPlayerController::RefreshGameplayMapping()
{
	// 해제를 알리지 못하고 사라진 위젯을 지운다.
	for (auto It = GameplayInputBlockers.CreateIterator(); It; ++It)
	{
		if (!It->IsValid())
		{
			It.RemoveCurrent();
		}
	}
	SetGameplayMappingEnabled(GameplayInputBlockers.IsEmpty());
}

void AMainPlayerController::SetupInputComponent()
{
	Super::SetupInputComponent();

	if (UEnhancedInputLocalPlayerSubsystem* Subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(GetLocalPlayer()))
	{
		if (DefaultMappingContext)
		{
			Subsystem->AddMappingContext(DefaultMappingContext, 0);
		}
	}
	SetGameplayMappingEnabled(true);

	if (UEnhancedInputComponent* EnhancedInput = Cast<UEnhancedInputComponent>(InputComponent))
	{
		if (ToggleMapAction)
		{
			EnhancedInput->BindAction(ToggleMapAction, ETriggerEvent::Started, this, &AMainPlayerController::OnToggleMap);
		}

		if (ToggleInventoryAction)
		{
			EnhancedInput->BindAction(ToggleInventoryAction, ETriggerEvent::Started, this, &AMainPlayerController::OnToggleInventory);
		}

		if (ToggleMenuAction)
		{
			EnhancedInput->BindAction(ToggleMenuAction, ETriggerEvent::Started, this, &AMainPlayerController::OnToggleMenu);
		}

		for (const FAbilityInputBinding& Binding : AbilityInputBindings)
		{
			if (Binding.InputAction && Binding.InputTag.IsValid())
			{
				EnhancedInput->BindAction(Binding.InputAction, ETriggerEvent::Started, this, &AMainPlayerController::OnAbilityInputPressed, Binding.InputTag);
				EnhancedInput->BindAction(Binding.InputAction, ETriggerEvent::Completed, this, &AMainPlayerController::OnAbilityInputReleased, Binding.InputTag);
				EnhancedInput->BindAction(Binding.InputAction, ETriggerEvent::Canceled, this, &AMainPlayerController::OnAbilityInputReleased, Binding.InputTag);
			}
		}

		for (int32 i = 0; i < HotbarSlotActions.Num(); ++i)
		{
			if (HotbarSlotActions[i])
			{
				EnhancedInput->BindAction(HotbarSlotActions[i], ETriggerEvent::Started, this, &AMainPlayerController::OnHotbarKeyPressed, i);
			}
		}
	}

	// 인벤토리 단축키. 다른 곳의 같은 키를 가로채지 않는다.
	if (InputComponent)
	{
		InputComponent->BindKey(EKeys::T, IE_Pressed, this, &AMainPlayerController::OnInventorySortKey).bConsumeInput = false;
		InputComponent->BindKey(EKeys::G, IE_Pressed, this, &AMainPlayerController::OnInventoryDropKey).bConsumeInput = false;
		InputComponent->BindKey(EKeys::LeftMouseButton, IE_Pressed, this, &AMainPlayerController::OnInventoryOutsideClick).bConsumeInput = false;
	}

#if !UE_BUILD_SHIPPING
	// 디버그 키. Enhanced Input 에셋 없이 키를 직접 묶는다(출시 빌드에는 포함되지 않음).
	if (InputComponent)
	{
		InputComponent->BindKey(EKeys::F7, IE_Pressed, this, &AMainPlayerController::OnDebugRunKey);
		InputComponent->BindKey(EKeys::F10, IE_Pressed, this, &AMainPlayerController::OnDebugNextKey);
	}
#endif
}

void AMainPlayerController::OnToggleMap(const FInputActionValue& Value)
{
	// 인벤토리를 보는 중의 지도 키(Tab)는 인벤토리만 닫는다.
	if (ActivePanel == EMainUIPanel::Inventory)
	{
		ClosePanel(EMainUIPanel::Inventory);
		return;
	}
	TogglePanel(EMainUIPanel::Map);
}

void AMainPlayerController::OnToggleInventory(const FInputActionValue& Value)
{
	TogglePanel(EMainUIPanel::Inventory);
}

void AMainPlayerController::PlayDashScreenEffect(float DurationSeconds)
{
	if (HUDWidgetInstance)
	{
		HUDWidgetInstance->ReceiveDashStarted(DurationSeconds);
	}
}

void AMainPlayerController::OnAbilityInputPressed(FGameplayTag InputTag)
{
	// 인벤토리/지도/메뉴를 보는 중에는 어빌리티를 쓰지 않는다.
	if (ActivePanel != EMainUIPanel::None)
	{
		return;
	}
	if (UInputTagAbilitySystemComponent* ASC = GetInputTagAbilitySystem())
	{
		ASC->AbilityInputTagPressed(InputTag);
	}
}

void AMainPlayerController::OnAbilityInputReleased(FGameplayTag InputTag)
{
	// 뗌은 패널이 열려도 전달한다(누른 상태가 남지 않게).
	if (UInputTagAbilitySystemComponent* ASC = GetInputTagAbilitySystem())
	{
		ASC->AbilityInputTagReleased(InputTag);
	}
}

UInputTagAbilitySystemComponent* AMainPlayerController::GetInputTagAbilitySystem() const
{
	const AMainPlayerState* MainPS = GetPlayerState<AMainPlayerState>();
	return MainPS ? Cast<UInputTagAbilitySystemComponent>(MainPS->GetAbilitySystemComponent()) : nullptr;
}

void AMainPlayerController::OnToggleMenu(const FInputActionValue& Value)
{
	// 인벤토리를 보는 중의 메뉴 키(Esc)는 인벤토리만 닫는다.
	if (ActivePanel == EMainUIPanel::Inventory)
	{
		ClosePanel(EMainUIPanel::Inventory);
		return;
	}
	TogglePanel(EMainUIPanel::Menu);
}

void AMainPlayerController::CloseInventory()
{
	ClosePanel(EMainUIPanel::Inventory);
}

void AMainPlayerController::OnInventorySortKey()
{
	if (ActivePanel == EMainUIPanel::Inventory && InventoryWidgetInstance)
	{
		InventoryWidgetInstance->SortBag();
	}
}

void AMainPlayerController::OnInventoryDropKey()
{
	if (ActivePanel == EMainUIPanel::Inventory && InventoryWidgetInstance)
	{
		InventoryWidgetInstance->DropSelected();
	}
	else if (ActivePanel == EMainUIPanel::None && InventoryComponent && InventoryComponent->EquippedSlotIndex != INDEX_NONE)
	{
		// 창이 닫혀 있으면 손에 든 아이템을 버린다. 죽은 상태 등은 서버가 걸러낸다.
		InventoryComponent->Server_DropSlot(InventoryComponent->EquippedSlotIndex);
	}
}

void AMainPlayerController::OnInventoryOutsideClick()
{
	// 창과 칸을 누른 클릭은 위젯이 소비해 여기까지 오지 않는다. 핫바 칸 사이 틈만 걸러낸다.
	if (ActivePanel != EMainUIPanel::Inventory
		|| (HotbarWidgetInstance && HotbarWidgetInstance->IsOverSlotArea(FSlateApplication::Get().GetCursorPos())))
	{
		return;
	}
	CloseInventory();
}

void AMainPlayerController::CloseMenu()
{
	ClosePanel(EMainUIPanel::Menu);
}

bool AMainPlayerController::HasPanelWidgetClass(EMainUIPanel Panel) const
{
	switch (Panel)
	{
	case EMainUIPanel::Inventory:
		return InventoryWidgetClass.Get() != nullptr;
	case EMainUIPanel::Map:
		return MapWidgetClass.Get() != nullptr;
	case EMainUIPanel::Menu:
		return MenuWidgetClass.Get() != nullptr;
	default:
		return false;
	}
}

void AMainPlayerController::TogglePanel(EMainUIPanel Panel)
{
	if (Panel != EMainUIPanel::None && ActivePanel == Panel)
	{
		ClosePanel(Panel);
	}
	else
	{
		OpenPanel(Panel);
	}
}

void AMainPlayerController::OpenPanel(EMainUIPanel Panel)
{
	if (Panel == EMainUIPanel::None || ActivePanel == Panel)
	{
		return;
	}

	// 사망 UI가 떠 있는 동안에는 어떤 패널도 열지 않는다(사망 시 HUD를 포함한 모든 위젯이 닫히고 사망 위젯만 남는다).
	if (DeathWidgetInstance && DeathWidgetInstance->IsInViewport())
	{
		return;
	}

	// 위젯 클래스가 지정되지 않은 패널은 열 수 없다. 다른 패널을 닫지도 않는다.
	if (!HasPanelWidgetClass(Panel))
	{
		return;
	}

	// 메뉴는 인벤토리/지도보다 우선한다: 메뉴가 열려 있는 동안은 다른 패널을 열 수 없다.
	if (ActivePanel == EMainUIPanel::Menu && Panel != EMainUIPanel::Menu)
	{
		return;
	}

	// 패널은 한 번에 하나만 열린다: 열려 있는 다른 패널은 먼저 닫는다(나중에 연 것이 우선).
	if (ActivePanel != EMainUIPanel::None)
	{
		ClosePanelWidget(ActivePanel);
		ActivePanel = EMainUIPanel::None;
	}

	if (OpenPanelWidget(Panel))
	{
		ActivePanel = Panel;
	}

	ApplyInputModeForActivePanel();

	if (ActivePanel == EMainUIPanel::Inventory)
	{
		// SetInputMode의 캡처 해제는 이번 프레임의 Slate 틱에서 처리되면서 커서를 옮길 수 있으므로 다음 틱에 되돌린다.
		GetWorldTimerManager().SetTimerForNextTick(this, &AMainPlayerController::RestoreInventoryCursorPosition);
	}
}

void AMainPlayerController::SaveInventoryCursorPosition()
{
	const ULocalPlayer* LocalPlayer = GetLocalPlayer();
	const TSharedPtr<SViewport> Viewport = LocalPlayer && LocalPlayer->ViewportClient
		? LocalPlayer->ViewportClient->GetGameViewportWidget() : nullptr;
	if (Viewport)
	{
		SavedInventoryCursorPosition = FVector2D(Viewport->GetCachedGeometry().AbsoluteToLocal(FSlateApplication::Get().GetCursorPos()));
	}
}

void AMainPlayerController::RestoreInventoryCursorPosition()
{
	// 그 사이에 인벤토리가 다시 닫혔으면 커서를 건드리지 않는다.
	if (ActivePanel != EMainUIPanel::Inventory || !SavedInventoryCursorPosition.IsSet())
	{
		return;
	}

	const ULocalPlayer* LocalPlayer = GetLocalPlayer();
	const TSharedPtr<SViewport> Viewport = LocalPlayer && LocalPlayer->ViewportClient
		? LocalPlayer->ViewportClient->GetGameViewportWidget() : nullptr;
	if (Viewport)
	{
		FSlateApplication::Get().SetCursorPos(FVector2D(Viewport->GetCachedGeometry().LocalToAbsolute(SavedInventoryCursorPosition.GetValue())));
	}
}

void AMainPlayerController::ClosePanel(EMainUIPanel Panel)
{
	// 지금 열려 있는 패널이 아니면 아무것도 하지 않는다 - 다른 패널이 설정한 입력 모드를 건드리지 않기 위함.
	if (Panel == EMainUIPanel::None || ActivePanel != Panel)
	{
		return;
	}

	ClosePanelWidget(Panel);
	ActivePanel = EMainUIPanel::None;
	ApplyInputModeForActivePanel();
}

bool AMainPlayerController::OpenPanelWidget(EMainUIPanel Panel)
{
	switch (Panel)
	{
	case EMainUIPanel::Inventory:
		if (!InventoryWidgetInstance)
		{
			InventoryWidgetInstance = CreateWidget<UMainInventoryScreenWidget>(this, InventoryWidgetClass);
			if (InventoryWidgetInstance)
			{
				InventoryWidgetInstance->SetContainerComponent(InventoryComponent);
				InventoryWidgetInstance->SetHotbarGrid(HotbarWidgetInstance);
			}
		}
		if (!InventoryWidgetInstance)
		{
			return false;
		}
		// 닫기 움직임이 끝나기 전에 다시 여는 경우, 떼었다가 처음부터 연다.
		if (InventoryWidgetInstance->IsInViewport())
		{
			InventoryWidgetInstance->RemoveFromParent();
		}
		InventoryWidgetInstance->AddToViewport();  // HUD 핫바는 그대로 두고, 핫바(ZOrder 1)가 그 앞에 그려진다
		return true;

	case EMainUIPanel::Map:
		if (!MapWidgetInstance)
		{
			MapWidgetInstance = CreateWidget<UMainMapWidget>(this, MapWidgetClass);
		}
		if (!MapWidgetInstance)
		{
			return false;
		}
		MapWidgetInstance->AddToViewport(2);
		return true;

	case EMainUIPanel::Menu:
		if (!MenuWidgetInstance)
		{
			MenuWidgetInstance = CreateWidget<UUserWidget>(this, MenuWidgetClass);
		}
		if (!MenuWidgetInstance)
		{
			return false;
		}
		MenuWidgetInstance->AddToViewport(2);
		return true;

	default:
		return false;
	}
}

void AMainPlayerController::ClosePanelWidget(EMainUIPanel Panel)
{
	switch (Panel)
	{
	case EMainUIPanel::Inventory:
		// 드래그 중에 인벤토리를 닫으면 입력 모드가 게임 전용으로 바뀌면서 Slate가
		// 마우스 업 이벤트를 못 받아 드래그 오퍼레이션이 끝나지 못하고 유령 아이콘이
		// 화면에 계속 남는다. 닫기 전에 진행 중인 드래그를 강제로 취소한다.
		UWidgetBlueprintLibrary::CancelDragDrop();

		if (InventoryWidgetInstance && InventoryWidgetInstance->IsInViewport())
		{
			// 입력 모드가 바뀌기 전, 아직 커서가 보이는 동안 위치를 기억한다.
			SaveInventoryCursorPosition();
			InventoryWidgetInstance->PlayClose();
		}
		break;

	case EMainUIPanel::Map:
		if (MapWidgetInstance && MapWidgetInstance->IsInViewport())
		{
			MapWidgetInstance->RemoveFromParent();
		}
		break;

	case EMainUIPanel::Menu:
		if (MenuWidgetInstance && MenuWidgetInstance->IsInViewport())
		{
			MenuWidgetInstance->RemoveFromParent();
		}
		break;

	default:
		break;
	}
}

void AMainPlayerController::ApplyInputModeForActivePanel()
{
	// 입력 모드와 마우스 커서는 여기서만 정한다. 패널이 하나라도 열려 있으면 UI 조작이 가능해야 하고,
	// 없으면 게임 입력으로 복귀한다.
	// UIOnly로 하면 컨트롤러의 입력 바인딩이 동작하지 않아 키로 다시 닫을 수 없으므로 GameAndUI를 쓴다.
	// 게임은 멈추지 않는다(멀티플레이에서 일시정지 금지). 서버/복제와 무관한 로컬 상태다.
	if (ActivePanel == EMainUIPanel::None)
	{
		SetInputMode(FInputModeGameOnly());
		SetShowMouseCursor(false);
	}
	else
	{
		SetInputMode(FInputModeGameAndUI());
		SetShowMouseCursor(true);
	}
}

void AMainPlayerController::OnHotbarKeyPressed(int32 SlotIndex)
{
	if (InventoryComponent)
	{
		InventoryComponent->Server_EquipItem(SlotIndex);
	}
}

void AMainPlayerController::OnRep_IsExtracting()
{
	if (bIsExtracting)
	{
		ExtractionStartTimeSeconds = GetWorld()->GetTimeSeconds();
	}
}

void AMainPlayerController::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME_CONDITION(AMainPlayerController, KillStreak, COND_OwnerOnly);
	DOREPLIFETIME_CONDITION(AMainPlayerController, bIsExtracting, COND_OwnerOnly);
	DOREPLIFETIME_CONDITION(AMainPlayerController, ExtractionDuration, COND_OwnerOnly);
}

