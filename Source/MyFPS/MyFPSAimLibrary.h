#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "MyFPSAimLibrary.generated.h"

class APawn;

UCLASS()
class MYFPS_API UMyFPSAimLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/**
	 * Returns the world point under the crosshair, tracing from whatever camera the player is looking through
	 * (first or third person). The trace starts level with the pawn so nothing between a third-person camera
	 * and the character can block it.
	 */
	UFUNCTION(BlueprintPure, Category = "MyFPS|Aim", meta = (DefaultToSelf = "Shooter"))
	static FVector GetCrosshairAimLocation(APawn* Shooter, float MaxRange = 10000.0f);
};
