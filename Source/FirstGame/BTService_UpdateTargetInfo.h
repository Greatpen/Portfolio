#pragma once

#include "CoreMinimal.h"
#include "BehaviorTree/BTService.h"
#include "BTService_UpdateTargetInfo.generated.h"

// ターゲットとの水平距離・相対角度・背後判定を計算し、Blackboardへ定期出力するBTサービス
 
UCLASS()
class FIRSTGAME_API UBTService_UpdateTargetInfo : public UBTService
{
	GENERATED_BODY()

public:
	UBTService_UpdateTargetInfo();

protected:
	virtual void InitializeFromAsset(UBehaviorTree& Asset) override;
	virtual void OnBecomeRelevant(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) override;
	virtual void TickNode(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, float DeltaSeconds) override;
	virtual FString GetStaticDescription() const override;

	//プレイヤーを格納するBlackboardキー
	UPROPERTY(EditAnywhere, Category = "Blackboard")
	FBlackboardKeySelector TargetActorKey;

	// ターゲットとの2D距離を書き込むFloatキー
	UPROPERTY(EditAnywhere, Category = "Blackboard")
	FBlackboardKeySelector DistanceKey;

	//正面を0度とした符号付き角度(-180〜180)を書き込むFloatキー 
	UPROPERTY(EditAnywhere, Category = "Blackboard")
	FBlackboardKeySelector SignedAngleKey;

	//背後判定結果を書き込むBoolキー
	UPROPERTY(EditAnywhere, Category = "Blackboard")
	FBlackboardKeySelector IsTargetBehindKey;

	//正面からこの角度以上ズレていれば「背後」と判定する閾値
	UPROPERTY(EditAnywhere, Category = "Spatial", meta = (ClampMin = "45.0", ClampMax = "175.0"))
	float BehindAngleThreshold = 110.0f;

	// 開発ビルドのみ正面ベクトルと判定結果をデバッグ描画する 
	UPROPERTY(EditAnywhere, Category = "Debug")
	bool bDrawDebug = false;

private:
	void UpdateSpatialInfo(UBehaviorTreeComponent& OwnerComp) const;
};