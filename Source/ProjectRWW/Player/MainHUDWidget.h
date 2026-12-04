// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "MainHUDWidget.generated.h"

struct FKillNotice;

UCLASS()
class PROJECTRWW_API UMainHUDWidget : public UUserWidget
{
	GENERATED_BODY()

protected:
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

public:
	// 이번 목숨의 연속 킬 수.
	UPROPERTY(BlueprintReadOnly, Category = "HUD")
	int32 KillStreak = 0;

	UPROPERTY(BlueprintReadOnly, Category = "HUD")
	float CurrentHP = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "HUD")
	float MaxHP = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "HUD")
	float CurrentMana = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "HUD")
	float MaxMana = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "HUD")
	int32 CurrentAmmo = 0;

	UPROPERTY(BlueprintReadOnly, Category = "HUD")
	int32 MagazineSize = 0;

	UPROPERTY(BlueprintReadOnly, Category = "HUD")
	bool bIsReloading = false;

	UPROPERTY(BlueprintReadOnly, Category = "HUD")
	float ReloadProgress = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "HUD")
	FName WeaponIndex;

	UPROPERTY(BlueprintReadOnly, Category = "HUD")
	float CurrentSpreadDegrees = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "HUD")
	float MaxSpreadDegrees = 0.0f;

	// 축별 산포각(도). X = 좌우, Y = 상하. 위의 단일 값은 이 둘 중 큰 쪽이다(기존 BP 호환용).
	UPROPERTY(BlueprintReadOnly, Category = "HUD")
	FVector2D CurrentSpreadDegreesXY = FVector2D::ZeroVector;

	UPROPERTY(BlueprintReadOnly, Category = "HUD")
	FVector2D MaxSpreadDegreesXY = FVector2D::ZeroVector;

	UPROPERTY(BlueprintReadOnly, Category = "HUD")
	bool bIsAiming = false;

	UPROPERTY(BlueprintReadOnly, Category = "HUD")
	bool bIsExtracting = false;

	UPROPERTY(BlueprintReadOnly, Category = "HUD")
	float ExtractionDuration = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "HUD")
	float ExtractionStartTimeSeconds = 0.0f;

	// [타격자] 내가 쏜 총알이 캐릭터에 맞았을 때(발사당 한 번). 크로스헤어 히트마커와 소리는 BP 구현부가 재생한다.
	// bHeadshot이면 헤드샷용 이미지/소리를 쓴다.
	UFUNCTION(BlueprintImplementableEvent, Category = "HUD")
	void ReceiveHitConfirmed(bool bHeadshot);

	// [피격자] 내가 맞았을 때(발사당 한 번). SourceLocation은 쏜 사람의 위치라 피격 방향 표시에 쓸 수 있고,
	// Damage는 이번 발사에서 맞은 피해 합계다. 피격 연출과 소리는 BP 구현부가 재생한다.
	UFUNCTION(BlueprintImplementableEvent, Category = "HUD")
	void ReceiveDamaged(FVector SourceLocation, float Damage, bool bHeadshot);

	// [타격자] 내가 죽인 상대가 사망했을 때(킬 확인). 킬 마커와 소리는 BP 구현부가 재생한다.
	// 같은 발사의 일반 히트마커(ReceiveHitConfirmed)보다 먼저 도착할 수 있으니, BP에서 킬 연출이 재생 중이면
	// 일반 히트마커가 덮어쓰지 않게 막아 둔다.
	UFUNCTION(BlueprintImplementableEvent, Category = "HUD")
	void ReceiveKillConfirmed();

	// 아이템 획득 팝업. HUD 블루프린트가 Construct에서 배치해 둔 팝업 위젯을 넣어 준다.
	UPROPERTY(BlueprintReadWrite, Category = "HUD")
	TObjectPtr<class UItemPopupWidget> ItemPopupWidget;

	void ShowItemPopup(FName ItemIndex);
	void ClearItemPopup();

	// 처치 팝업. HUD 블루프린트가 Construct에서 배치해 둔 팝업 위젯을 넣어 준다.
	UPROPERTY(BlueprintReadWrite, Category = "HUD")
	TObjectPtr<class UKillPopupWidget> KillPopupWidget;

	void ShowKillPopup(const FKillNotice& Notice);
	void ClearKillPopup();

	// [본인] 충전/시전 스킬 진행도 링. Show하면 DurationSeconds 동안 0→1로 차오르고 1에서 멈춰 있다가 Hide하면 사라진다.
	// 링을 보이고 숨기고 채우는 연출은 BP 구현부가 한다.
	void ShowSkillProgress(float DurationSeconds);
	void HideSkillProgress();

	UFUNCTION(BlueprintImplementableEvent, Category = "HUD")
	void ReceiveSkillProgressShown();

	UFUNCTION(BlueprintImplementableEvent, Category = "HUD")
	void ReceiveSkillProgressHidden();

	// 진행도가 켜져 있는 동안 매 프레임 호출된다. Ratio: 0~1.
	UFUNCTION(BlueprintImplementableEvent, Category = "HUD")
	void ReceiveSkillProgressChanged(float Ratio);

	// [본인] 돌진 화면 연출(흰 비네팅과 속도선). DurationSeconds는 돌진 시간이며, 그리는 일은 BP 구현부가 한다.
	UFUNCTION(BlueprintImplementableEvent, Category = "HUD")
	void ReceiveDashStarted(float DurationSeconds);

	// 스킬 사용이 거부됐을 때. 마나 부족이면 마나선, 퍽이면 퍽 칸을 강조한다. 아이템 칸은 핫바가 맡는다.
	UFUNCTION(BlueprintImplementableEvent, Category = "HUD")
	void ReceiveSkillFailed(bool bNotEnoughMana, bool bPerk);

private:
	bool bSkillProgressActive = false;
	float SkillProgressDuration = 0.0f;
	double SkillProgressStartTimeSeconds = 0.0;
};
