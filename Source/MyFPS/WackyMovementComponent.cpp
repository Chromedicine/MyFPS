#include "WackyMovementComponent.h"
#include "MyFPS.h"

#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "Engine/LocalPlayer.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "Net/UnrealNetwork.h"

UWackyMovementComponent::UWackyMovementComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = true;
	SetIsReplicatedByDefault(true);
}

void UWackyMovementComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(UWackyMovementComponent, bIsSprinting);
}

ACharacter* UWackyMovementComponent::GetCharacter() const
{
	return Cast<ACharacter>(GetOwner());
}

void UWackyMovementComponent::BeginPlay()
{
	Super::BeginPlay();

	if (ACharacter* Character = GetCharacter())
	{
		if (UCharacterMovementComponent* Move = Character->GetCharacterMovement())
		{
			BaseWalkSpeed = Move->MaxWalkSpeed;
			Move->GetNavAgentPropertiesRef().bCanCrouch = true;
			Move->MaxWalkSpeedCrouched = CrouchSpeed;
		}

		// The first-person camera rides on the arms mesh, so lowering the arms lowers the view.
		TArray<USceneComponent*> SceneComponents;
		Character->GetComponents(SceneComponents);
		for (USceneComponent* Comp : SceneComponents)
		{
			if (Comp && Comp->GetName() == TEXT("FirstPersonMesh"))
			{
				FirstPersonView = Comp;
				FirstPersonViewBaseLocation = Comp->GetRelativeLocation();
				break;
			}
		}
	}
}

void UWackyMovementComponent::UpdateCrouchView(float DeltaTime)
{
	ACharacter* Character = GetCharacter();
	if (!Character || !FirstPersonView)
	{
		return;
	}

	const float TargetDrop = Character->bIsCrouched ? CrouchViewDrop : 0.0f;
	if (FMath::IsNearlyEqual(CurrentViewDrop, TargetDrop, 0.05f))
	{
		return;
	}

	CurrentViewDrop = FMath::FInterpTo(CurrentViewDrop, TargetDrop, DeltaTime, CrouchViewInterpSpeed);
	FirstPersonView->SetRelativeLocation(FirstPersonViewBaseLocation - FVector(0.0f, 0.0f, CurrentViewDrop));
}

void UWackyMovementComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	// Input can only be bound once the character is possessed by a local player, which happens after BeginPlay.
	if (!bInputBound)
	{
		bInputBound = TrySetupInput();
	}

	// Only the local player's own view needs smoothing; stop ticking on characters someone else controls.
	ACharacter* Character = GetCharacter();
	if (Character && Character->GetController() && !Character->IsLocallyControlled())
	{
		SetComponentTickEnabled(false);
		return;
	}

	UpdateCrouchView(DeltaTime);

	// Touching the ground refills the air bounces.
	if (AirBouncesUsed > 0 && Character && Character->GetCharacterMovement() && Character->GetCharacterMovement()->IsMovingOnGround())
	{
		AirBouncesUsed = 0;
	}
}

void UWackyMovementComponent::OnJumpPressed()
{
	TryWallBounce();
}

bool UWackyMovementComponent::FindBounceWall(FVector& OutWallNormal) const
{
	ACharacter* Character = GetCharacter();
	UWorld* World = GetWorld();
	if (!Character || !World)
	{
		return false;
	}

	const float Radius = Character->GetSimpleCollisionRadius();
	const FVector Start = Character->GetActorLocation();

	// Look where we're moving first, then where we're facing, then to each side.
	FVector MoveDir = Character->GetVelocity().GetSafeNormal2D();
	const FVector Forward = Character->GetActorForwardVector().GetSafeNormal2D();
	const FVector Right = Character->GetActorRightVector().GetSafeNormal2D();
	const FVector Directions[] = {
		MoveDir, Forward, Right, -Right,
		(Forward + Right).GetSafeNormal(), (Forward - Right).GetSafeNormal() };
	const FCollisionShape Probe = FCollisionShape::MakeSphere(20.0f);

	FCollisionQueryParams Params(SCENE_QUERY_STAT(WallBounce), false, Character);
	TArray<AActor*> Attached;
	Character->GetAttachedActors(Attached, true, true);
	Params.AddIgnoredActors(Attached);

	for (const FVector& Dir : Directions)
	{
		if (Dir.IsNearlyZero())
		{
			continue;
		}

		FHitResult Hit;
		const FVector End = Start + Dir * (Radius + WallBounceReach);
		if (World->SweepSingleByChannel(Hit, Start, End, FQuat::Identity, ECC_Visibility, Probe, Params))
		{
			// Only steep surfaces count as walls, and not other characters.
			if (FMath::Abs(Hit.ImpactNormal.Z) < 0.3f && !Cast<APawn>(Hit.GetActor()))
			{
				OutWallNormal = Hit.ImpactNormal.GetSafeNormal2D();
				return true;
			}
		}
	}
	return false;
}

