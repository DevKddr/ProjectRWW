// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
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

	// 실제로 체력이 줄었을 때. SourceLocation이 내 위치와 같으면 방향 표시는 하지 않는다.
	void NotifyHealthDamaged(const FVector& SourceLocation);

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
	double LastMajorTime = -1000.0;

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

	bool bBurst = false;
	float BurstYaw = 0.0f;
	double NextBurstTime = 0.0;
};
