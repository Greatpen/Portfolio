// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "InputActionValue.h"
#include "MyPlayerCharacter.generated.h"

// プレイヤーの排他的な行動状態 
UENUM(BlueprintType)
enum class EPlayerActionState : uint8
{
	Idle      UMETA(DisplayName = "Idle"),
	Attacking UMETA(DisplayName = "Attacking"),
	Evading   UMETA(DisplayName = "Evading"),
	Dead      UMETA(DisplayName = "Dead")
};

// 先行入力（Input Buffering）で保持するアクション種別 
UENUM(BlueprintType)
enum class EBufferedAction : uint8
{
	None   UMETA(DisplayName = "None"),
	Attack UMETA(DisplayName = "Attack"),
	Evade  UMETA(DisplayName = "Evade")
};

UCLASS()
class FIRSTGAME_API AMyPlayerCharacter : public ACharacter
{
	GENERATED_BODY()

public:
	AMyPlayerCharacter();

protected:
	virtual void BeginPlay() override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Camera")
	class USpringArmComponent* SpringArmComp;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Camera")
	class UCameraComponent* CameraComp;

	// マッピング
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	class UInputMappingContext* DefaultMappingContext;

	// 移動アクション（IA_Move）
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	class UInputAction* MoveAction;

	// 視点アクション（IA_Look）
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	class UInputAction* LookAction;

	// ジャンプアクション（IA_Jump）
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	class UInputAction* JumpAction;

	// 攻撃アクション（IA_Attack）
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	class UInputAction* AttackAction;

	// 攻撃アニメーション（AM_Attack）
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Animation")
	class UAnimMontage* AttackMontage;

	// 入力ハンドラ
	void Move(const FInputActionValue& Value);
	void Look(const FInputActionValue& Value);
	void Attack();
	void Evade(const FInputActionValue& Value);

	// 状態遷移・アクション実行の内部ロジック
	void ChangeActionState(EPlayerActionState NewState);
	bool TryExecuteAttack();
	bool TryExecuteEvade();
	void AdvanceCombo();

	// 先行入力（Input Buffering）の管理
	void BufferAction(EBufferedAction Action);
	bool HasValidBufferedAction(EBufferedAction Action) const;
	void ClearBufferedAction();
	bool TryConsumeBufferedAction();

	// 現在の行動状態（単一の真実の情報源） 
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "State")
	EPlayerActionState CurrentActionState = EPlayerActionState::Idle;

	bool bCanNextCombo = false;
	int32 ComboCount = 0;

	// 最大コンボ段数 
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Combat", meta = (ClampMin = "1", ClampMax = "3"))
	int32 MaxComboCount = 3;

	//先行入力を有効に保持する秒数 
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|InputBuffer", meta = (ClampMin = "0.0", ClampMax = "0.5"))
	float InputBufferDuration = 0.2f;

	// true の場合、回避の無敵終了直後の硬直を攻撃でキャンセルできる 
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat")
	bool bAllowAttackCancelAfterInvincibility = false;

	// ロックオン切替アクション（IA_LockOn）
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	class UInputAction* LockOnAction;

	// ロックオン処理
	void ToggleLockOn();
	AActor* FindBestLockOnTarget() const;
	void UpdateLockOnCamera(float DeltaTime);
	void FaceLockedTarget();

	// ロックオン対象とするアクターのクラス
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Combat|LockOn")
	TSubclassOf<AActor> LockOnTargetClass;

	//ロックオン可能・維持できる最大距離
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|LockOn", meta = (ClampMin = "300.0"))
	float MaxLockOnDistance = 2500.0f;

	// ロックオン時のカメラ追従スピード 
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|LockOn", meta = (ClampMin = "1.0"))
	float LockOnCameraInterpSpeed = 10.0f;

	//ターゲット足元からの注視点高さオフセット
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|LockOn")
	float LockOnTargetHeightOffset = 80.0f;

	//ロックオン時のカメラ見下ろし角度補正
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|LockOn")
	float LockOnCameraPitchOffset = -12.0f;

	//カメラ正面との最小内積（0.3 ≒ 前方約72度以内の敵だけロック対象にする)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|LockOn", meta = (ClampMin = "-1.0", ClampMax = "1.0"))
	float MinLockOnViewDot = 0.3f;

	// true にするとロックオン中の移動時も常にボス正面を向く
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|LockOn")
	bool bUseStrafeMovementOnLockOn = false;

