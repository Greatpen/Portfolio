// Fill out your copyright notice in the Description page of Project Settings.

#include "MyPlayerCharacter.h"
#include "GameFramework/SpringArmComponent.h"
#include "Camera/CameraComponent.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Engine/DamageEvents.h"
#include "Kismet/GameplayStatics.h"

AMyPlayerCharacter::AMyPlayerCharacter()
{
	PrimaryActorTick.bCanEverTick = true;

	bUseControllerRotationPitch = false;
	bUseControllerRotationYaw = false;
	bUseControllerRotationRoll = false;

	GetCharacterMovement()->bOrientRotationToMovement = true;
	GetCharacterMovement()->RotationRate = FRotator(0.0f, 500.0f, 0.0f);

	SpringArmComp = CreateDefaultSubobject<USpringArmComponent>(TEXT("SpringArmComp"));
	SpringArmComp->SetupAttachment(RootComponent);
	SpringArmComp->TargetArmLength = 400.0f;
	SpringArmComp->bUsePawnControlRotation = true;

	CameraComp = CreateDefaultSubobject<UCameraComponent>(TEXT("CameraComp"));
	CameraComp->SetupAttachment(SpringArmComp, USpringArmComponent::SocketName);
	CameraComp->bUsePawnControlRotation = false;

	// 状態の初期化
	CurrentActionState = EPlayerActionState::Idle;
	bIsInvincible = false;
	bCanNextCombo = false;
	ComboCount = 0;
	EvadePlayRate = 1.5f;
}

void AMyPlayerCharacter::BeginPlay()
{
	Super::BeginPlay();

	// 回避後に戻す通常時の摩擦・ブレーキ値をキャッシュ
	if (const UCharacterMovementComponent* MoveComp = GetCharacterMovement())
	{
		DefaultGroundFriction = MoveComp->GroundFriction;
		DefaultBrakingDeceleration = MoveComp->BrakingDecelerationWalking;
	}
}

void AMyPlayerCharacter::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	if (bIsLockedOn)
	{
		UpdateLockOnCamera(DeltaTime);
	}
}

void AMyPlayerCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);

	if (APlayerController* PlayerController = Cast<APlayerController>(GetController()))
	{
		if (UEnhancedInputLocalPlayerSubsystem* Subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(PlayerController->GetLocalPlayer()))
		{
			if (DefaultMappingContext)
			{
				Subsystem->AddMappingContext(DefaultMappingContext, 0);
			}
		}
	}

	if (UEnhancedInputComponent* EnhancedInputComponent = Cast<UEnhancedInputComponent>(PlayerInputComponent))
	{
		if (MoveAction)
		{
			EnhancedInputComponent->BindAction(MoveAction, ETriggerEvent::Triggered, this, &AMyPlayerCharacter::Move);
		}
		
		if (LookAction) 
		{
			EnhancedInputComponent->BindAction(LookAction, ETriggerEvent::Triggered, this, &AMyPlayerCharacter::Look);
		}

		if (LockOnAction)
		{
			EnhancedInputComponent->BindAction(LockOnAction, ETriggerEvent::Started, this, &AMyPlayerCharacter::ToggleLockOn);
		}
		if (JumpAction)
		{
			EnhancedInputComponent->BindAction(JumpAction, ETriggerEvent::Started, this, &ACharacter::Jump);
			EnhancedInputComponent->BindAction(JumpAction, ETriggerEvent::Completed, this, &ACharacter::StopJumping);
		}
		if (AttackAction)
		{
			EnhancedInputComponent->BindAction(AttackAction, ETriggerEvent::Started, this, &AMyPlayerCharacter::Attack);
		}
		if (EvadeAction)
		{
			EnhancedInputComponent->BindAction(EvadeAction, ETriggerEvent::Started, this, &AMyPlayerCharacter::Evade);
		}
	}
}

//  状態遷移の一元管理 
void AMyPlayerCharacter::ChangeActionState(EPlayerActionState NewState)
{
	if (CurrentActionState == NewState)
	{
		return;
	}

	UCharacterMovementComponent* MoveComp = GetCharacterMovement();

	// 1. 現在の状態から抜ける際のクリーンアップ（Exit）
	switch (CurrentActionState)
	{
	case EPlayerActionState::Evading:
		if (MoveComp)
		{
			MoveComp->GroundFriction = DefaultGroundFriction;
			MoveComp->BrakingDecelerationWalking = DefaultBrakingDeceleration;
		}
		break;

	case EPlayerActionState::Attacking:
		bCanNextCombo = false;
		ComboCount = 0;
		break;

	default:
		break;
	}

	CurrentActionState = NewState;

	// 2. 新しい状態へ入る際の初期化（Enter）
	switch (CurrentActionState)
	{
	case EPlayerActionState::Evading:
		if (MoveComp)
		{
			MoveComp->GroundFriction = 0.0f;
			MoveComp->BrakingDecelerationWalking = 0.0f;
		}
		break;

	case EPlayerActionState::Dead:
		ClearBufferedAction();
		bIsInvincible = false;
		GetWorldTimerManager().ClearTimer(InvincibleTimerHandle);
		break;

	default:
		break;
	}
}

