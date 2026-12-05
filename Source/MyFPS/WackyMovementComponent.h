#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "WackyMovementComponent.generated.h"

class ACharacter;
class UInputAction;
class UInputMappingContext;

/**
 * Add to any Character to give it sprint (hold Left Shift), crouch (toggle with C or Left Ctrl)
 * and wall bounce (press Space while sprinting or jumping into a wall).
 * Sets up its own input, so no input assets are needed. Works in multiplayer.
 */
UCLASS(ClassGroup = (MyFPS), meta = (BlueprintSpawnableComponent))
class MYFPS_API UWackyMovementComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UWackyMovementComponent();

	/** Walk speed is multiplied by this while sprinting. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Sprint", meta = (ClampMin = "1.0"))
	float SprintSpeedMultiplier = 1.6f;

	/** Walk speed while crouched. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Crouch", meta = (ClampMin = "50.0"))
	float CrouchSpeed = 250.0f;

	/** How far the first-person view (camera + arms) drops when crouched. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Crouch", meta = (ClampMin = "0.0"))
	float CrouchViewDrop = 45.0f;

	/** How quickly the view slides down/up when crouching. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Crouch", meta = (ClampMin = "1.0"))
	float CrouchViewInterpSpeed = 12.0f;

	/** How far past the capsule a wall can be and still be bounced off. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wall Bounce", meta = (ClampMin = "0.0"))
	float WallBounceReach = 100.0f;

	/** Sideways launch speed of a wall bounce. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wall Bounce", meta = (ClampMin = "0.0"))
	float WallBounceSpeed = 1100.0f;

	/** Upward launch speed of a wall bounce. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wall Bounce", meta = (ClampMin = "0.0"))
	float WallBounceUpSpeed = 450.0f;

	/** How many bounces you can chain before touching the ground again. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wall Bounce", meta = (ClampMin = "1"))
	int32 MaxAirBounces = 3;

	/** Seconds between bounces. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wall Bounce", meta = (ClampMin = "0.0"))
	float WallBounceCooldown = 0.25f;

	/** Bounce off a nearby wall if possible (sprinting or in the air). Returns true if it bounced. */
	UFUNCTION(BlueprintCallable, Category = "Wall Bounce")
	bool TryWallBounce();

	UFUNCTION(BlueprintPure, Category = "Sprint")
	bool IsSprinting() const { return bIsSprinting; }

	UFUNCTION(BlueprintCallable, Category = "Sprint")
	void SetSprinting(bool bNewSprinting);

	UFUNCTION(BlueprintCallable, Category = "Crouch")
	void ToggleCrouch();

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

protected:
	virtual void BeginPlay() override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

private:
	/** Binds keys once the owning character has a local player controller. Returns true when done. */
	bool TrySetupInput();

	void OnSprintPressed();
	void OnSprintReleased();
	void ApplySpeed();

	UFUNCTION(Server, Reliable)
	void ServerSetSprinting(bool bNewSprinting);

	UFUNCTION(Server, Reliable)
	void ServerWallBounce(FVector_NetQuantize10 LaunchVelocity);

	void OnJumpPressed();

	/** Finds a wall within reach; fills the wall's normal. */
	bool FindBounceWall(FVector& OutWallNormal) const;

	/** Works out the launch velocity for a bounce off a wall with this normal. */
	FVector ComputeBounceVelocity(const FVector& WallNormal) const;

	int32 AirBouncesUsed = 0;
	float LastBounceTime = -1000.0f;

	UFUNCTION()
	void OnRep_IsSprinting();

	ACharacter* GetCharacter() const;

	UPROPERTY(ReplicatedUsing = OnRep_IsSprinting)
	bool bIsSprinting = false;

	/** Slides the first-person arms (and the camera attached to them) toward the crouched/standing height. */
	void UpdateCrouchView(float DeltaTime);

	float BaseWalkSpeed = 0.0f;
	bool bInputBound = false;

	UPROPERTY(Transient)
	TObjectPtr<USceneComponent> FirstPersonView;

	FVector FirstPersonViewBaseLocation = FVector::ZeroVector;
	float CurrentViewDrop = 0.0f;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> SprintAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> CrouchAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> BounceAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputMappingContext> MappingContext;
};
