#pragma once
#include "CoreMinimal.h"
#include "BehaviorTree/BTService.h"
#include "BTS_FindCirclePoint.generated.h"

UCLASS()
class FIRSTGAME_API UBTS_FindCirclePoint : public UBTService
{
	GENERATED_BODY()

public:
	UBTS_FindCirclePoint();

protected:
	virtual void OnBecomeRelevant(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) override;
	virtual void TickNode(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, float DeltaSeconds) override;

public:
	UPROPERTY(EditAnywhere, Category = "Blackboard")
	struct FBlackboardKeySelector TargetActorKey;

	UPROPERTY(EditAnywhere, Category = "Blackboard")
	struct FBlackboardKeySelector MoveTargetKey;

	// 方向転換を判定する間隔（最小・最大秒数）
	UPROPERTY(EditAnywhere, Category = "Orbit", meta = (ClampMin = "0.5"))
	float MinSwitchInterval = 1.5f;

	UPROPERTY(EditAnywhere, Category = "Orbit", meta = (ClampMin = "0.5"))
	float MaxSwitchInterval = 3.0f;

	// 判定タイミングで実際に左右反転する確率（0.0〜1.0）
	UPROPERTY(EditAnywhere, Category = "Orbit", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float SwitchChance = 0.7f;

private:
	// 1.0f = 右回り, -1.0f = 左回り
	float OrbitDirection = 1.0f;

	// 次の方向転換判定までの残り時間
	float SwitchTimer = 0.0f;
};