#include "CarActor.h"

#include "CarVisualData.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "RaceUnits.h"
#include "UObject/ConstructorHelpers.h"

ACarActor::ACarActor()
{
	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);
	BodyPivot = CreateDefaultSubobject<USceneComponent>(TEXT("BodyPivot"));
	BodyPivot->SetupAttachment(Root);
	Body = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Body"));
	Body->SetupAttachment(BodyPivot);
	Cabin = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Cabin"));
	Cabin->SetupAttachment(BodyPivot);
	// Contact is simulated; colliding meshes would also block the road traces.
	Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Cabin->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	for (int32 I = 0; I < 4; ++I)
	{
		USceneComponent* Pivot = CreateDefaultSubobject<USceneComponent>(*FString::Printf(TEXT("WheelPivot%d"), I));
		Pivot->SetupAttachment(Root);
		WheelPivots.Add(Pivot);
		UStaticMeshComponent* Wheel = CreateDefaultSubobject<UStaticMeshComponent>(*FString::Printf(TEXT("Wheel%d"), I));
		Wheel->SetupAttachment(Pivot);
		Wheel->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Wheels.Add(Wheel);
	}

	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cylinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> Material(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	CubeMesh = Cube.Object;
	CylinderMesh = Cylinder.Object;
	ShapeMaterial = Material.Object;
}

void ACarActor::Setup(const UCarVisualData* Visual, const FLinearColor& Tint)
{
	auto Paint = [this](UStaticMeshComponent* Component, const FLinearColor& Color)
	{
		UMaterialInstanceDynamic* Material = UMaterialInstanceDynamic::Create(ShapeMaterial, this);
		Material->SetVectorParameterValue(TEXT("Color"), Color);
		Component->SetMaterial(0, Material);
	};

	if (Visual && Visual->BodyMesh)
	{
		Body->SetStaticMesh(Visual->BodyMesh);
		Body->SetRelativeTransform(Visual->BodyTransform);
		Cabin->SetVisibility(false);
		if (!Visual->TintParameter.IsNone())
		{
			for (int32 I = 0; I < Body->GetNumMaterials(); ++I)
			{
				if (UMaterialInstanceDynamic* Material = Body->CreateDynamicMaterialInstance(I))
				{
					Material->SetVectorParameterValue(Visual->TintParameter, Tint);
				}
			}
		}
	}
	else
	{
		Body->SetStaticMesh(CubeMesh);
		Body->SetRelativeTransform(FTransform(FRotator::ZeroRotator, FVector(0, 0, 50), FVector(4.3, 1.75, 0.5)));
		Cabin->SetStaticMesh(CubeMesh);
		Cabin->SetRelativeTransform(FTransform(FRotator::ZeroRotator, FVector(-30, 0, 92), FVector(1.9, 1.4, 0.42)));
		Paint(Body, Tint);
		Paint(Cabin, FLinearColor(0.02f, 0.025f, 0.03f));
	}

	const UCarVisualData* Defaults = GetDefault<UCarVisualData>();
	const UCarVisualData* Layout = Visual ? Visual : Defaults;
	WheelRadiusCm = FMath::Max(5.0f, Layout->WheelRadius);
	for (int32 I = 0; I < 4; ++I)
	{
		WheelPivots[I]->SetRelativeLocation(Layout->WheelPositions.IsValidIndex(I)
			? Layout->WheelPositions[I] : Defaults->WheelPositions[I]);
		if (Visual && Visual->WheelMesh)
		{
			FTransform Placement = Visual->WheelTransform;
			if (Visual->bFlipRightWheels && I % 2 == 1)
			{
				Placement = Placement * FTransform(FRotator(0.0, 180.0, 0.0));
			}
			Wheels[I]->SetStaticMesh(Visual->WheelMesh);
			Wheels[I]->SetRelativeTransform(Placement);
		}
		else
		{
			// The engine cylinder stands on Z with a 50 cm radius: lay it along Y.
			const double Scale = WheelRadiusCm / 50.0;
			Wheels[I]->SetStaticMesh(CylinderMesh);
			Wheels[I]->SetRelativeTransform(FTransform(FRotator(0.0, 0.0, 90.0), FVector::ZeroVector, FVector(Scale, Scale, 0.26)));
			Paint(Wheels[I], FLinearColor(0.015f, 0.015f, 0.015f));
		}
	}
}

void ACarActor::Show(const racecore::CarState& Car, float DeltaSeconds)
{
	// Align with the road surface while keeping the simulated heading.
	const FVector Heading(FMath::Cos(Car.Yaw), FMath::Sin(Car.Yaw), 0.0);
	const FVector Normal = FVector(Car.Nx, Car.Ny, Car.Nz).GetSafeNormal(UE_SMALL_NUMBER, FVector::UpVector);
	SetActorLocationAndRotation(RaceUnits::CarLocation(Car), FRotationMatrix::MakeFromZX(Normal, Heading).ToQuat());

	if (DeltaSeconds > UE_SMALL_NUMBER)
	{
		const double Accel = (Car.Speed - LastSpeed) / DeltaSeconds;
		LastSpeed = Car.Speed;
		const double SpeedAmount = FMath::Clamp(Car.Speed / 50.0, 0.0, 1.0);
		const double WantedLean = -SpeedAmount * (Car.Steer * 2.5 + Car.DriftDir * 1.5);
		Lean = FMath::FInterpTo(Lean, WantedLean, DeltaSeconds, 6.0f);
		Squat = FMath::FInterpTo(Squat, FMath::Clamp(Accel * 0.12, -2.5, 2.0), DeltaSeconds, 6.0f);
	}
	BodyPivot->SetRelativeRotation(FRotator(Squat, 0.0, Lean));

	// Forward rolling is negative pitch.
	const double RadiansPerSecond = Car.Speed * RaceUnits::CmPerMetre / WheelRadiusCm;
	WheelSpin = FMath::Fmod(WheelSpin - FMath::RadiansToDegrees(RadiansPerSecond) * DeltaSeconds, 360.0);
	// Front wheels point along the direction of travel in a slide.
	const double SteerAngle = Car.DriftDir != 0
		? FMath::Clamp(-FMath::RadiansToDegrees(Car.Slip()), -35.0, 35.0)
		: Car.Steer * 22.0;
	for (int32 I = 0; I < 4; ++I)
	{
		const FQuat Spin = FRotator(WheelSpin, 0.0, 0.0).Quaternion();
		const FQuat Turn = FRotator(0.0, I < 2 ? SteerAngle : 0.0, 0.0).Quaternion();
		WheelPivots[I]->SetRelativeRotation(Turn * Spin);
	}
}
