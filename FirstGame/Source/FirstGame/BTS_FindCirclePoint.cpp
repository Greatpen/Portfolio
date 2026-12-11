#include "BTS_FindCirclePoint.h"
#include "BehaviorTree/BlackboardComponent.h"
#include "GameFramework/Actor.h"
#include "NavigationSystem.h"
#include "AIController.h"

UBTS_FindCirclePoint::UBTS_FindCirclePoint()
{
	NodeName = "Find Circle Point";
	bCallTickOnSearchStart = true;
	bNotifyBecomeRelevant = true;
	bCreateNodeInstance = true;
	Interval = 0.25f;
	RandomDeviation = 0.0f;
}

void UBTS_FindCirclePoint::OnBecomeRelevant(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory)
{
	Super::OnBecomeRelevant(OwnerComp, NodeMemory);

	// 周回開始時に右回り・左回りをランダム決定
	OrbitDirection = FMath::RandBool() ? 1.0f : -1.0f;
	SwitchTimer = FMath::RandRange(MinSwitchInterval, MaxSwitchInterval);
}

void UBTS_FindCirclePoint::TickNode(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, float DeltaSeconds)
{
	Super::TickNode(OwnerComp, NodeMemory, DeltaSeconds);

	UBlackboardComponent* BlackboardComp = OwnerComp.GetBlackboardComponent();
	AAIController* AICon = OwnerComp.GetAIOwner();
	if (!BlackboardComp || !AICon) return;

	APawn* AIPawn = AICon->GetPawn();
	if (!AIPawn) return;

	AActor* TargetActor = Cast<AActor>(BlackboardComp->GetValueAsObject(FName("TargetActor")));
	if (!TargetActor || TargetActor == AIPawn) return;

	// 一定時間ごとにランダムで左右を反転
	SwitchTimer -= DeltaSeconds;
	if (SwitchTimer <= 0.0f)
	{
		if (FMath::FRand() <= SwitchChance)
		{
			OrbitDirection *= -1.0f;
		}
		SwitchTimer = FMath::RandRange(MinSwitchInterval, MaxSwitchInterval);
	}

	FVector PlayerLoc = TargetActor->GetActorLocation();
	FVector AILoc = AIPawn->GetActorLocation();

	FVector DirFromPlayer = AILoc - PlayerLoc;
	DirFromPlayer.Z = 0.0f;
	if (!DirFromPlayer.Normalize())
	{
		DirFromPlayer = FVector::ForwardVector;
	}

	// OrbitDirection（+1.0 / -1.0）を掛けて左右の接線方向を切り替え
	FVector SideTangent = DirFromPlayer.RotateAngleAxis(90.0f * OrbitDirection, FVector::UpVector);

	// プレイヤーから距離500の位置を基準に、真横へ400cm進んだ位置を目標にする
	FVector IdealOrbitPos = PlayerLoc + (DirFromPlayer * 500.0f);
	FVector TargetPoint = IdealOrbitPos + (SideTangent * 400.0f);

	FNavLocation NavPoint;
	UNavigationSystemV1* NavSys = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());

	FVector FinalLocation = TargetPoint;
	if (NavSys && NavSys->ProjectPointToNavigation(TargetPoint, NavPoint, FVector(500.0f, 500.0f, 500.0f)))
	{
		FinalLocation = NavPoint.Location;
	}

	BlackboardComp->SetValueAsVector(FName("MoveTarget"), FinalLocation);
}