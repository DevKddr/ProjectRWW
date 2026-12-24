// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "MainCharacter.generated.h"

class UInputMappingContext;
class UInputAction;
struct FInputActionValue;
class UPlayerMovementComponent;

// 팩의 Gait 값과 동일 규칙(0=Idle, 1=Walk, 2=Sprint). ReceiveMovementChange()에
// 넘길 때만 float으로 변환한다.
UENUM(BlueprintType)
enum class EMovementStatus : uint8
{
	Idle,
	Walk,
	Sprint
};

UCLASS()
class PROJECTRWW_API AMainCharacter : public ACharacter
{
	GENERATED_BODY()

public:
	AMainCharacter(const FObjectInitializer& ObjectInitializer);

	// 이 캐릭터의 이동 컴포넌트(스프린트/조준 의도를 이동 패킷에 실어 보내는 확장 CMC).
	UPlayerMovementComponent* GetPlayerMovement() const;

	// PlayerState의 AttributeSet에서 이동 스탯을 가져온다. 이동/HP/Mana 등 모든 스탯이
	// GAS로 통합되면서, 캐릭터 자신은 더 이상 이 값들을 로컬로 들고 있지 않는다.
	UFUNCTION(BlueprintPure, Category = "GAS")
	class UMainAttributeSet* GetMainAttributeSet() const;

	// 디버그 피격(RWW_HitTest)에서만 피해 방향을 지정한다. 서버에서 ApplyDamage 동안만 값이 있다.
	TOptional<FVector> DebugDamageSource;

	// 지금 달리기(Sprint) 중인지. 이동 컴포넌트의 스프린트 상태를 그대로 읽는다. 서버는 클라이언트가 이동 패킷에
	// 실어 보낸 값을 검증 없이 그대로 쓴다(이전 RPC 방식도 검증은 없었다) - 서버 판정에 쓸 때 이 점에 유의.
	UFUNCTION(BlueprintPure, Category = "Movement")
	bool IsSprinting() const;

	// 다른 클라이언트에게 "지금 이 캐릭터가 Idle/Walk/Sprint 중 뭘 보여줘야 하는지"를
	// 전달하는 리플리케이트 값. 스프린트 상태(이동 컴포넌트)와 실제 이동 여부를
	// 서버가 합쳐서 계산한다 - 나중에 이동속도에 배율이 붙어도 이 판단 로직은 안 바뀐다.
	UPROPERTY(ReplicatedUsing = OnRep_MovementChange)
	EMovementStatus MovementStatus = EMovementStatus::Idle;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Weapon")
	TObjectPtr<class UMainWeaponComponent> WeaponComponent;

	// 바라보는 줍기 대상 감지 + F 입력 처리. HUD가 OnFocusChanged를 구독한다.
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Interaction")
	TObjectPtr<class UInteractionComponent> InteractionComponent;

	// 지정한 대상을 내 화면에 붉게 보여 준다.
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Reveal")
	TObjectPtr<class UEnemyRevealComponent> EnemyRevealComponent;

	// 적 외곽에 붉은 테두리를 그리는 포스트 프로세스 머티리얼. 내 카메라에 걸고, 적 몸에는 커스텀 스텐실 2를 쓴다.
	// 팀이 없어서 내가 조종하지 않는 캐릭터는 모두 적이다. 비워 두면 테두리를 그리지 않는다.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Enemy")
	TObjectPtr<class UMaterialInterface> EnemyOutlineMaterial;

	// 화면에 보이는 적은 거리와 관계없이 표시한다. 비용을 줄이고 싶을 때만 제한을 건다.
	// 거리(cm) 0은 제한 없음. 인원은 가까운 순으로 이 수까지 표시하며 0이면 테두리를 끈다.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Enemy", meta = (ClampMin = "0"))
	float EnemyOutlineMaxDistance = 0.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Enemy", meta = (ClampMin = "0"))
	int32 EnemyOutlineMaxCount = 100;

	// 내 화면에서만 부른다. 표시할 적을 골라 커스텀 뎁스를 켜고 끄며, 대상이 없으면 화면 효과도 뺀다.
	void UpdateEnemyOutlines();

	double NextEnemyOutlineUpdateTime = 0.0;

