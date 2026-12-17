// Copyright Epic Games, Inc. All Rights Reserved.
#pragma once

#include "NativeGameplayTags.h"

namespace MainGameplayTags
{
	PROJECTRWW_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Damaged);
	PROJECTRWW_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Data_Damage);
	PROJECTRWW_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Data_HPRegen);
	// HealSystem의 즉시 회복량.
	PROJECTRWW_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Data_Heal);
	PROJECTRWW_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Data_ManaRegen);
	PROJECTRWW_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Data_HPRegenDelay);
	PROJECTRWW_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Data_ManaCost);
	PROJECTRWW_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Data_Shield_Amount);
	PROJECTRWW_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Data_Shield_Duration);
	PROJECTRWW_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Effect_Shield);
	PROJECTRWW_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Effect_ClearOnDeath);

	// 패시브 퍽이 거는 효과 전체의 분류 태그. 이 태그로 한 번에 떼고 다시 건다(PerkPassive::Reload).
	// 패시브 퍽 효과에만 붙인다 - 다른 효과에 붙이면 장착이 바뀔 때 같이 떨어진다. 사망 정리 태그와 다르다(죽어도 유지).
	PROJECTRWW_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Effect_Perk_Passive);
	// PP_2 최대체력 증가량. UGE_PerkSkill_PP_2가 SetByCaller로 받는 키.
	PROJECTRWW_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Data_MaxHealthBonus);
	// PP_3 최대마나 증가량. UGE_PerkSkill_PP_3가 SetByCaller로 받는 키.
	PROJECTRWW_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Data_MaxManaBonus);
	// PP_5 이동속도, 연사속도 배율. UGE_PerkSkill_PP_5가 SetByCaller로 받는 키.
	PROJECTRWW_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Data_MoveSpeedMultiplier);
	PROJECTRWW_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Data_FireRateMultiplier);
	// 시간제 회복(HealSystem::HealOverTime)이 지속시간을 받는 키. 틱당 회복량은 Data_Heal로 받는다.
	PROJECTRWW_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Data_Heal_Duration);
	// PP_6 버프 지속시간. UGE_PerkSkill_PP_6가 SetByCaller로 받는 키.
	PROJECTRWW_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Data_PerkBuffDuration);
	// PP_6가 거는 회복과 버프 효과의 분류 태그. 연속 처치 때 이 태그로 남은 효과를 찾아 지우고 다시 건다.
	PROJECTRWW_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Effect_Perk_PP_6);

	// UGE_Cooldown(범용)이 SetByCaller로 지속시간을 받는 키 - 모든 스킬의 쿨다운이 공유한다.
	// 실제로 "어떤 스킬의 쿨다운인지"는 이 값이 아니라 DynamicGrantedTags로 붙는
	// Cooldown.ItemSkill.* 태그(각 스킬 파일 안에 로컬 정의됨)가 구분한다.
	PROJECTRWW_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Data_Cooldown_Duration);

	// 아이템 스킬(Primary/Secondary) 발동을 모든 클라이언트에 알리는 코스메틱 전용 큐.
	// UMainGameplayAbility::TryCommitSkillActivation() 참고.
	PROJECTRWW_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(GameplayCue_ItemSkill_Primary);
	PROJECTRWW_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(GameplayCue_ItemSkill_Secondary);

	// 홀드형 스킬(누르고 있는 동안 이어지는 스킬)의 연출 큐. Add/Remove로 시작/종료를 알린다.
	// UMainHoldGameplayAbility와 AGCN_ItemSkillHold 참고.
	PROJECTRWW_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(GameplayCue_ItemSkill_Hold_Primary);
	PROJECTRWW_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(GameplayCue_ItemSkill_Hold_Secondary);

	// 퍽 슬롯별 쿨다운 태그. UPerkLoadoutComponent::GetCooldownTag가 슬롯에 맞춰 고른다.
	PROJECTRWW_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Cooldown_Perk_Active_1);
	PROJECTRWW_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Cooldown_Perk_Passive_1);
	PROJECTRWW_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Cooldown_Perk_Passive_2);

	// 퍽 슬롯별 "활성화 중" 태그.
	PROJECTRWW_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_PerkActive_Active_1);
	PROJECTRWW_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_PerkActive_Passive_1);
	PROJECTRWW_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_PerkActive_Passive_2);

	// 퍽 사용 키의 입력 태그. 입력 액션과 어빌리티를 이 태그로 잇는다.
	PROJECTRWW_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(InputTag_Perk_Active_1);

	// PA_1 대시를 다른 플레이어에게 보여 주는 연출 큐.
	PROJECTRWW_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(GameplayCue_Perk_PA_1);
	// PA_2 수직 점프를 다른 플레이어에게 보여 주는 연출 큐.
	PROJECTRWW_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(GameplayCue_Perk_PA_2);
	// PA_3 탐지 파장 연출 큐.
	PROJECTRWW_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(GameplayCue_Perk_PA_3);
	// PA_3 파장이 적에게 닿을 때마다 시전자에게 나는 소리 큐.
	PROJECTRWW_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(GameplayCue_Perk_PA_3_Ping);
	// PA_4 보호막 시전 소리 큐.
	PROJECTRWW_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(GameplayCue_Perk_PA_4);
	// PA_5 회복 시전 큐.
	PROJECTRWW_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(GameplayCue_Perk_PA_5);
	// PP_1이 피해를 막았을 때 연출 큐.
	PROJECTRWW_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(GameplayCue_Perk_PP_1);
	// PP_4 처치 보상(영구 보호막) 연출 큐.
	PROJECTRWW_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(GameplayCue_Perk_PP_4);
	// PP_6 처치 보상(회복과 버프) 연출 큐.
	PROJECTRWW_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(GameplayCue_Perk_PP_6);
}
