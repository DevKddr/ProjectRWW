#pragma once
#include "CoreMinimal.h"
#include "GAS/Abilities/MainChargeGameplayAbility.h"
#include "ItemSkill_I_4_Primary.generated.h"

class AItemSkill_I_4_Projectile;

// 충격 투사체(Charge): 누르고 있는 동안 충전하고, 뗄 때 충전량에 따라 속도가 달라지는 투사체를 던진다.
// 투사체가 무언가에 닿으면 짧은 지연(0.3초) 뒤 그 지점 중심으로 반경 안의 모든 플레이어(본인 포함)를
// 바깥쪽으로 밀어낸다. 충전량은 던지는 속도에만 영향을 주고, 밀어내는 세기는 충전과 무관하다.
// 마나(고정)/쿨다운/충전 시간(holdTime)과 투사체 수치(params)는 skills.json 값.
UCLASS()
class PROJECTRWW_API UGA_ItemSkill_I_4_Primary : public UMainChargeGameplayAbility
{
	GENERATED_BODY()

public:
	UGA_ItemSkill_I_4_Primary();

protected:
	virtual void OnChargeReleased(float ChargeRatio) override;

	// 스폰할 투사체 BP. 어빌리티는 네이티브 클래스(이름으로 찾음)라 에디터에서 지정할 수 없어 생성자에서 경로로 지정한다.
	UPROPERTY(EditDefaultsOnly, Category = "Projectile")
	TSoftClassPtr<AItemSkill_I_4_Projectile> ProjectileClassPath;
};