	// 아래 이벤트들은 Kinemation Tactical Shooter Pack 애니메이션 컴포넌트를 실제로
	// 구동하는 지점이다. C++은 "언제 뭐가 바뀌었는지"만 알려주고, 그 값으로 서드파티
	// BP 컴포넌트(AC_RecoilAnimation 등)의 함수를 부르는 건 BP_MainCharacter 쪽
	// 이벤트 구현부가 담당한다 - C++이 서드파티 BP 전용 클래스 타입을 몰라도 되게 하기 위함.
	// 게임플레이 로직에는 전혀 관여하지 않는 순수 표시(애니메이션) 전용 훅이라, 이
	// 이벤트들의 구현부를 전부 비워놔도 게임 자체는 원래대로 동작한다.

	// 총알 한 발이 실제로 나갈 때마다 호출된다 (버튼 누름이 아니라 실제 발사 시점).
	// RequestFire()가 쏘는 클라이언트 본인 컴퓨터에서 로컬로 실행하므로, 이 이벤트도
	// 본인 화면에서만 실행된다.
	UFUNCTION(BlueprintImplementableEvent, Category = "Animation")
	void ReceiveWeaponFire();

	// 발사 입력을 뗐을 때(연사 중단) 호출된다. 본인 클라이언트에서만 실행된다.
	UFUNCTION(BlueprintImplementableEvent, Category = "Animation")
	void ReceiveWeaponFireStopped();

	// 이 캐릭터가 쏜 총알이 뭔가에 맞았을 때, 그걸 볼 수 있는 모든 클라이언트(쏜 사람 본인 포함)에서 호출된다.
	// 명중 지점의 파티클/탄흔/소리는 BP 구현부가 재생한다. Normal은 맞은 표면의 법선, Direction은 총알이 날아온
	// 방향(단위 벡터)이다. SurfaceType은 맞은 표면의 물리 머티리얼에서 온 값(지정 안 됐으면 Default),
	// bHitCharacter는 캐릭터에 맞았는지, bHeadshot은 머리에 맞았는지, bHitSimulatingObject는 맞은 것이
	// 물리로 움직이는 물체인지다(그 경우 월드 위치 이펙트가 물체를 못 따라가므로 BP가 건너뛴다).
	// 전용 서버에서는 호출되지 않는다 - 그릴 화면이 없기 때문.
	UFUNCTION(BlueprintImplementableEvent, Category = "Combat")
	void ReceiveHitEffect(FVector Location, FVector Normal, FVector Direction, EPhysicalSurface SurfaceType, bool bHitCharacter, bool bHeadshot, bool bHitSimulatingObject);

	// [BulletTracer] begin
	// 이 캐릭터가 쏜 총알 한 발의 궤적(Start -> End)을 그릴 수 있게, 볼 수 있는 모든 클라이언트(쏜 사람 본인 포함)에서
	// 탄마다 한 번씩 호출된다. ReceiveHitEffect와 달리 맞았는지와 상관없이 빗나간 탄도 호출된다(End는 맞았으면 명중
	// 지점, 빗나갔으면 사거리 끝). 샷건은 펠릿마다 호출된다. Start는 서버가 보낸 트레이스 시작점(보통 카메라 위치)이라,
	// 총구에서 나가는 모습으로 보이게 하려면 BP에서 총구 소켓 위치로 바꿔서 쓴다. 전용 서버에서는 호출되지 않는다.
	//
	// [총기별 트레일 설정 - BP 구현 메모]
	// BP_MainCharacter가 이 이벤트에서 현재 든 무기(BP_TacticalShooterWeapon)의 TracerSystem / TracerTravelTime /
	// TracerTrailDuration을 캐릭터의 BulletTracerSystem / TravelTime / TrailDuration에 복사한 뒤 BP_BulletTracer를 스폰한다.
	// 무기 BP의 Class Defaults에서 무기마다 값을 바꾼다 (TracerSystem이 비면 NS_BulletTracer 기본 시스템 사용).
	// 제한 사항:
	//  - 커스텀 Niagara 시스템은 NS_BulletTracer와 같은 유저 파라미터(Hit, InitialSpeed, SpawnPosition, TrailDuration)가
	//    있어야 한다. 없으면 해당 값은 무시된다. NS_BulletTracer를 복제해서 만들 것.
	//  - 무기 캐스트가 실패(비무기 아이템 등)하면 캐릭터의 트레이서 값이 초기화되지 않아 이전 무기의 값이 남을 수 있다.
	//  - 트레일은 움직이는 액터(BP_BulletTracer)에 붙어야 보인다. 제자리에 Niagara만 스폰하면 리본이 그려지지 않는다.
	//  - 발사 궤적 디버그 선(DrawDebugLine)은 콘솔 변수 rww.DebugFireLines 1 로만 켜진다 (기본 꺼짐).
	UFUNCTION(BlueprintImplementableEvent, Category = "Combat")
	void ReceiveBulletTracer(FVector Start, FVector End);
	// [BulletTracer] end