FVector UWackyMovementComponent::ComputeBounceVelocity(const FVector& WallNormal) const
{
	ACharacter* Character = GetCharacter();

	// Head where we were going, mirrored off the wall, with an extra push away from it.
	FVector Incoming = Character->GetVelocity().GetSafeNormal2D();
	if (Incoming.IsNearlyZero())
	{
		Incoming = Character->GetActorForwardVector().GetSafeNormal2D();
	}

	FVector Out = Incoming - 2.0f * FVector::DotProduct(Incoming, WallNormal) * WallNormal; // reflection
	Out = (Out + WallNormal * 0.6f).GetSafeNormal2D();
	if (Out.IsNearlyZero())
	{
		Out = WallNormal;
	}

	const float Speed = FMath::Max(WallBounceSpeed, Character->GetVelocity().Size2D());
	return Out * Speed + FVector(0.0f, 0.0f, WallBounceUpSpeed);
}

bool UWackyMovementComponent::TryWallBounce()
{
	ACharacter* Character = GetCharacter();
	UCharacterMovementComponent* Move = Character ? Character->GetCharacterMovement() : nullptr;
	UWorld* World = GetWorld();
	if (!Move || !World)
	{
		return false;
	}

	// Gears-style: you bounce off walls you slam into while sprinting, or while in the air.
	const bool bInAir = Move->IsFalling();
	UE_LOG(LogMyFPS, Verbose, TEXT("WackyMovement: bounce pressed (air %d, sprint %d, air bounces %d)"),
		bInAir ? 1 : 0, bIsSprinting ? 1 : 0, AirBouncesUsed);
	if (!bInAir && !bIsSprinting)
	{
		return false;
	}
	if (World->GetTimeSeconds() - LastBounceTime < WallBounceCooldown)
	{
		return false;
	}
	if (bInAir && AirBouncesUsed >= MaxAirBounces)
	{
		return false;
	}

	FVector WallNormal;
	if (!FindBounceWall(WallNormal))
	{
		UE_LOG(LogMyFPS, Verbose, TEXT("WackyMovement: no wall within reach"));
		return false;
	}

	const FVector LaunchVelocity = ComputeBounceVelocity(WallNormal);
	UE_LOG(LogMyFPS, Log, TEXT("WackyMovement: wall bounce, launch %s"), *LaunchVelocity.ToCompactString());
	LastBounceTime = World->GetTimeSeconds();
	++AirBouncesUsed;

	if (Character->bIsCrouched)
	{
		Character->UnCrouch();
	}

	// Launch right away here for snappy feel; the server does the same so everyone agrees.
	Character->LaunchCharacter(LaunchVelocity, true, true);
	if (GetOwnerRole() < ROLE_Authority)
	{
		ServerWallBounce(LaunchVelocity);
	}
	return true;
}

void UWackyMovementComponent::ServerWallBounce_Implementation(FVector_NetQuantize10 LaunchVelocity)
{
	ACharacter* Character = GetCharacter();
	if (!Character)
	{
		return;
	}

	// Don't trust absurd speeds from a client.
	const float MaxSpeed = FMath::Max(WallBounceSpeed, Character->GetCharacterMovement()->MaxWalkSpeed) * 1.5f + WallBounceUpSpeed;
	Character->LaunchCharacter(LaunchVelocity.GetClampedToMaxSize(MaxSpeed), true, true);
}

