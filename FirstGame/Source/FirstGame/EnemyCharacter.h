#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "EnemyCharacter.generated.h"

UCLASS()
class FIRSTGAME_API AEnemyCharacter : public ACharacter {
	GENERATED_BODY()

public:
	// Sets default values for this character's properties
	AEnemyCharacter();

protected:
	// Called when the game starts or when spawned
	virtual void BeginPlay() override;

public:
	// Called every frame
	virtual void Tick(float DeltaTime) override;

	// Called to bind functionality to input
	virtual void SetupPlayerInputComponent(class UInputComponent* PlayerInputComponent) override;

	// エディタ側でセットするための攻撃アニメーション
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat")
	UAnimMontage* MeleeMontage;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat")
	UAnimMontage* LeapMontage;

	// AI（ブループリント）から呼び出せる攻撃関数
	UFUNCTION(BlueprintCallable, Category = "Combat")
	void MeleeAttack();

	UFUNCTION(BlueprintCallable, Category = "Combat")
	void LeapAttack();
};