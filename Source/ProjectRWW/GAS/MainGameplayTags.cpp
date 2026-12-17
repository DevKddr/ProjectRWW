// Copyright Epic Games, Inc. All Rights Reserved.
#include "MainGameplayTags.h"

namespace MainGameplayTags
{
	// State.Damaged - 피격 후 HPRegenDelay초 동안 붙어있는 태그. 회복 GameplayEffect가
	// 이 태그를 IgnoreTags로 걸어서, 붙어있는 동안 회복이 자동으로 멈춘다.
	UE_DEFINE_GAMEPLAY_TAG(State_Damaged, "State.Damaged");

	// 아래 Data.* 태그들은 전부 GameplayEffect의 SetByCaller 매그니튜드 키로만 쓰인다 -
	// JSON에서 읽은 값(HPRegen 등)을 GameplayEffect 애셋에 하드코딩하지 않고 런타임에
	// 주입하기 위한 용도.
	UE_DEFINE_GAMEPLAY_TAG(Data_Damage, "Data.Damage");
	UE_DEFINE_GAMEPLAY_TAG(Data_HPRegen, "Data.HPRegen");
	UE_DEFINE_GAMEPLAY_TAG(Data_Heal, "Data.Heal");
	UE_DEFINE_GAMEPLAY_TAG(Data_ManaRegen, "Data.ManaRegen");
	UE_DEFINE_GAMEPLAY_TAG(Data_HPRegenDelay, "Data.HPRegenDelay");
	UE_DEFINE_GAMEPLAY_TAG(Data_ManaCost, "Data.ManaCost");
	UE_DEFINE_GAMEPLAY_TAG(Data_Shield_Amount, "Data.Shield.Amount");
	UE_DEFINE_GAMEPLAY_TAG(Data_Shield_Duration, "Data.Shield.Duration");
	UE_DEFINE_GAMEPLAY_TAG(Effect_Shield, "Effect.Shield");

	// 이 태그가 붙은 GameplayEffect는 소유자가 사망하는 순간 전부 강제 제거된다
	// (UMainAttributeSet::PostGameplayEffectExecute 참고). "이 효과가 뭘 하는지"를
	// 설명하는 태그가 아니라, "사망 시 정리 대상 그룹"에 속한다는 걸 표시하는 분류용
	// 태그다 - 실제 효과를 설명하는 다른 태그와 같이 부여해서 쓴다.
	UE_DEFINE_GAMEPLAY_TAG(Effect_ClearOnDeath, "Effect.ClearOnDeath");

	// 패시브 퍽 효과를 한 번에 찾아 떼기 위한 분류 태그(PerkPassive::Reload 참고). 사망 정리 대상이 아니다.
	UE_DEFINE_GAMEPLAY_TAG(Effect_Perk_Passive, "Effect.Perk.Passive");
	// PP_2의 SetByCaller 키 - perks.json의 MaxHealthBonus 값을 효과에 실어 보낸다.
	UE_DEFINE_GAMEPLAY_TAG(Data_MaxHealthBonus, "Data.MaxHealthBonus");
	// PP_3의 SetByCaller 키 - perks.json의 MaxManaBonus 값을 효과에 실어 보낸다.
	UE_DEFINE_GAMEPLAY_TAG(Data_MaxManaBonus, "Data.MaxManaBonus");
	// PP_5의 SetByCaller 키 - perks.json의 MoveSpeedMultiplier, FireRateMultiplier 값을 효과에 실어 보낸다.
	UE_DEFINE_GAMEPLAY_TAG(Data_MoveSpeedMultiplier, "Data.MoveSpeedMultiplier");
	UE_DEFINE_GAMEPLAY_TAG(Data_FireRateMultiplier, "Data.FireRateMultiplier");
	UE_DEFINE_GAMEPLAY_TAG(Data_Heal_Duration, "Data.Heal.Duration");
	UE_DEFINE_GAMEPLAY_TAG(Data_PerkBuffDuration, "Data.Perk.BuffDuration");
	UE_DEFINE_GAMEPLAY_TAG(Effect_Perk_PP_6, "Effect.Perk.PP_6");