//  視点操作 
void AMyPlayerCharacter::Look(const FInputActionValue& Value)
{
	if (IsLockedOn())
	{
		return;
	}

	const FVector2D LookAxisVector = Value.Get<FVector2D>();
	if (Controller != nullptr)
	{
		AddControllerYawInput(LookAxisVector.X);
		AddControllerPitchInput(LookAxisVector.Y);
	}
}

// 移動 
void AMyPlayerCharacter::Move(const FInputActionValue& Value)
{
	if (CurrentActionState != EPlayerActionState::Idle)
	{
		return;
	}

	const FVector2D MovementVector = Value.Get<FVector2D>();

	if (Controller != nullptr)
	{
		const FRotator Rotation = Controller->GetControlRotation();
		const FRotator YawRotation(0, Rotation.Yaw, 0);

		const FVector ForwardDirection = FRotationMatrix(YawRotation).GetUnitAxis(EAxis::X);
		const FVector RightDirection = FRotationMatrix(YawRotation).GetUnitAxis(EAxis::Y);

		AddMovementInput(ForwardDirection, MovementVector.Y);
		AddMovementInput(RightDirection, MovementVector.X);
	}
}

//  攻撃入力 
void AMyPlayerCharacter::Attack()
{
	if (CurrentActionState == EPlayerActionState::Dead)
	{
		return;
	}

	// 即時実行できないタイミング（回避中・コンボ受付前など）は先行入力へ積む
	if (!TryExecuteAttack())
	{
		BufferAction(EBufferedAction::Attack);
	}
}

bool AMyPlayerCharacter::TryExecuteAttack()
{
	if (!AttackMontage || bIsInvincible)
	{
		return false;
	}

	const bool bCanStartFreshAttack =
		(CurrentActionState == EPlayerActionState::Idle) ||
		(CurrentActionState == EPlayerActionState::Evading && bAllowAttackCancelAfterInvincibility);

	if (bCanStartFreshAttack)
	{
		ChangeActionState(EPlayerActionState::Attacking);
		FaceLockedTarget();
		ComboCount = 1;
		bCanNextCombo = false;
		PlayAnimMontage(AttackMontage, 1.0f, FName("Attack1"));
		return true;
	}

	if (CurrentActionState == EPlayerActionState::Attacking && bCanNextCombo && ComboCount < MaxComboCount)
	{
		AdvanceCombo();
		return true;
	}

	return false;
}

void AMyPlayerCharacter::AdvanceCombo()
{
	if (!AttackMontage || ComboCount >= MaxComboCount)
	{
		return;
	}
	
	FaceLockedTarget();
	bCanNextCombo = false;
	ComboCount++;

	const FName SectionName(*FString::Printf(TEXT("Attack%d"), ComboCount));
	PlayAnimMontage(AttackMontage, 1.0f, SectionName);
}

//  回避入力 
void AMyPlayerCharacter::Evade(const FInputActionValue& Value)
{
	if (CurrentActionState == EPlayerActionState::Dead)
	{
		return;
	}

	// 攻撃中などに押された回避は先行入力として保持し、硬直終了直後に発動させる
	if (!TryExecuteEvade())
	{
		BufferAction(EBufferedAction::Evade);
	}
}

bool AMyPlayerCharacter::TryExecuteEvade()
{
	if (!EvadeMontage || CurrentActionState != EPlayerActionState::Idle)
	{
		return false;
	}

	if (GetCharacterMovement()->IsFalling())
	{
		return false;
	}

	ChangeActionState(EPlayerActionState::Evading);

	bIsInvincible = true;
	GetWorldTimerManager().SetTimer(
		InvincibleTimerHandle,
		this,
		&AMyPlayerCharacter::EndInvincibility,
		InvincibleDuration,
		false
	);

	PlayAnimMontage(EvadeMontage, EvadePlayRate);

	const FVector DashVelocity = GetActorForwardVector() * EvadeDistance;
	LaunchCharacter(DashVelocity, true, false);
	return true;
}

//  先行入力（Input Buffering）
void AMyPlayerCharacter::BufferAction(EBufferedAction Action)
{
	if (const UWorld* World = GetWorld())
	{
		BufferedAction = Action;
		BufferedActionExpireTime = World->GetTimeSeconds() + InputBufferDuration;
	}
}

