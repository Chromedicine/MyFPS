#include "MyFPSAimLibrary.h"

#include "Engine/World.h"
#include "GameFramework/Controller.h"
#include "GameFramework/Pawn.h"

FVector UMyFPSAimLibrary::GetCrosshairAimLocation(APawn* Shooter, float MaxRange)
{
	if (!Shooter)
	{
		return FVector::ZeroVector;
	}

	FVector ViewLocation;
	FRotator ViewRotation;
	if (AController* Controller = Shooter->GetController())
	{
		// For players this is the active camera (first or third person); for AI it is the eyes.
		Controller->GetPlayerViewPoint(ViewLocation, ViewRotation);
	}
	else
	{
		Shooter->GetActorEyesViewPoint(ViewLocation, ViewRotation);
	}

	const FVector Direction = ViewRotation.Vector();

	// Skip the stretch between a third-person camera and the character.
	const float DistanceToPawn = FMath::Max(0.0f, FVector::DotProduct(Shooter->GetActorLocation() - ViewLocation, Direction));
	const FVector TraceStart = ViewLocation + Direction * DistanceToPawn;
	const FVector TraceEnd = ViewLocation + Direction * MaxRange;

	UWorld* World = Shooter->GetWorld();
	if (!World)
	{
		return TraceEnd;
	}

	FCollisionQueryParams Params(SCENE_QUERY_STAT(MyFPSCrosshairAim), true, Shooter);
	TArray<AActor*> Attached;
	Shooter->GetAttachedActors(Attached, true, true);
	Params.AddIgnoredActors(Attached);

	FHitResult Hit;
	if (World->LineTraceSingleByChannel(Hit, TraceStart, TraceEnd, ECC_Visibility, Params))
	{
		return Hit.ImpactPoint;
	}
	return TraceEnd;
}
