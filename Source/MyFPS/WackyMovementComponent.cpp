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

	Subsystem->AddMappingContext(MappingContext, 1);

	EIC->BindAction(SprintAction, ETriggerEvent::Started, this, &UWackyMovementComponent::OnSprintPressed);
	EIC->BindAction(SprintAction, ETriggerEvent::Completed, this, &UWackyMovementComponent::OnSprintReleased);
	EIC->BindAction(CrouchAction, ETriggerEvent::Started, this, &UWackyMovementComponent::ToggleCrouch);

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

	UE_LOG(LogMyFPS, Log, TEXT("WackyMovement: crouch pressed (was crouched: %d, can crouch: %d)"),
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
	UE_LOG(LogMyFPS, Log, TEXT("WackyMovement: sprint %d, speed %.0f"), bIsSprinting ? 1 : 0, Move->MaxWalkSpeed);
}