	// 조준(ADS) 시작/종료 시 호출된다. 본인 클라이언트에서만 실행된다.
	UFUNCTION(BlueprintImplementableEvent, Category = "Animation")
	void ReceiveADSChange(bool bIsAiming);

	// 무기를 장착해서 발사모드가 확정될 때 호출된다. weapons.json의 FireMode 값
	// ("FullAuto"/"Burst"/"Semi" 등)을 그대로 전달한다. EquipWeapon()이 서버와
	// 모든 클라이언트에서 각자 실행되므로, 이 이벤트도 서버+전체 클라이언트에서 호출된다.
	UFUNCTION(BlueprintImplementableEvent, Category = "Animation")
	void ReceiveFireModeChange(FName NewFireMode);

	// 이동 상태가 바뀔 때 호출된다. 0=Idle, 1=Walk, 2=Sprint (팩의 Gait 값과 동일 규칙).
	UFUNCTION(BlueprintImplementableEvent, Category = "Animation")
	void ReceiveMovementChange(float Gait);

	// 무기를 새로 장착했을 때 호출된다. BP 쪽에서 이 값으로 무기별 리코일/IK 데이터
	// 애셋을 찾아 AC_RecoilAnimation::Init() 등에 넘겨준다. ReceiveFireModeChange와
	// 같은 이유로 서버+전체 클라이언트에서 호출된다.
	UFUNCTION(BlueprintImplementableEvent, Category = "Animation")
	void ReceiveWeaponEquip(FName ItemIndex);

	// 무기가 아닌 아이템(빈손 포함, index "UNARMED")을 장착했을 때 호출된다.
	// ReceiveWeaponEquip과 대칭 구조 - BP 쪽에서 아이템 Actor를 스폰/부착하고
	// 그 Actor의 Draw()를 부르는 역할을 한다. ReceiveWeaponEquip과 같은 이유로
	// 서버+전체 클라이언트에서 호출된다.
	UFUNCTION(BlueprintImplementableEvent, Category = "Animation")
	void ReceiveItemEquip(FName ItemIndex);

	// 재장전 입력을 받으면 호출한다. 재장전이 시작되는 시점에 알려주는 역할.
	// 본인 클라이언트는 RequestReload()에서 즉시(서버 응답을 기다리지 않고) 로컬
	// 예측으로 호출되고, 다른 클라이언트는 bIsReloading 리플리케이션
	// (OnRep_IsReloading)을 통해 호출된다 - ReceiveADSChange와 같은 패턴.
	UFUNCTION(BlueprintImplementableEvent, Category = "Animation")
	void ReceiveReloadStart();

	// Single 타입(한 발씩 장전, 예: SG_1) 재장전 중 총알 한 발이 채워질 때마다 호출된다.
	// 본인 클라이언트는 로컬 예측 타이머(PlayClientReloadLoopStep)로, 원격 클라이언트는
	// CurrentAmmo 리플리케이션(OnRep_CurrentAmmo)으로 호출된다.
	UFUNCTION(BlueprintImplementableEvent, Category = "Animation")
	void ReceiveReloadLoop();

	// Single 타입 재장전이 정상적으로(발사로 중단되지 않고) 끝났을 때 호출된다.
	// 본인 클라이언트는 로컬 예측 타이머로, 원격 클라이언트는 전용 Multicast RPC
	// (MulticastReloadEnd)로 호출된다 - 발사로 중단된 경우엔 절대 호출되지 않는다.
	UFUNCTION(BlueprintImplementableEvent, Category = "Animation")
	void ReceiveReloadEnd();

	// 지금 손에 부착되어 있는 비무기 아이템 Actor(BP_Unarmed 등)를 반환한다.
	// WeaponComponent의 ActiveHandActor(무기/아이템 공용 슬롯)를, 무기가 장착 중이
	// 아닐 때만 반환한다 - GetMainWeapon()과 대칭되는 필터링. ActiveHandActor는
	// 원래 MainInventoryComponent(PlayerController 위)에 있었지만, PlayerController는
	// 오너 클라이언트에게만 리플리케이트되어 다른 플레이어가 이 값을 못 봐서
	// MainWeaponComponent(캐릭터 위) 쪽으로 옮겼다.
	UFUNCTION(BlueprintPure, Category = "Item")
	AActor* GetMainItem() const;

