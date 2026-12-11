#include "BTTask_FindRetreatPoint.h"

#include "AIController.h"
#include "BehaviorTree/BlackboardComponent.h"
#include "BehaviorTree/BlackboardData.h"
#include "NavigationSystem.h"
#include "DrawDebugHelpers.h"

UBTTask_FindRetreatPoint::UBTTask_FindRetreatPoint()
{
	NodeName = TEXT("Find Retreat Point (C++)");

	// エディタ上で不適切な型のBlackboardキーを選べないようにフィルタを設定
	TargetActorKey.AddObjectFilter(this, GET_MEMBER_NAME_CHECKED(UBTTask_FindRetreatPoint, TargetActorKey), AActor::StaticClass());
	MoveTargetKey.AddVectorFilter(this, GET_MEMBER_NAME_CHECKED(UBTTask_FindRetreatPoint, MoveTargetKey));

	// 真後ろを起点に左右へ広げる候補角度
	CandidateAngles = { 0.0f, -30.0f, 30.0f, -60.0f, 60.0f, -90.0f, 90.0f };
}

void UBTTask_FindRetreatPoint::InitializeFromAsset(UBehaviorTree& Asset)
{
	Super::InitializeFromAsset(Asset);

	if (UBlackboardData* BBAsset = GetBlackboardAsset())
	{
		TargetActorKey.ResolveSelectedKey(*BBAsset);
		MoveTargetKey.ResolveSelectedKey(*BBAsset);
	}
}

EBTNodeResult::Type UBTTask_FindRetreatPoint::ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory)
{
	AAIController* AIController = OwnerComp.GetAIOwner();
	APawn* ControlledPawn = AIController ? AIController->GetPawn() : nullptr;
	UBlackboardComponent* BlackboardComp = OwnerComp.GetBlackboardComponent();

	if (!AIController || !ControlledPawn || !BlackboardComp)
	{
		return EBTNodeResult::Failed;
	}

	const AActor* TargetActor = Cast<AActor>(BlackboardComp->GetValueAsObject(TargetActorKey.SelectedKeyName));
	if (!TargetActor)
	{
		return EBTNodeResult::Failed;
	}

	UWorld* World = ControlledPawn->GetWorld();
	UNavigationSystemV1* NavSys = World ? FNavigationSystem::GetCurrent<UNavigationSystemV1>(World) : nullptr;
	if (!NavSys)
	{
		return EBTNodeResult::Failed;
	}

	const FVector SelfLocation = ControlledPawn->GetActorLocation();
	const FVector TargetLocation = TargetActor->GetActorLocation();

	// 高低差によるズレを防ぐため水平面(XY)で退避基準ベクトルを作成
	FVector AwayDir = (SelfLocation - TargetLocation).GetSafeNormal2D();
	if (AwayDir.IsNearlyZero())
	{
		// 完全に重なっている場合は自身の後方を使用
		AwayDir = -ControlledPawn->GetActorForwardVector().GetSafeNormal2D();
	}

	bool bFoundValidPoint = false;
	float BestScore = -FLT_MAX;
	FVector BestLocation = FVector::ZeroVector;

	for (const float AngleDeg : CandidateAngles)
	{
		const FVector CandidateDir = AwayDir.RotateAngleAxis(AngleDeg, FVector::UpVector);
		const FVector IdealPoint = SelfLocation + CandidateDir * RetreatDistance;

		// 1. 理想地点を歩行可能なNavMesh上へ投影
		FNavLocation ProjectedLoc;
		if (!NavSys->ProjectPointToNavigation(IdealPoint, ProjectedLoc, NavQueryExtent))
		{
			continue;
		}

		// 2. 現在地から投影点までの間に壁やNavMeshの切れ目がないかレイキャストで検証
		FVector HitLocation = FVector::ZeroVector;
		const bool bHitNavEdge = UNavigationSystemV1::NavigationRaycast(
			World,
			SelfLocation,
			ProjectedLoc.Location,
			HitLocation,
			nullptr,
			AIController
		);

		// 壁に当たる場合はNavMesh境界の少し手前を到達可能点として採用
		FVector CandidatePoint = ProjectedLoc.Location;
		if (bHitNavEdge)
		{
			const FVector ToHit = (HitLocation - SelfLocation).GetSafeNormal2D();
			CandidatePoint = HitLocation - ToHit * 50.0f;
		}

		// 3. 移動距離が短すぎる地点（壁に詰まっている方向）は除外
		const float ActualMoveDist = FVector::Dist2D(SelfLocation, CandidatePoint);
		if (ActualMoveDist < MinValidRetreatDistance)
		{
#if !UE_BUILD_SHIPPING
			if (bDrawDebug)
			{
				DrawDebugSphere(World, CandidatePoint, 25.0f, 8, FColor::Red, false, 2.0f);
			}
#endif
			continue;
		}

		// 4. スコア算出（ターゲットからの距離 ＋ 確保できた移動距離 ＋ 真後ろ方向への一致度）
		const float DistFromTarget = FVector::Dist2D(TargetLocation, CandidatePoint);
		const FVector ActualMoveDir = (CandidatePoint - SelfLocation).GetSafeNormal2D();
		const float StraightBackAlignment = FVector::DotProduct(AwayDir, ActualMoveDir);

		const float Score =
			(DistFromTarget * DistanceFromTargetWeight) +
			(ActualMoveDist * MoveDistanceWeight) +
			(StraightBackAlignment * StraightBackWeight);

#if !UE_BUILD_SHIPPING
		if (bDrawDebug)
		{
			DrawDebugSphere(World, CandidatePoint, 30.0f, 8, FColor::Yellow, false, 2.0f);
		}
#endif

		if (Score > BestScore)
		{
			BestScore = Score;
			BestLocation = CandidatePoint;
			bFoundValidPoint = true;
		}
	}

	if (!bFoundValidPoint)
	{
		return EBTNodeResult::Failed;
	}

	BlackboardComp->SetValueAsVector(MoveTargetKey.SelectedKeyName, BestLocation);

#if !UE_BUILD_SHIPPING
	if (bDrawDebug)
	{
		DrawDebugSphere(World, BestLocation, 45.0f, 12, FColor::Green, false, 2.5f);
		DrawDebugLine(World, SelfLocation, BestLocation, FColor::Green, false, 2.5f, 0, 3.0f);
	}
#endif

	return EBTNodeResult::Succeeded;
}

FString UBTTask_FindRetreatPoint::GetStaticDescription() const
{
	return FString::Printf(
		TEXT("Target: %s\nOut MoveTarget: %s\nDist: %.0f cm (%d dirs)"),
		*TargetActorKey.SelectedKeyName.ToString(),
		*MoveTargetKey.SelectedKeyName.ToString(),
		RetreatDistance,
		CandidateAngles.Num()
	);
}