// Copyright Epic Games, Inc. All Rights Reserved.

#include "HitFeedbackComponent.h"
#include "HitFeedbackCameraModifier.h"
#include "HitFeedbackData.h"
#include "HitFeedbackWidget.h"
#include "Camera/PlayerCameraManager.h"
#include "GAS/MainAttributeSet.h"
#include "Player/MainCharacter.h"
#include "Player/MainPlayerController.h"

namespace
{
	constexpr float FadeInDuration = 0.06f;
	constexpr float LowFadeDuration = 0.4f;
	constexpr float LossFadeDuration = 0.4f;
	constexpr float RotationDuration = 0.16f;
	// HUD(ZOrder 0)보다 아래.
	constexpr int32 WidgetZOrder = -1;
	constexpr float IdleFadeDuration = 0.4f;
	// 브레이크 칸·스파크가 모두 끝나는 시간(칸 지연 140ms + 560ms).
	constexpr double BreakCellsDuration = 0.75;
	constexpr double BreakLabelDuration = 1.5;

	float EaseOut(float T) { return 1.0f - FMath::Square(1.0f - T); }
	float EaseIn(float T) { return T * T; }

	// 시작 후 Elapsed가 지난 한 번짜리 연출의 남은 정도(1 -> 0).
	float OneShot(double Elapsed, float Duration)
	{
		return Elapsed < Duration ? 1.0f - EaseOut(static_cast<float>(Elapsed / Duration)) : 0.0f;
	}

	// 키프레임 사이를 구간마다 ease-out으로 잇는다(시안의 CSS 키프레임 + ease-out). 끝나면 마지막 값.
	float Keyframes(double Elapsed, float Duration, const FVector2f* Keys, int32 Count, bool bEaseOutPerSegment = true)
	{
		const float U = static_cast<float>(Elapsed / Duration);
		if (U < 0.0f)
		{
			return Keys[0].Y;
		}
		for (int32 Index = 1; Index < Count; ++Index)
		{
			if (U <= Keys[Index].X)
			{
				const float T = (U - Keys[Index - 1].X) / (Keys[Index].X - Keys[Index - 1].X);
				return FMath::Lerp(Keys[Index - 1].Y, Keys[Index].Y, bEaseOutPerSegment ? EaseOut(T) : T);
			}
		}
		return Keys[Count - 1].Y;
	}

	// 1주기 안의 심장 박동 세기.
	float Heartbeat(float Phase)
	{
		static const FVector2f Keys[] = { {0.0f, 0.55f}, {0.08f, 1.0f}, {0.18f, 0.62f}, {0.28f, 0.92f}, {0.45f, 0.55f}, {1.0f, 0.55f} };
		for (int32 Index = 1; Index < UE_ARRAY_COUNT(Keys); ++Index)
		{
			if (Phase <= Keys[Index].X)
			{
				const float T = (Phase - Keys[Index - 1].X) / (Keys[Index].X - Keys[Index - 1].X);
				return FMath::Lerp(Keys[Index - 1].Y, Keys[Index].Y, FMath::SmoothStep(0.0f, 1.0f, T));
			}
		}
		return Keys[0].Y;
	}
}

float FHitFeedbackFade::Value(double Now) const
{
	if (Duration <= 0.0f)
	{
		return To;
	}
	const float T = FMath::Clamp(static_cast<float>((Now - Start) / Duration), 0.0f, 1.0f);
	return FMath::Lerp(From, To, bEaseIn ? EaseIn(T) : EaseOut(T));
}

void FHitFeedbackFade::Go(float Target, float InDuration, bool bInEaseIn, double Now)
{
	if (Target == To)
	{
		return;
	}
	From = Value(Now);
	To = Target;
	Start = Now;
	Duration = InDuration;
	bEaseIn = bInEaseIn;
}

UHitFeedbackComponent::UHitFeedbackComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = false;
	PrimaryComponentTick.bTickEvenWhenPaused = true;
}

