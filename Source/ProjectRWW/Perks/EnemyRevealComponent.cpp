// Copyright Epic Games, Inc. All Rights Reserved.

#include "EnemyRevealComponent.h"
#include "Camera/CameraComponent.h"
#include "Components/PrimitiveComponent.h"
#include "Materials/MaterialInterface.h"

UEnemyRevealComponent::UEnemyRevealComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = false;
	SetIsReplicatedByDefault(true); // RPC를 받으려면 복제되는 컴포넌트여야 한다.
}

void UEnemyRevealComponent::RevealTo(AActor* Viewer, AActor* Target, float Delay, float Duration)
{
	if (UEnemyRevealComponent* Reveal = Viewer ? Viewer->FindComponentByClass<UEnemyRevealComponent>() : nullptr)
	{
		Reveal->Client_Reveal(Target, Delay, Duration);
	}
}

void UEnemyRevealComponent::Client_Reveal_Implementation(AActor* Target, float Delay, float Duration)
{
	if (!Target)
	{
		return;
	}
	// 같은 대상의 이전 기록은 덮어쓴다.
	const double Start = GetWorld()->GetTimeSeconds() + Delay;
	Entries.RemoveAll([Target](const FRevealEntry& Entry) { return Entry.Target == Target; });
	Entries.Add({ Target, Start, Start + Duration });
	SetScreenEffect(true);
	SetComponentTickEnabled(true);
}

void UEnemyRevealComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	const double Now = GetWorld()->GetTimeSeconds();
	for (int32 Index = Entries.Num() - 1; Index >= 0; --Index)
	{
		AActor* Target = Entries[Index].Target.Get();
		if (Target && Now < Entries[Index].EndTime)
		{
			// 매 프레임 확인해서, 표시 중에 바꾼 무기까지 붉게 보인다.
			if (Now >= Entries[Index].StartTime)
			{
				SetHighlighted(*Target, true);
			}
			continue;
		}
		if (Target)
		{
			SetHighlighted(*Target, false);
		}
		Entries.RemoveAt(Index);
	}

	if (Entries.IsEmpty())
	{
		SetScreenEffect(false);
		SetComponentTickEnabled(false);
	}
}

void UEnemyRevealComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	// 표시 중에 내가 죽으면 상대 몸에 표시가 남으므로 여기서 지운다.
	for (const FRevealEntry& Entry : Entries)
	{
		if (AActor* Target = Entry.Target.Get())
		{
			SetHighlighted(*Target, false);
		}
	}
	Entries.Reset();
	Super::EndPlay(EndPlayReason);
}

void UEnemyRevealComponent::SetHighlighted(AActor& Target, bool bOn)
{
	// 몸과, 손에 붙은 무기 액터까지 함께 표시한다.
	TArray<AActor*> Actors;
	Target.GetAttachedActors(Actors, true, true);
	Actors.Add(&Target);

	for (AActor* Actor : Actors)
	{
		Actor->ForEachComponent<UPrimitiveComponent>(false, [bOn](UPrimitiveComponent* Primitive)
		{
			Primitive->SetCustomDepthStencilValue(1); // M_EnemyReveal이 찾는 번호
			Primitive->SetRenderCustomDepth(bOn);
		});
	}
}

void UEnemyRevealComponent::SetScreenEffect(bool bOn) const
{
	UCameraComponent* Camera = GetOwner()->FindComponentByClass<UCameraComponent>();
	if (!Camera || !RevealMaterial)
	{
		return;
	}
	// 표시하는 동안에만 화면 효과를 건다.
	if (bOn)
	{
		Camera->PostProcessSettings.AddBlendable(RevealMaterial.Get(), 1.0f);
	}
	else
	{
		Camera->PostProcessSettings.RemoveBlendable(RevealMaterial.Get());
	}
}