public:
	virtual void Tick(float DeltaTime) override;
	virtual void SetupPlayerInputComponent(class UInputComponent* PlayerInputComponent) override;

	// 攻撃アニメーションの通知イベントに対応する関数
	UFUNCTION(BlueprintCallable, Category = "Combat")
	void EnableComboWindow();

	UFUNCTION(BlueprintCallable, Category = "Combat")
	void ResetCombatState();

	// HPが0になった際にBPから死亡状態へ遷移させる用
	UFUNCTION(BlueprintCallable, Category = "State")
	void EnterDeadState();

	// BP互換用の状態取得ヘルパー
	UFUNCTION(BlueprintPure, Category = "State")
	EPlayerActionState GetActionState() const { return CurrentActionState; }

	UFUNCTION(BlueprintPure, Category = "State")
	bool IsAttacking() const { return CurrentActionState == EPlayerActionState::Attacking; }

	UFUNCTION(BlueprintPure, Category = "State")
	bool IsEvading() const { return CurrentActionState == EPlayerActionState::Evading; }

	// 回避用の入力アクション
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	class UInputAction* EvadeAction;

	// 回避用のアニメーションモンタージュ
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Animation")
	class UAnimMontage* EvadeMontage;

	// 回避距離の設定
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Movement")
	float EvadeDistance = 1500.f;

	// 回避アニメーションの再生速度
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Movement")
	float EvadePlayRate = 1.0f;

	// 無敵時間の長さ（秒）
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat")
	float InvincibleDuration = 0.35f;

	// 現在無敵かどうか
	UPROPERTY(BlueprintReadOnly, Category = "State")
	bool bIsInvincible = false;

	virtual float TakeDamage(float DamageAmount, struct FDamageEvent const& DamageEvent, class AController* EventInstigator, AActor* DamageCauser) override;

	// AnimNotify等から手動で無敵を切り替えたい場合用
	UFUNCTION(BlueprintCallable, Category = "Combat")
	void SetInvincible(bool bNewInvincible);

	// ロックオンを強制解除する（ボス撃破時などにBPから呼び出し可能） 
	UFUNCTION(BlueprintCallable, Category = "Combat|LockOn")
	void ClearLockOn();

	// 現在ロックオン中かどうか 
	UFUNCTION(BlueprintPure, Category = "Combat|LockOn")
	bool IsLockedOn() const { return bIsLockedOn && LockedTarget.IsValid(); }

	//現在ロックオン中のアクターを取得（マーカーUI表示用） 
	UFUNCTION(BlueprintPure, Category = "Combat|LockOn")
	AActor* GetLockedTarget() const { return LockedTarget.Get(); }

	// ロックオン中の注視点ワールド座標（マーカーUI表示用） 
	UFUNCTION(BlueprintPure, Category = "Combat|LockOn")
	FVector GetLockedTargetFocusLocation() const;

private:
	FTimerHandle InvincibleTimerHandle;
	void EndInvincibility();

	// 先行入力の状態
	EBufferedAction BufferedAction = EBufferedAction::None;
	float BufferedActionExpireTime = 0.0f;

	// BeginPlay時にキャッシュする通常の移動パラメータ
	float DefaultGroundFriction = 8.0f;
	float DefaultBrakingDeceleration = 2048.0f;

	// ロックオン対象の弱参照（ターゲット破棄時のクラッシュ防止）
	TWeakObjectPtr<AActor> LockedTarget;
	bool bIsLockedOn = false;
};