void UHitFeedbackComponent::StartFeedback()
{
	AMainPlayerController* PC = Cast<AMainPlayerController>(GetOwner());
	if (!PC || !PC->IsLocalController() || !Data)
	{
		return;
	}

	StopFeedback();

	if (!Widget)
	{
		Widget = CreateWidget<UHitFeedbackWidget>(PC, UHitFeedbackWidget::StaticClass());
		Widget->Setup(*Data);
	}
	Widget->Apply(FHitFeedbackVisuals());
	Widget->AddToViewport(WidgetZOrder);

	if (!CameraModifier && PC->PlayerCameraManager)
	{
		CameraModifier = Cast<UHitFeedbackCameraModifier>(
			PC->PlayerCameraManager->AddNewCameraModifier(UHitFeedbackCameraModifier::StaticClass()));
	}

	bActive = true;
	SetComponentTickEnabled(true);
}

void UHitFeedbackComponent::StopFeedback()
{
	bActive = false;
	SetComponentTickEnabled(false);

	bUnderFire = false;
	bIndicatorHeld = false;
	bShieldUnderFire = false;
	bIdleSuppressed = false;
	HpMajorStart = -1000.0;
	ShieldMajorStart = -1000.0;
	BreakStart = -1000.0;
	bHasSource = false;
	bLowHealth = false;
	bBurst = false;
	LastMajorTime = -1000.0;
	HitFade = FHitFeedbackFade();
	IndicatorFade = FHitFeedbackFade();
	LowFade = FHitFeedbackFade();
	LossFade = FHitFeedbackFade();
	ShieldVignetteFade = FHitFeedbackFade();
	IdleFade = FHitFeedbackFade();

	if (Widget)
	{
		Widget->RemoveFromParent();
	}
	if (CameraModifier)
	{
		CameraModifier->Desaturation = 0.0f;
		CameraModifier->ContrastBoost = 0.0f;
	}
}

void UHitFeedbackComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	StopFeedback();
	Super::EndPlay(EndPlayReason);
}

void UHitFeedbackComponent::NotifyHit(const FVector& SourceLocation, EHitFeedbackKind Kind)
{
	const AMainPlayerController* PC = Cast<AMainPlayerController>(GetOwner());
	const APawn* Pawn = PC ? PC->GetPawn() : nullptr;
	if (!bActive || !Pawn)
	{
		return;
	}

	const double Now = FPlatformTime::Seconds();

	const bool bCooldownPassed = Now - LastMajorTime >= Data->MajorCooldown;
	switch (Kind)
	{
	case EHitFeedbackKind::Health:
		if (bCooldownPassed)
		{
			LastMajorTime = Now;
			HpMajorStart = Now;
		}
		bUnderFire = true;
		UnderFireEnd = Now + Data->UnderFireHold;
		HitFade.Go(1.0f, FadeInDuration, false, Now);
		break;

	case EHitFeedbackKind::ShieldHit:
		if (bCooldownPassed)
		{
			LastMajorTime = Now;
			ShieldMajorStart = Now;
		}
		bShieldUnderFire = true;
		ShieldUnderFireEnd = Now + Data->UnderFireHold;
		ShieldVignetteFade.Go(1.0f, FadeInDuration, false, Now);
		break;

	case EHitFeedbackKind::ShieldBreak:
		// 쿨다운과 무관하게 항상 재생한다. 넘친 피해가 있어도 체력 연출은 다음 큰 피격부터다.
		LastMajorTime = Now;
		BreakStart = Now;
		++BreakCount;
		bShieldUnderFire = false;
		ShieldVignetteFade = FHitFeedbackFade(); // 즉시 끈다. 같은 그라데이션을 칸들이 이어받는다.
		bIdleSuppressed = true;
		IdleSuppressStart = Now;
		IdleFade.Go(0.0f, IdleFadeDuration, false, Now);
		break;
	}

	const FVector ToSource = SourceLocation - Pawn->GetActorLocation();
	if (Data->bShowIndicator && ToSource.SizeSquared2D() > 1.0)
	{
		// 표시가 꺼져 있었으면 바로 그 방향에서 켜고, 켜져 있었으면 지금 각도에서 돌아간다.
		const bool bWasVisible = IndicatorFade.Value(Now) > 0.0f;
		RotationFrom = bWasVisible ? DisplayYaw : static_cast<float>(ToSource.Rotation().Yaw);
		DisplayYaw = RotationFrom;
		RotationStart = Now;
		Source = SourceLocation;
		bHasSource = true;
		bIndicatorHeld = true;
		IndicatorEnd = Now + Data->UnderFireHold;
		IndicatorFade.Go(1.0f, FadeInDuration, false, Now);
	}
}