bool AMyPlayerCharacter::HasValidBufferedAction(EBufferedAction Action) const
{
	if (BufferedAction != Action || BufferedAction == EBufferedAction::None)
	{
		return false;
	}

	const UWorld* World = GetWorld();
	return World && (World->GetTimeSeconds() <= BufferedActionExpireTime);
}

void AMyPlayerCharacter::ClearBufferedAction()
{
	BufferedAction = EBufferedAction::None;
	BufferedActionExpireTime = 0.0f;
}

bool AMyPlayerCharacter::TryConsumeBufferedAction()
{
	if (BufferedAction == EBufferedAction::None)
	{
		return false;
	}

	const UWorld* World = GetWorld();
	if (!World || World->GetTimeSeconds() > BufferedActionExpireTime)
	{
		ClearBufferedAction();
		return false;
	}

	const EBufferedAction PendingAction = BufferedAction;
	ClearBufferedAction();

	switch (PendingAction)
	{
	case EBufferedAction::Attack:
		return TryExecuteAttack();

	case EBufferedAction::Evade:
		return TryExecuteEvade();

	default:
		return false;
	}
}

// AnimNotify コールバック 
void AMyPlayerCharacter::EnableComboWindow()
{
	if (CurrentActionState != EPlayerActionState::Attacking)
	{
		return;
	}

	bCanNextCombo = true;

	// コンボ受付開始より少し前に押された攻撃入力があれば即座に次段へ繋ぐ
	if (ComboCount < MaxComboCount && HasValidBufferedAction(EBufferedAction::Attack))
	{
		ClearBufferedAction();
		AdvanceCombo();
	}
}

void AMyPlayerCharacter::ResetCombatState()
{
	if (CurrentActionState == EPlayerActionState::Dead)
	{
		return;
	}

	ChangeActionState(EPlayerActionState::Idle);
	bIsInvincible = false;
	GetWorldTimerManager().ClearTimer(InvincibleTimerHandle);

	// 行動終了の瞬間に有効な先行入力があれば即座に次アクションへ繋ぐ
	TryConsumeBufferedAction();
}

void AMyPlayerCharacter::EnterDeadState()
{
	ClearLockOn();
	ChangeActionState(EPlayerActionState::Dead);
}

void AMyPlayerCharacter::SetInvincible(bool bNewInvincible)
{
	bIsInvincible = bNewInvincible;
}

void AMyPlayerCharacter::EndInvincibility()
{
	bIsInvincible = false;

	// 無敵後の攻撃キャンセルを許可している場合、無敵中に溜まった攻撃入力を即消化
	if (bAllowAttackCancelAfterInvincibility &&
		CurrentActionState == EPlayerActionState::Evading &&
		HasValidBufferedAction(EBufferedAction::Attack))
	{
		ClearBufferedAction();
		TryExecuteAttack();
	}
}

float AMyPlayerCharacter::TakeDamage(float DamageAmount, FDamageEvent const& DamageEvent, AController* EventInstigator, AActor* DamageCauser)
{
	if (bIsInvincible || CurrentActionState == EPlayerActionState::Dead)
	{
		return 0.0f;
	}

	return Super::TakeDamage(DamageAmount, DamageEvent, EventInstigator, DamageCauser);
}

//  ターゲットロックオン 
void AMyPlayerCharacter::ToggleLockOn()
{
	if (CurrentActionState == EPlayerActionState::Dead)
	{
		return;
	}

	if (IsLockedOn())
	{
		ClearLockOn();
		return;
	}

	if (AActor* BestTarget = FindBestLockOnTarget())
	{
		LockedTarget = BestTarget;
		bIsLockedOn = true;

		if (bUseStrafeMovementOnLockOn)
		{
			GetCharacterMovement()->bOrientRotationToMovement = false;
		}
	}
}

void AMyPlayerCharacter::ClearLockOn()
{
	LockedTarget.Reset();
	bIsLockedOn = false;

	if (UCharacterMovementComponent* MoveComp = GetCharacterMovement())
	{
		MoveComp->bOrientRotationToMovement = true;
	}
}

FVector AMyPlayerCharacter::GetLockedTargetFocusLocation() const
{
	if (const AActor* Target = LockedTarget.Get())
	{
		return Target->GetActorLocation() + FVector(0.0f, 0.0f, LockOnTargetHeightOffset);
	}
	return FVector::ZeroVector;
}

