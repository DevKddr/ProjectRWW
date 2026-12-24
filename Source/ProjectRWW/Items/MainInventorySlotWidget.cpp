// Copyright Epic Games, Inc. All Rights Reserved.

#include "MainInventorySlotWidget.h"
#include "MainSlotContainerComponent.h"
#include "MainSlotDragDropOperation.h"
#include "ItemDataManager.h"
#include "RarityStyle.h"
#include "Engine/Texture2D.h"
#include "Components/Image.h"

void UMainInventorySlotWidget::SetSlotData(int32 InSlotIndex, const FInventorySlot& SlotData)
{
	SlotIndex = InSlotIndex;
	CachedSlotData = SlotData;
	SetRenderOpacity(1.0f);

	UTexture2D* Icon = nullptr;
	FName RarityId;
	if (!SlotData.IsEmpty())
	{
		UItemDataManager* ItemDataManager = GetGameInstance() ? GetGameInstance()->GetSubsystem<UItemDataManager>() : nullptr;
		FItemData ItemData;
		if (ItemDataManager && ItemDataManager->GetItemData(SlotData.ItemIndex, ItemData))
		{
			Icon = Cast<UTexture2D>(ItemData.IconPath.TryLoad());
			RarityId = ItemData.RarityId;
		}
	}

	if (IconImage)
	{
		IconImage->SetBrushFromTexture(Icon);
		IconImage->SetVisibility(Icon ? ESlateVisibility::Visible : ESlateVisibility::Hidden);
	}

	ReceiveItemChanged(!SlotData.IsEmpty(), RarityStyle::GetColor(RarityId));
}

FReply UMainInventorySlotWidget::NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	if (InMouseEvent.GetEffectingButton() != EKeys::LeftMouseButton)
	{
		return FReply::Unhandled();
	}

	bPressed = true;

	if (!CachedSlotData.IsEmpty())
	{
		return FReply::Handled().DetectDrag(TakeWidget(), EKeys::LeftMouseButton);
	}

	// 빈 슬롯이어도 클릭 자체는 UI가 소비해야 한다 - 안 그러면 이 마우스 입력이 뒤쪽
	// 게임 화면까지 새어나가서 카메라가 돌아가는 문제가 생긴다.
	return FReply::Handled();
}

FReply UMainInventorySlotWidget::NativeOnMouseButtonUp(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	if (InMouseEvent.GetEffectingButton() != EKeys::LeftMouseButton)
	{
		return FReply::Unhandled();
	}

	if (bPressed)
	{
		bPressed = false;
		OnClicked.Broadcast(SlotIndex);
	}
	return FReply::Handled();
}

void UMainInventorySlotWidget::NativeOnDragDetected(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent, UDragDropOperation*& OutOperation)
{
	bPressed = false;

	UMainSlotDragDropOperation* DragOp = NewObject<UMainSlotDragDropOperation>(this);
	DragOp->SourceComponent = OwningComponent;
	DragOp->SourceSlotIndex = SlotIndex;
	DragOp->Payload = this;  // 놓은 뒤 원본 칸의 반투명을 되돌릴 때 쓴다

	// 커서를 따라다닐 비주얼 - 자기 자신과 같은 클래스로 하나 더 만들어서 같은 데이터를 보여준다.
	if (UMainInventorySlotWidget* Visual = CreateWidget<UMainInventorySlotWidget>(GetOwningPlayer(), GetClass()))
	{
		// bIsDragPreview는 TakeWidget()보다 먼저 세팅해야 한다 - Event Construct 그래프가
		// 이 값을 읽어서 테두리를 숨길지 결정하기 때문에, Construct가 실행되는 시점엔
		// 이미 최종 값이 들어가 있어야 한다.
		Visual->bIsDragPreview = true;

		// TakeWidget()을 먼저 호출해야 Event Construct(IconImage 연결)가 실행된다.
		// CreateWidget 직후에는 아직 Slate 위젯이 안 만들어져서 Construct가 지연되고,
		// 그 상태에서 SetSlotData를 부르면 IconImage가 아직 null이라 아이콘 설정이 무시된다.
		Visual->TakeWidget();
		Visual->SetSlotData(SlotIndex, CachedSlotData);
		DragOp->DefaultDragVisual = Visual;
		DragOp->Pivot = EDragPivot::CenterCenter;  // 잡은 위치와 상관없이 아이콘 중앙이 커서를 따라온다
	}

	// 원본 슬롯은 드래그 중임을 알 수 있게 반투명 처리.
	SetRenderOpacity(DragOpacity);

	OutOperation = DragOp;
}

bool UMainInventorySlotWidget::NativeOnDrop(const FGeometry& InGeometry, const FDragDropEvent& InDragDropEvent, UDragDropOperation* InOperation)
{
	const UMainSlotDragDropOperation* SlotOp = Cast<UMainSlotDragDropOperation>(InOperation);
	UMainSlotContainerComponent* Source = SlotOp ? SlotOp->SourceComponent.Get() : nullptr;
	UMainSlotContainerComponent* Dest = OwningComponent.Get();

	if (!Source || !Dest)
	{
		return false;
	}

	if (Source == Dest)
	{
		Dest->Server_MoveSlot(SlotOp->SourceSlotIndex, SlotIndex);
	}
	else
	{
		Source->Server_MoveSlot(SlotOp->SourceSlotIndex, SlotIndex, Dest);
	}

	// 제자리에 놓거나 같은 아이템끼리 바꾸면 칸 데이터가 그대로라 새로 그려지지 않으므로 직접 되돌린다.
	if (UUserWidget* SourceWidget = Cast<UUserWidget>(SlotOp->Payload))
	{
		SourceWidget->SetRenderOpacity(1.0f);
	}

	// 끌어다 놓은 칸에는 엔진이 마우스 올라감 알림을 다시 보내지 않으므로 직접 켠다.
	SetHovered(true);

	return true;
}

void UMainInventorySlotWidget::NativeOnDragCancelled(const FDragDropEvent& InDragDropEvent, UDragDropOperation* InOperation)
{
	SetRenderOpacity(1.0f);
}

void UMainInventorySlotWidget::NativeConstruct()
{
	Super::NativeConstruct();

	// 화면에서 빠질 때는 벗어남 알림이 오지 않았을 수 있어, 다시 붙을 때 강조를 끈다.
	ReceiveHoverChanged(false);
	bPressed = false;
}

void UMainInventorySlotWidget::NativeOnMouseEnter(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	Super::NativeOnMouseEnter(InGeometry, InMouseEvent);
	SetHovered(true);
}

void UMainInventorySlotWidget::NativeOnMouseLeave(const FPointerEvent& InMouseEvent)
{
	Super::NativeOnMouseLeave(InMouseEvent);
	bPressed = false;
	SetHovered(false);
}

void UMainInventorySlotWidget::SetHovered(bool bHovered)
{
	ReceiveHoverChanged(bHovered);
	OnHoverChanged.Broadcast(SlotIndex, bHovered);
}