float UHitFeedbackComponent::GetDebugHitDamage() const
{
	return Data ? Data->DebugHitDamage : 0.0f;
}

void UHitFeedbackComponent::ToggleDebugBurst()
{
	bBurst = bActive && !bBurst;
	BurstYaw = FMath::FRandRange(-180.0f, 180.0f);
	NextBurstTime = FPlatformTime::Seconds();
}

void UHitFeedbackComponent::StopDebugBurst()
{
	bBurst = false;
}

void UHitFeedbackComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	AMainPlayerController* PC = Cast<AMainPlayerController>(GetOwner());
	if (!PC || !Widget)
	{
		return;
	}

	const double Now = FPlatformTime::Seconds();

	if (bBurst && Now >= NextBurstTime)
	{
		NextBurstTime = Now + Data->DebugBurstInterval;
		PC->Server_DebugHit(Data->DebugBurstDamage, BurstYaw + FMath::FRandRange(-8.0f, 8.0f));
	}

	const AMainCharacter* Character = Cast<AMainCharacter>(PC->GetPawn());
	const UMainAttributeSet* Attributes = Character ? Character->GetMainAttributeSet() : nullptr;
	// 리스폰 직후 체력이 아직 복제되지 않았을 때(0)는 아무것도 켜지 않는다.
	const float Health = Attributes && Attributes->GetMaxHealth() > 0.0f ? Attributes->GetHealth() : 0.0f;
	const bool bAlive = Health > 0.0f;

	const bool bNowLow = bAlive && Health <= Data->LowHealthThreshold;
	if (bNowLow && !bLowHealth)
	{
		HeartbeatStart = Now;
	}
	bLowHealth = bNowLow;
	LowFade.Go(bLowHealth ? 1.0f : 0.0f, LowFadeDuration, false, Now);

	const float Loss = bAlive && Data->DesaturationStart > 0.0f
		? FMath::Clamp((Data->DesaturationStart - Health) / Data->DesaturationStart, 0.0f, 1.0f) : 0.0f;
	LossFade.Go(Loss, LossFadeDuration, false, Now);
	if (CameraModifier)
	{
		const float Shown = LossFade.Value(Now);
		CameraModifier->Desaturation = Shown * Data->MaxDesaturation;
		CameraModifier->ContrastBoost = Shown * Data->MaxContrastBoost;
	}

	if (bUnderFire && Now >= UnderFireEnd)
	{
		bUnderFire = false;
		HitFade.Go(0.0f, Data->VignetteFadeOut, true, Now);
	}
	if (bShieldUnderFire && Now >= ShieldUnderFireEnd)
	{
		bShieldUnderFire = false;
		ShieldVignetteFade.Go(0.0f, Data->ShieldVignetteFadeOut, true, Now);
	}

	const float Shield = Attributes && bAlive ? Attributes->GetShield() : 0.0f;
	const float MaxShield = Attributes ? Attributes->GetMaxShield() : 0.0f;
	if (bIdleSuppressed && (Shield <= 0.0f || Now - IdleSuppressStart > 1.0))
	{
		bIdleSuppressed = false;
	}
	const float IdleTarget = !bIdleSuppressed && Shield > 0.0f && MaxShield > 0.0f
		? Data->IdleMinBrightness + (1.0f - Data->IdleMinBrightness) * FMath::Clamp(Shield / MaxShield, 0.0f, 1.0f) : 0.0f;
	IdleFade.Go(IdleTarget, IdleFadeDuration, false, Now);

	if (bIndicatorHeld && Now >= IndicatorEnd)
	{
		bIndicatorHeld = false;
		IndicatorFade.Go(0.0f, Data->IndicatorFadeOut, true, Now);
	}

	FHitFeedbackVisuals Visuals;
	Visuals.HitAlpha = HitFade.Value(Now);

	const double SinceMajor = Now - HpMajorStart;
	Visuals.FlashAlpha = OneShot(SinceMajor, Data->FlashDuration);
	Visuals.FringeAlpha = OneShot(SinceMajor, Data->FringeDuration);
	if (SinceMajor < Data->SweepDuration)
	{
		Visuals.SweepProgress = static_cast<float>(SinceMajor / Data->SweepDuration);
		Visuals.SweepAlpha = 0.9f * (1.0f - Visuals.SweepProgress);
	}

	if (bHasSource && Character)
	{
		// 방향은 월드 기준으로 보간하고 카메라 Yaw는 그대로 빼서, 시점을 돌리면 지연 없이 따라 돈다.
		const float TargetYaw = static_cast<float>((Source - Character->GetActorLocation()).Rotation().Yaw);
		const float T = FMath::Clamp(static_cast<float>((Now - RotationStart) / RotationDuration), 0.0f, 1.0f);
		DisplayYaw = RotationFrom + FMath::FindDeltaAngleDegrees(RotationFrom, TargetYaw) * EaseOut(T);
		Visuals.IndicatorAngle = FMath::FindDeltaAngleDegrees(static_cast<float>(PC->GetControlRotation().Yaw), DisplayYaw);
		Visuals.IndicatorAlpha = IndicatorFade.Value(Now);
	}

	const float Low = LowFade.Value(Now);
	if (Low > 0.0f)
	{
		const float Phase = static_cast<float>(FMath::Fmod(Now - HeartbeatStart, static_cast<double>(Data->HeartbeatPeriod)) / Data->HeartbeatPeriod);
		Visuals.LowAlpha = Low * Heartbeat(Phase);
	}

	Visuals.ShieldVignette = ShieldVignetteFade.Value(Now);
	Visuals.ShieldIdle = IdleFade.Value(Now);

	const double SinceShield = Now - ShieldMajorStart;
	Visuals.ShieldFlash = OneShot(SinceShield, Data->ShieldFlashDuration);
	Visuals.ShieldEdge = 0.9f * OneShot(SinceShield, Data->ShieldEdgeDuration);
	if (SinceShield < Data->ShieldGridDuration)
	{
		static const FVector2f GridKeys[] = { {0.0f, 0.0f}, {0.1f, 0.8f}, {0.45f, 0.6f}, {1.0f, 0.0f} };
		Visuals.ShieldGrid = Keyframes(SinceShield, Data->ShieldGridDuration, GridKeys, UE_ARRAY_COUNT(GridKeys));
	}

	const double SinceBreak = Now - BreakStart;
	if (SinceBreak >= 0.0 && SinceBreak < BreakLabelDuration)
	{
		static const FVector2f FlashKeys[] = { {0.0f, 1.0f}, {0.25f, 0.85f}, {1.0f, 0.0f} };
		static const FVector2f DarkKeys[] = { {0.0f, 0.0f}, {0.12f, 1.0f}, {1.0f, 0.0f} };
		static const FVector2f LabelKeys[] = { {0.0f, 0.0f}, {0.04f, 1.0f}, {0.08f, 0.3f}, {0.12f, 1.0f}, {0.7f, 1.0f}, {1.0f, 0.0f} };
		Visuals.BreakFlash = SinceBreak < 0.34 ? Keyframes(SinceBreak, 0.34f, FlashKeys, UE_ARRAY_COUNT(FlashKeys)) : 0.0f;
		Visuals.BreakDark = SinceBreak < 0.65 ? Keyframes(SinceBreak, 0.65f, DarkKeys, UE_ARRAY_COUNT(DarkKeys)) : 0.0f;
		Visuals.BreakFringe = OneShot(SinceBreak, 0.32f);
		Visuals.BreakLabel = Data->bShowBreakLabel
			? Keyframes(SinceBreak, static_cast<float>(BreakLabelDuration), LabelKeys, UE_ARRAY_COUNT(LabelKeys), false) : 0.0f;
		Visuals.BreakTime = SinceBreak < BreakCellsDuration ? static_cast<float>(SinceBreak) : -1.0f;
		Visuals.BreakSeed = static_cast<float>(BreakCount % 1000);
	}
	// 칸의 반짝임 위상용 시간. 주기(1.8~4.4초)가 어긋나지 않도록 큰 값으로 감는다.
	Visuals.IdleTime = static_cast<float>(FMath::Fmod(Now, 10000.0));

	// 머티리얼의 float 정밀도를 위해 스캔라인 흐름 주기(3px / 12px/s)의 배수로 감는다.
	Visuals.ScanTime = static_cast<float>(FMath::Fmod(Now, 100.0));

	Widget->Apply(Visuals);
}
