#include "EnemyCharacter.h"
#include "Math/UnrealMathUtility.h" // 乱数を使うためのインクルード

// Sets default values
AEnemyCharacter::AEnemyCharacter()
{
	// Set this character to call Tick() every frame.
	PrimaryActorTick.bCanEverTick = true;
}

// Called when the game starts or when spawned
void AEnemyCharacter::BeginPlay()
{
	Super::BeginPlay();
}

// Called every frame
void AEnemyCharacter::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
}

// Called to bind functionality to input
void AEnemyCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);
}

// --- 近接攻撃（3種類からランダム） ---
void AEnemyCharacter::MeleeAttack()
{
	if (MeleeMontage)
	{
		// 1〜4のランダムな数字を作る
		int32 RandomAttack = FMath::RandRange(1, 4);

		// "Melee1", "Melee2", "Melee3", "Melee4" という名前（FName）を合成する
		FString SectionString = FString::Printf(TEXT("Melee%d"), RandomAttack);
		FName SectionName = FName(*SectionString);

		// 指定したセクションからモンタージュを再生する
		PlayAnimMontage(MeleeMontage, 1.0f, SectionName);
	}
}

// --- 飛びつき攻撃 ---
void AEnemyCharacter::LeapAttack()
{
	if (LeapMontage)
	{
		// アニメーションを再生
		PlayAnimMontage(LeapMontage, 1.0f);

		// 前方に向かって物理的にジャンプさせる力を計算 (前方へ1500、上へ500)
		FVector JumpForce = GetActorForwardVector() * 1500.0f + FVector(0.0f, 0.0f, 500.0f);

		// キャラクターを打ち出す (true, true は現在の速度を上書きして鋭く飛ばす設定)
		LaunchCharacter(JumpForce, true, true);
	}
}