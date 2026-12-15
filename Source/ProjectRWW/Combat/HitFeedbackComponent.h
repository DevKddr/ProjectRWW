// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "HitFeedbackTypes.h"
#include "HitFeedbackComponent.generated.h"

class UHitFeedbackCameraModifier;
class UHitFeedbackData;
class UHitFeedbackWidget;

// From에서 To로 가는 값 하나. 시간은 일시정지와 무관한 실시간(초)이다.
struct FHitFeedbackFade
{
	float From = 0.0f;
	float To = 0.0f;
	double Start = 0.0;
	float Duration = 0.0f;
	bool bEaseIn = false;

	float Value(double Now) const;
	// 목표가 같으면 진행 중인 전환을 다시 시작하지 않는다.
	void Go(float Target, float InDuration, bool bInEaseIn, double Now);
};

// 피격 화면 연출의 상태(쿨다운, UnderFire, 방향, 저체력)를 관리한다. PlayerController에 붙고
// 로컬 컨트롤러에서만 동작한다. 체력은 폰의 AttributeSet에서 읽고, 피해 방향은 서버가 RPC로 알려 준다.
UCLASS()
class PROJECTRWW_API UHitFeedbackComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UHitFeedbackComponent();

	// 스폰/리스폰 때 켜고, 사망 등으로 UI를 정리할 때 끈다. 끄면 상태도 모두 초기화된다.
	void StartFeedback();
	void StopFeedback();

	// 피해를 받았을 때. 방향 표시는 항상 켜고, 화면 연출은 Kind에 따라 체력 피격 / 쉴드 피격 / 쉴드 브레이크로 갈린다.
	// SourceLocation이 내 위치와 같으면 방향 표시는 하지 않는다.
	void NotifyHit(const FVector& SourceLocation, EHitFeedbackKind Kind);

	// 디버그용 연속 피격을 켜고 끈다.
	void ToggleDebugBurst();
	void StopDebugBurst();
	float GetDebugHitDamage() const;

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

protected:
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	// BP_MainPlayerController에서 지정한다.
	UPROPERTY(EditDefaultsOnly, Category = "HitFeedback")
	TObjectPtr<UHitFeedbackData> Data;

private:
	UPROPERTY()
	TObjectPtr<UHitFeedbackWidget> Widget;

	UPROPERTY()
	TObjectPtr<UHitFeedbackCameraModifier> CameraModifier;

	bool bActive = false;

	bool bUnderFire = false;
	double UnderFireEnd = 0.0;
	// 방향 표시는 보호막 피격에도 켜지므로 비네트의 UnderFire와 따로 센다.
	bool bIndicatorHeld = false;
	double IndicatorEnd = 0.0;
	// 플래시류 쿨다운(체력/쉴드 피격 공용). 브레이크는 쿨다운과 무관하게 재생하고 이 시각만 갱신한다.
	double LastMajorTime = -1000.0;
	double HpMajorStart = -1000.0;
	double ShieldMajorStart = -1000.0;
	double BreakStart = -1000.0;
	int32 BreakCount = 0;

	bool bShieldUnderFire = false;
	double ShieldUnderFireEnd = 0.0;
	// 브레이크로 꺼진 유지 반짝임은 쉴드 값이 0으로 복제될 때까지(최대 1초) 되살리지 않는다.
	bool bIdleSuppressed = false;
	double IdleSuppressStart = 0.0;

	bool bHasSource = false;
	FVector Source = FVector::ZeroVector;
	float RotationFrom = 0.0f;
	float DisplayYaw = 0.0f;
	double RotationStart = 0.0;

	bool bLowHealth = false;
	double HeartbeatStart = 0.0;

	FHitFeedbackFade HitFade;
	FHitFeedbackFade IndicatorFade;
	FHitFeedbackFade LowFade;
	FHitFeedbackFade LossFade;
	FHitFeedbackFade ShieldVignetteFade;
	FHitFeedbackFade IdleFade;

	bool bBurst = false;
	float BurstYaw = 0.0f;
	double NextBurstTime = 0.0;
};