	// [FirstPersonRender] begin
	// 본인(로컬 조종) 클라이언트에서만 FirstPersonMesh와 그 자손(무기/부착물/이펙트)을 엔진의 First Person 렌더링으로
	// 그린다. 카메라의 FirstPersonScale만큼 카메라 쪽으로 축소해서 그려, 총과 몸이 벽을 뚫고 보이는 것을 막는다.
	// 원격 클라이언트/서버에서는 아무것도 바꾸지 않는다(First Person 타입은 장면 전체에 적용되므로 남의 캐릭터에 켜면 안 된다).
	// 무기를 새로 붙인 뒤에도 불러서 새 컴포넌트에 적용해야 한다(MainWeaponComponent::EquipVisual).
	// 끄는 법: 콘솔에서 rww.FirstPersonRendering 0 (바로 반영), 또는 이 함수 호출부를 모두 제거.
	void ApplyFirstPersonRendering();

	// First Person 렌더링에 쓸 카메라 FirstPersonScale (0.001~1.0). 작을수록 벽에서 더 멀리 떨어져 보인다.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "FirstPersonRender", meta = (ClampMin = "0.1", ClampMax = "1.0"))
	float FirstPersonRenderScale = 0.5f;
	// [FirstPersonRender] end

protected:
	virtual void BeginPlay() override;
	virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;

	virtual void PossessedBy(AController* NewController) override;
	virtual void OnRep_PlayerState() override;

	// PlayerState의 ASC에 자신을 Avatar로 연결하고, 사망/점프력 동기화 델리게이트를 건다.
	// PossessedBy(서버)/OnRep_PlayerState(클라이언트) 양쪽에서 호출된다 - GAS 공식 패턴.
	void InitAbilitySystem();

	// 점프력만 어트리뷰트에서 CMC로 옮긴다. 이동 속도는 UPlayerMovementComponent::GetMaxSpeed()가
	// 매 계산마다 직접 계산하므로 여기서 다루지 않는다.
	void SyncJumpPowerFromAttributes();

	// UMainAttributeSet::OnDeath에 바인딩되는 콜백. 실제 처리는 GameMode에 위임한다.
	UFUNCTION()
	void HandleAttributeDeath(AActor* Avatar, AController* Killer);

	// UMainAttributeSet::OnMovementAttributesChanged에 바인딩되는 콜백. 클라이언트에서 JumpPower가
	// 늦게 리플리케이트되어 도착해도 이 콜백이 점프력을 재동기화해 스스로 회복시킨다(이동 속도는
	// GetMaxSpeed()가 어트리뷰트를 직접 읽으므로 재동기화가 필요 없다).
	UFUNCTION()
	void HandleMovementAttributesChanged();

	// AActor::OnTakeAnyDamage에 바인딩되는 콜백. GE_Damage/GE_DamagedTag를 적용해
	// GAS 쪽 Health를 깎는다. 이름에 _GAS를 붙인 이유는 AActor의 OnTakeAnyDamage
	// 델리게이트 멤버와 이름이 겹치면 이름 가리기(name hiding)로 컴파일이 깨지기 때문이다.
	UFUNCTION()
	void OnTakeAnyDamage_GAS(AActor* DamagedActor, float Damage, const UDamageType* DamageType, AController* InstigatedBy, AActor* DamageCauser);

	// 피해를 받는 가장 앞 단계. 막는 퍽(PP_1)이 있으면 여기서 끝내고 0을 돌려준다.
	virtual float TakeDamage(float DamageAmount, struct FDamageEvent const& DamageEvent, class AController* EventInstigator, AActor* DamageCauser) override;

	// 이 캐릭터가 받는 피해에 곱할 배율. 피해를 준 쪽의 퍽 등 곱하는 요소를 여기서 모은다. 서버에서만 호출한다.
	float GetDamageMultiplier(AController* EventInstigator) const;

	// IA_Move가 들어오는 동안 계속 호출
	void OnMove(const FInputActionValue& Value);
	// IA_Look이 들어오는 동안 계속 호출
	void OnLook(const FInputActionValue& Value);