AActor* AMyPlayerCharacter::FindBestLockOnTarget() const
{
	UWorld* World = GetWorld();
	if (!World || !CameraComp)
	{
		return nullptr;
	}

	// LockOnTargetClass 未指定時は自分以外の Character を候補にする
	TSubclassOf<AActor> SearchClass = LockOnTargetClass ? LockOnTargetClass : TSubclassOf<AActor>(ACharacter::StaticClass());

	TArray<AActor*> Candidates;
	UGameplayStatics::GetAllActorsOfClass(World, SearchClass, Candidates);

	const FVector SelfLocation = GetActorLocation();
	const FVector CameraLocation = CameraComp->GetComponentLocation();
	const FVector CameraForward = CameraComp->GetForwardVector();

	AActor* BestTarget = nullptr;
	float BestScore = -FLT_MAX;

	for (AActor* Candidate : Candidates)
	{
		if (!IsValid(Candidate) || Candidate == this || Candidate->IsHidden())
		{
			continue;
		}

		// 1. 距離チェック
		const FVector TargetFocusLoc = Candidate->GetActorLocation() + FVector(0.0f, 0.0f, LockOnTargetHeightOffset);
		const float Distance = FVector::Dist(SelfLocation, TargetFocusLoc);
		if (Distance > MaxLockOnDistance)
		{
			continue;
		}

		// 2. カメラ視野チェック（内積で画面中央に近い敵ほど高評価）
		const FVector DirFromCamera = (TargetFocusLoc - CameraLocation).GetSafeNormal();
		const float ViewDot = FVector::DotProduct(CameraForward, DirFromCamera);
		if (ViewDot < MinLockOnViewDot)
		{
			continue;
		}

		// 3. 視線（遮蔽物）チェック：壁の向こうの敵をロックしない
		FHitResult HitResult;
		FCollisionQueryParams QueryParams;
		QueryParams.AddIgnoredActor(this);
		QueryParams.AddIgnoredActor(Candidate);

		const bool bBlocked = World->LineTraceSingleByChannel(
			HitResult,
			CameraLocation,
			TargetFocusLoc,
			ECC_Visibility,
			QueryParams
		);
		if (bBlocked)
		{
			continue;
		}

		// 4. スコア算出（視線中心への近さを優先しつつ距離で減点）
		const float Score = (ViewDot * 1000.0f) - (Distance * 0.25f);
		if (Score > BestScore)
		{
			BestScore = Score;
			BestTarget = Candidate;
		}
	}

	return BestTarget;
}

void AMyPlayerCharacter::UpdateLockOnCamera(float DeltaTime)
{
	const AActor* Target = LockedTarget.Get();
	if (!Target || Target->IsHidden() || !Controller)
	{
		ClearLockOn();
		return;
	}

	const FVector SelfLocation = GetActorLocation();
	const FVector TargetFocusLoc = GetLockedTargetFocusLocation();

	// 許容距離を超えて離れたら自動解除
	if (FVector::Dist(SelfLocation, TargetFocusLoc) > MaxLockOnDistance * 1.15f)
	{
		ClearLockOn();
		return;
	}

	// プレイヤー基準点からターゲットへの目標回転を算出し、滑らかに補間
	const FVector CameraPivotLoc = SelfLocation + FVector(0.0f, 0.0f, 60.0f);
	FRotator DesiredRot = (TargetFocusLoc - CameraPivotLoc).Rotation();
	DesiredRot.Pitch = FMath::Clamp(DesiredRot.Pitch + LockOnCameraPitchOffset, -35.0f, -10.0f);
	DesiredRot.Roll = 0.0f;

	const FRotator CurrentRot = Controller->GetControlRotation();
	const FRotator InterpRot = FMath::RInterpTo(CurrentRot, DesiredRot, DeltaTime, LockOnCameraInterpSpeed);
	Controller->SetControlRotation(InterpRot);

	// ストライフ移動が有効な場合は、待機・移動中もキャラクターをターゲット方向へ補間回転
	if (bUseStrafeMovementOnLockOn && CurrentActionState == EPlayerActionState::Idle)
	{
		const FRotator TargetYawRot(0.0f, DesiredRot.Yaw, 0.0f);
		const FRotator NewActorRot = FMath::RInterpTo(GetActorRotation(), TargetYawRot, DeltaTime, 12.0f);
		SetActorRotation(NewActorRot);
	}
}

void AMyPlayerCharacter::FaceLockedTarget()
{
	const AActor* Target = LockedTarget.Get();
	if (!Target)
	{
		return;
	}

	const FVector ToTarget2D = (Target->GetActorLocation() - GetActorLocation()).GetSafeNormal2D();
	if (!ToTarget2D.IsNearlyZero())
	{
		SetActorRotation(FRotator(0.0f, ToTarget2D.Rotation().Yaw, 0.0f));
	}
}