bool UWackyMovementComponent::TrySetupInput()
{
	ACharacter* Character = GetCharacter();
	if (!Character || !Character->IsLocallyControlled())
	{
		return false;
	}

	APlayerController* PC = Cast<APlayerController>(Character->GetController());
	UEnhancedInputComponent* EIC = Cast<UEnhancedInputComponent>(Character->InputComponent);
	if (!PC || !EIC)
	{
		return false;
	}

	ULocalPlayer* LocalPlayer = PC->GetLocalPlayer();
	UEnhancedInputLocalPlayerSubsystem* Subsystem = LocalPlayer ? LocalPlayer->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>() : nullptr;
	if (!Subsystem)
	{
		return false;
	}

	// Build the input actions and key mappings in code so no editor assets are needed.
	SprintAction = NewObject<UInputAction>(this, TEXT("IA_Sprint_Runtime"));
	SprintAction->ValueType = EInputActionValueType::Boolean;

	CrouchAction = NewObject<UInputAction>(this, TEXT("IA_Crouch_Runtime"));
	CrouchAction->ValueType = EInputActionValueType::Boolean;

	MappingContext = NewObject<UInputMappingContext>(this, TEXT("IMC_WackyMovement_Runtime"));
	MappingContext->MapKey(SprintAction, EKeys::LeftShift);
	MappingContext->MapKey(SprintAction, EKeys::Gamepad_LeftThumbstick);
	MappingContext->MapKey(CrouchAction, EKeys::C);
	MappingContext->MapKey(CrouchAction, EKeys::LeftControl);
	MappingContext->MapKey(CrouchAction, EKeys::Gamepad_FaceButton_Right);

	// Same button as jump: next to a wall it becomes a bounce, otherwise the normal jump happens.
	BounceAction = NewObject<UInputAction>(this, TEXT("IA_WallBounce_Runtime"));
	BounceAction->ValueType = EInputActionValueType::Boolean;
	BounceAction->bConsumeInput = false; // let the regular jump still see Space
	MappingContext->MapKey(BounceAction, EKeys::SpaceBar);
	MappingContext->MapKey(BounceAction, EKeys::Gamepad_FaceButton_Bottom);

	// High priority so the template's mappings can't swallow our keys first.
	Subsystem->AddMappingContext(MappingContext, 100);

	EIC->BindAction(SprintAction, ETriggerEvent::Started, this, &UWackyMovementComponent::OnSprintPressed);
	EIC->BindAction(SprintAction, ETriggerEvent::Completed, this, &UWackyMovementComponent::OnSprintReleased);
	EIC->BindAction(CrouchAction, ETriggerEvent::Started, this, &UWackyMovementComponent::ToggleCrouch);
	EIC->BindAction(BounceAction, ETriggerEvent::Started, this, &UWackyMovementComponent::OnJumpPressed);

	UE_LOG(LogMyFPS, Log, TEXT("WackyMovement: input bound for %s"), *Character->GetName());
	return true;
}

void UWackyMovementComponent::OnSprintPressed()
{
	ACharacter* Character = GetCharacter();
	if (Character && Character->bIsCrouched)
	{
		Character->UnCrouch(); // sprinting stands you up
	}
	SetSprinting(true);
}

void UWackyMovementComponent::OnSprintReleased()
{
	SetSprinting(false);
}

void UWackyMovementComponent::ToggleCrouch()
{
	ACharacter* Character = GetCharacter();
	if (!Character)
	{
		return;
	}

	UE_LOG(LogMyFPS, Verbose, TEXT("WackyMovement: crouch pressed (was crouched: %d, can crouch: %d)"),
		Character->bIsCrouched ? 1 : 0, Character->CanCrouch() ? 1 : 0);

	if (Character->bIsCrouched)
	{
		Character->UnCrouch();
	}
	else
	{
		SetSprinting(false);
		Character->Crouch();
	}
}

void UWackyMovementComponent::SetSprinting(bool bNewSprinting)
{
	if (bIsSprinting == bNewSprinting)
	{
		return;
	}

	bIsSprinting = bNewSprinting;
	ApplySpeed(); // apply right away on this machine so movement feels instant

	if (GetOwnerRole() < ROLE_Authority)
	{
		ServerSetSprinting(bNewSprinting);
	}
}

void UWackyMovementComponent::ServerSetSprinting_Implementation(bool bNewSprinting)
{
	bIsSprinting = bNewSprinting;
	ApplySpeed();
}

void UWackyMovementComponent::OnRep_IsSprinting()
{
	ApplySpeed();
}

void UWackyMovementComponent::ApplySpeed()
{
	ACharacter* Character = GetCharacter();
	UCharacterMovementComponent* Move = Character ? Character->GetCharacterMovement() : nullptr;
	if (!Move || BaseWalkSpeed <= 0.0f)
	{
		return;
	}

	Move->MaxWalkSpeed = bIsSprinting ? BaseWalkSpeed * SprintSpeedMultiplier : BaseWalkSpeed;
	UE_LOG(LogMyFPS, Verbose, TEXT("WackyMovement: sprint %d, speed %.0f"), bIsSprinting ? 1 : 0, Move->MaxWalkSpeed);
}