	void OnSprintStart(const FInputActionValue& Value);
	void OnSprintStop(const FInputActionValue& Value);

	// 스프린트 의도를 끄고 이동 연출을 걷기로 되돌린다. OnSprintStop과, 달리는 중 발사/조준 입력이 함께 쓴다.
	void CancelSprint();

	// 이동 입력이 끊겼을 때(IA_Move가 완전히 손을 뗀 순간) 호출된다.
	void OnMoveStopped(const FInputActionValue& Value);

	// 지금 이동 입력이 들어오고 있는지. OnMove/OnMoveStopped가 관리한다.
	bool bIsMoving = false;

	// [FirstPersonRender] 마지막으로 적용한 상태. rww.FirstPersonRendering 변경을 Tick에서 감지하는 데 쓴다.
	bool bFirstPersonRenderApplied = false;

	// [ScopeAfterADS] 스코프(PIP) 캡처는 ADS가 완료된 뒤에만 켠다. 손에 든 무기에 달린 SceneCapture2D를
	// ApplyFirstPersonRendering()이 무기 장착 때마다 다시 모아 두고, Tick에서 로컬 플레이어만 켜고 끈다.
	// 끌 때는 렌더 타깃을 검게 비워서 마지막 프레임이 렌즈에 남지 않게 한다. rww.ScopeAfterADS 0 이면 끈다(원래대로 항상 캡처).
	void UpdateScopeCapture();
	TArray<TWeakObjectPtr<class USceneCaptureComponent2D>> ScopeCaptures;
	bool bScopeCaptureOn = true;

	// MovementStatus가 리플리케이트되어 도착하면 호출된다. 본인은 이미 로컬 예측으로
	// 재생했으니 원격 클라이언트일 때만 ReceiveMovementChange()를 호출한다
	// (OnRep_IsReloading과 같은 패턴).
	UFUNCTION()
	void OnRep_MovementChange();

	virtual void Tick(float DeltaSeconds) override;

public:
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

protected:

	void OnFire(const FInputActionValue& Value);
	void OnStopFire(const FInputActionValue& Value);
	void OnReload(const FInputActionValue& Value);
	void OnADSStart(const FInputActionValue& Value);
	void OnADSStop(const FInputActionValue& Value);

	void OnItemSkillPrimary(const FInputActionValue& Value);
	void OnItemSkillSecondary(const FInputActionValue& Value);

	// 키를 뗐을 때(또는 입력이 중단됐을 때) ASC에 뗌을 알린다. 즉시 발동 스킬은 이 신호를 쓰지 않아 무시되고,
	// 홀드/차지 같은 스킬이 이 신호로 종료/발동을 판단한다.
	void OnItemSkillPrimaryReleased(const FInputActionValue& Value);
	void OnItemSkillSecondaryReleased(const FInputActionValue& Value);
	void OnInteract(const FInputActionValue& Value);

	UPROPERTY(EditDefaultsOnly, Category = "Input")
	TObjectPtr<UInputMappingContext> DefaultMappingContext;

	UPROPERTY(EditDefaultsOnly, Category = "Input")
	TObjectPtr<UInputAction> MoveAction;

	UPROPERTY(EditDefaultsOnly, Category = "Input")
	TObjectPtr<UInputAction> LookAction;

	UPROPERTY(EditDefaultsOnly, Category = "Input")
	TObjectPtr<UInputAction> JumpAction;

	UPROPERTY(EditDefaultsOnly, Category = "Input")
	TObjectPtr<UInputAction> SprintAction;

	UPROPERTY(EditDefaultsOnly, Category = "Input")
	TObjectPtr<UInputAction> FireAction;

	UPROPERTY(EditDefaultsOnly, Category = "Input")
	TObjectPtr<UInputAction> ReloadAction;

	UPROPERTY(EditDefaultsOnly, Category = "Input")
	TObjectPtr<UInputAction> ADSAction;

	UPROPERTY(EditDefaultsOnly, Category = "Input")
	TObjectPtr<UInputAction> ItemSkillPrimaryAction;

	UPROPERTY(EditDefaultsOnly, Category = "Input")
	TObjectPtr<UInputAction> ItemSkillSecondaryAction;

	// F키. 바라보는 아이템 줍기.
	UPROPERTY(EditDefaultsOnly, Category = "Input")
	TObjectPtr<UInputAction> InteractAction;
};
