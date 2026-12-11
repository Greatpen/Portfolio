#include "BTService_UpdateTargetInfo.h"

#include "AIController.h"
#include "BehaviorTree/BlackboardComponent.h"
#include "BehaviorTree/BlackboardData.h"
#include "DrawDebugHelpers.h"

UBTService_UpdateTargetInfo::UBTService_UpdateTargetInfo()
{
	NodeName = TEXT("Update Target Spatial Info (C++)");

	// 0.1秒間隔で更新（ランダム揺らぎを入れてフレーム負荷を分散）
	Interval = 0.1f;
	RandomDeviation = 0.02f;

	// サービス開始直後にも即時計算を実行させる
	bNotifyBecomeRelevant = true;

	// Blackboardキーの型フィルタを設定
	TargetActorKey.AddObjectFilter(this, GET_MEMBER_NAME_CHECKED(UBTService_UpdateTargetInfo, TargetActorKey), AActor::StaticClass());
	DistanceKey.AddFloatFilter(this, GET_MEMBER_NAME_CHECKED(UBTService_UpdateTargetInfo, DistanceKey));
	SignedAngleKey.AddFloatFilter(this, GET_MEMBER_NAME_CHECKED(UBTService_UpdateTargetInfo, SignedAngleKey));
	IsTargetBehindKey.AddBoolFilter(this, GET_MEMBER_NAME_CHECKED(UBTService_UpdateTargetInfo, IsTargetBehindKey));

	// 出力キーは必要なものだけBT側で設定できるようNoneを許可
	DistanceKey.AllowNoneAsValue(true);
	SignedAngleKey.AllowNoneAsValue(true);
	IsTargetBehindKey.AllowNoneAsValue(true);
}

void UBTService_UpdateTargetInfo::InitializeFromAsset(UBehaviorTree& Asset)
{
	Super::InitializeFromAsset(Asset);

	if (UBlackboardData* BBAsset = GetBlackboardAsset())
	{
		TargetActorKey.ResolveSelectedKey(*BBAsset);
		DistanceKey.ResolveSelectedKey(*BBAsset);
		SignedAngleKey.ResolveSelectedKey(*BBAsset);
		IsTargetBehindKey.ResolveSelectedKey(*BBAsset);
	}
}

void UBTService_UpdateTargetInfo::OnBecomeRelevant(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory)
{
	Super::OnBecomeRelevant(OwnerComp, NodeMemory);
	UpdateSpatialInfo(OwnerComp);
}

void UBTService_UpdateTargetInfo::TickNode(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, float DeltaSeconds)
{
	Super::TickNode(OwnerComp, NodeMemory, DeltaSeconds);
	UpdateSpatialInfo(OwnerComp);
}

void UBTService_UpdateTargetInfo::UpdateSpatialInfo(UBehaviorTreeComponent& OwnerComp) const
{
	const AAIController* AIController = OwnerComp.GetAIOwner();
	const APawn* ControlledPawn = AIController ? AIController->GetPawn() : nullptr;
	UBlackboardComponent* BlackboardComp = OwnerComp.GetBlackboardComponent();

	if (!ControlledPawn || !BlackboardComp)
	{
		return;
	}

	const AActor* TargetActor = Cast<AActor>(BlackboardComp->GetValueAsObject(TargetActorKey.SelectedKeyName));
	if (!TargetActor)
	{
		if (IsTargetBehindKey.IsSet())
		{
			BlackboardComp->SetValueAsBool(IsTargetBehindKey.SelectedKeyName, false);
		}
		return;
	}

	const FVector SelfLocation = ControlledPawn->GetActorLocation();
	const FVector TargetLocation = TargetActor->GetActorLocation();

	// 1. 水平距離の算出
	const float Distance2D = FVector::Dist2D(SelfLocation, TargetLocation);
	if (DistanceKey.IsSet())
	{
		BlackboardComp->SetValueAsFloat(DistanceKey.SelectedKeyName, Distance2D);
	}

	// 2. 内積・外積による符号付き相対角度（-180〜180度）の算出
	const FVector Forward2D = ControlledPawn->GetActorForwardVector().GetSafeNormal2D();
	const FVector ToTarget2D = (TargetLocation - SelfLocation).GetSafeNormal2D();

	float SignedAngleDeg = 0.0f;
	if (!Forward2D.IsNearlyZero() && !ToTarget2D.IsNearlyZero())
	{
		const float Dot = FMath::Clamp(FVector::DotProduct(Forward2D, ToTarget2D), -1.0f, 1.0f);
		const float CrossZ = FVector::CrossProduct(Forward2D, ToTarget2D).Z;
		SignedAngleDeg = FMath::RadiansToDegrees(FMath::Atan2(CrossZ, Dot));
	}

	if (SignedAngleKey.IsSet())
	{
		BlackboardComp->SetValueAsFloat(SignedAngleKey.SelectedKeyName, SignedAngleDeg);
	}

	// 3. 背後判定の更新
	const bool bIsBehind = (FMath::Abs(SignedAngleDeg) >= BehindAngleThreshold);
	if (IsTargetBehindKey.IsSet())
	{
		BlackboardComp->SetValueAsBool(IsTargetBehindKey.SelectedKeyName, bIsBehind);
	}

#if !UE_BUILD_SHIPPING
	if (bDrawDebug)
	{
		if (const UWorld* World = ControlledPawn->GetWorld())
		{
			const FVector DrawOrigin = SelfLocation + FVector(0.0f, 0.0f, 60.0f);
			DrawDebugDirectionalArrow(World, DrawOrigin, DrawOrigin + Forward2D * 220.0f, 30.0f, FColor::Cyan, false, Interval * 1.2f, 0, 3.0f);
			DrawDebugLine(World, DrawOrigin, TargetLocation + FVector(0.0f, 0.0f, 60.0f), bIsBehind ? FColor::Red : FColor::Green, false, Interval * 1.2f, 0, 2.5f);
		}
	}
#endif
}

FString UBTService_UpdateTargetInfo::GetStaticDescription() const
{
	return FString::Printf(
		TEXT("Target: %s\nDist -> %s | Behind(>=%.0f deg) -> %s\nTick: %.2fs"),
		*TargetActorKey.SelectedKeyName.ToString(),
		DistanceKey.IsSet() ? *DistanceKey.SelectedKeyName.ToString() : TEXT("None"),
		BehindAngleThreshold,
		IsTargetBehindKey.IsSet() ? *IsTargetBehindKey.SelectedKeyName.ToString() : TEXT("None"),
		Interval
	);
}