	// UGE_Cooldown(범용)이 SetByCaller로 지속시간을 받는 키 - 모든 스킬의 쿨다운이 공유한다.
	// 실제로 "어떤 스킬의 쿨다운인지"는 이 값이 아니라 DynamicGrantedTags로 붙는
	// Cooldown.ItemSkill.* 태그(각 스킬 파일 안에 로컬 정의됨)가 구분한다. 아이템 스킬
	// 쿨다운은 리스폰해도 유지되도록 의도했으므로 Effect_ClearOnDeath는 안 붙인다.
	UE_DEFINE_GAMEPLAY_TAG(Data_Cooldown_Duration, "Data.Cooldown.Duration");

	// 아이템 스킬(Primary/Secondary) 발동 시 실행되는 코스메틱 전용 큐 - 몽타주 재생/VFX는
	// GameplayCueNotify_Static(BP)에서 처리한다. 모든 아이템이 이 태그 2개를 공유하고,
	// Notify 쪽에서 Instigator로부터 지금 장착된 아이템을 직접 조회한다
	// - 아이템마다 새 태그/클래스를 안 만들어도 됨.
	UE_DEFINE_GAMEPLAY_TAG(GameplayCue_ItemSkill_Primary, "GameplayCue.ItemSkill.Primary");
	UE_DEFINE_GAMEPLAY_TAG(GameplayCue_ItemSkill_Secondary, "GameplayCue.ItemSkill.Secondary");

	// 홀드형 스킬 연출 큐 - 시작은 AddGameplayCue, 종료는 RemoveGameplayCue로 알린다. 즉시형(위 두 태그)은
	// ExecuteGameplayCue로 한 번 터뜨리지만 홀드는 길이가 정해져 있지 않아서 Add/Remove(상태형)를 쓴다.
	UE_DEFINE_GAMEPLAY_TAG(GameplayCue_ItemSkill_Hold_Primary, "GameplayCue.ItemSkill.Hold.Primary");
	UE_DEFINE_GAMEPLAY_TAG(GameplayCue_ItemSkill_Hold_Secondary, "GameplayCue.ItemSkill.Hold.Secondary");

	UE_DEFINE_GAMEPLAY_TAG(Cooldown_Perk_Active_1, "Cooldown.Perk.Active_1");
	UE_DEFINE_GAMEPLAY_TAG(Cooldown_Perk_Passive_1, "Cooldown.Perk.Passive_1");
	UE_DEFINE_GAMEPLAY_TAG(Cooldown_Perk_Passive_2, "Cooldown.Perk.Passive_2");

	UE_DEFINE_GAMEPLAY_TAG(State_PerkActive_Active_1, "State.PerkActive.Active_1");
	UE_DEFINE_GAMEPLAY_TAG(State_PerkActive_Passive_1, "State.PerkActive.Passive_1");
	UE_DEFINE_GAMEPLAY_TAG(State_PerkActive_Passive_2, "State.PerkActive.Passive_2");

	UE_DEFINE_GAMEPLAY_TAG(InputTag_Perk_Active_1, "InputTag.Perk.Active_1");

	UE_DEFINE_GAMEPLAY_TAG(GameplayCue_Perk_PA_1, "GameplayCue.Perk.PA_1");
	UE_DEFINE_GAMEPLAY_TAG(GameplayCue_Perk_PA_2, "GameplayCue.Perk.PA_2");
	UE_DEFINE_GAMEPLAY_TAG(GameplayCue_Perk_PA_3, "GameplayCue.Perk.PA_3");
	UE_DEFINE_GAMEPLAY_TAG(GameplayCue_Perk_PA_3_Ping, "GameplayCue.Perk.PA_3_Ping");
	UE_DEFINE_GAMEPLAY_TAG(GameplayCue_Perk_PA_4, "GameplayCue.Perk.PA_4");
	UE_DEFINE_GAMEPLAY_TAG(GameplayCue_Perk_PA_5, "GameplayCue.Perk.PA_5");
	UE_DEFINE_GAMEPLAY_TAG(GameplayCue_Perk_PP_1, "GameplayCue.Perk.PP_1");
	UE_DEFINE_GAMEPLAY_TAG(GameplayCue_Perk_PP_4, "GameplayCue.Perk.PP_4");
	UE_DEFINE_GAMEPLAY_TAG(GameplayCue_Perk_PP_6, "GameplayCue.Perk.PP_6");
}
