#pragma once

#include "CoreMinimal.h"
#include "BehaviorTree/BTTaskNode.h"
#include "BTTask_FindRetreatPoint.generated.h"


  //ターゲットから離れる最適な退避地点を、複数方向のNavMesh投影とスコアリングで算出するBTタスク
 
UCLASS()
class FIRSTGAME_API UBTTask_FindRetreatPoint : public UBTTaskNode
{
	GENERATED_BODY()

public:
	UBTTask_FindRetreatPoint();

protected:
	virtual void InitializeFromAsset(UBehaviorTree& Asset) override;
	virtual EBTNodeResult::Type ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) override;
	virtual FString GetStaticDescription() const override;

	// 距離を取る対象（プレイヤー）を格納するBlackboardキー 
	UPROPERTY(EditAnywhere, Category = "Blackboard")
	FBlackboardKeySelector TargetActorKey;

	//算出した退避座標を書き込むBlackboardキー 
	UPROPERTY(EditAnywhere, Category = "Blackboard")
	FBlackboardKeySelector MoveTargetKey;

	// 理想の後退距離 (cm) 
	UPROPERTY(EditAnywhere, Category = "Retreat", meta = (ClampMin = "100.0"))
	float RetreatDistance = 550.0f;

	// この距離未満しか下がれない候補点は「壁際で退避不可」として除外する (cm) 
	UPROPERTY(EditAnywhere, Category = "Retreat", meta = (ClampMin = "0.0"))
	float MinValidRetreatDistance = 200.0f;

	// NavMesh投影時の探索範囲 
	UPROPERTY(EditAnywhere, Category = "Retreat")
	FVector NavQueryExtent = FVector(250.0f, 250.0f, 300.0f);

	// 真後ろ(0度)を基準に探索する角度リスト（度数法） 
	UPROPERTY(EditAnywhere, Category = "Retreat")
	TArray<float> CandidateAngles;

	// スコア重み：ターゲットから離れられる距離の重要度 
	UPROPERTY(EditAnywhere, Category = "Scoring")
	float DistanceFromTargetWeight = 1.0f;

	// スコア重み：現在地から実際に移動できる距離の重要度（壁詰まり回避） 
	UPROPERTY(EditAnywhere, Category = "Scoring")
	float MoveDistanceWeight = 0.5f;

	// スコア重み：真後ろ方向を優先するボーナス係数 
	UPROPERTY(EditAnywhere, Category = "Scoring")
	float StraightBackWeight = 150.0f;

	// 開発ビルドのみ候補点と選択結果をデバッグ描画する 
	UPROPERTY(EditAnywhere, Category = "Debug")
	bool bDrawDebug = false;
};