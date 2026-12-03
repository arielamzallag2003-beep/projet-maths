#include "Geom3DViewer.h"
#include "GeomCanvas.h"
#include "Maths_T1.h"

#include "Camera/CameraComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Canvas.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformTime.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ProceduralMeshComponent.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	const TCHAR* FaceTint = TEXT("#8FA8FF");
	const TCHAR* EdgeTint = TEXT("#D6E0FF");
	const TCHAR* HullTint = TEXT("#FFB547");
	const TCHAR* PointTint = TEXT("#EEF3F9");
	const TCHAR* NormalTint = TEXT("#4FD1C5");

	constexpr float FieldOfView = 50.f;
	constexpr float SpinSpeed = 12.f;
	constexpr double SamePoint = 0.01;

	// Textures importées dans le Content Browser, et matériau qui les applique (paramètre « Texture »)
	const TCHAR* TextureFolder = TEXT("/Game/UI/Textures/");
	const TCHAR* TextureMaterialName = TEXT("M_HullTexture");

	// Une répétition de la texture tous les 5 m sur chaque face
	constexpr double TextureTile = 500.0;

	// Taille des tétraèdres du calque « cells », par rapport à leur taille réelle
	constexpr double CellShrink = 0.8;

	FString JsonNum(double V, int32& NonFinite)
	{
		if (!FMath::IsFinite(V))
		{
			++NonFinite;
			return TEXT("0");
		}
		return FString::Printf(TEXT("%.2f"), V);
	}

	/** Cylindre ou cône des formes de base (100 cm de haut, 100 cm de diamètre) posé de A vers B. */
	FTransform Segment(const FVector& A, const FVector& B, float Radius)
	{
		const FVector Axis = B - A;
		const double Length = Axis.Size();
		const FQuat Rotation = Length > UE_SMALL_NUMBER ? FRotationMatrix::MakeFromZ(Axis / Length).ToQuat() : FQuat::Identity;
		return FTransform(Rotation, (A + B) * 0.5, FVector(Radius / 50.0, Radius / 50.0, Length / 100.0));
	}
}

AGeom3DViewer::AGeom3DViewer()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;

	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent->SetMobility(EComponentMobility::Movable);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> SphereMesh(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderMesh(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> ConeMesh(TEXT("/Engine/BasicShapes/Cone.Cone"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> PlaneMesh(TEXT("/Engine/BasicShapes/Plane.Plane"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> ShapeMaterialAsset(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> GridMaterialAsset(TEXT("/Engine/EngineMaterials/WorldGridMaterial.WorldGridMaterial"));
	ShapeMaterial = ShapeMaterialAsset.Object;
	GridMaterial = GridMaterialAsset.Object;

	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
	Camera->SetupAttachment(RootComponent);
	Camera->ProjectionMode = ECameraProjectionMode::Perspective;
	Camera->FieldOfView = FieldOfView;
	Camera->bConstrainAspectRatio = false;
	FPostProcessSettings& PP = Camera->PostProcessSettings;
	PP.bOverride_AutoExposureMinBrightness = true;
	PP.AutoExposureMinBrightness = 1.f;
	PP.bOverride_AutoExposureMaxBrightness = true;
	PP.AutoExposureMaxBrightness = 1.f;
	PP.bOverride_BloomIntensity = true;
	PP.BloomIntensity = 0.2f;
	// Pas d'effets temporels pendant l'orbite : flou de mouvement, éclairage global et reflets de Lumen
	PP.bOverride_MotionBlurAmount = true;
	PP.MotionBlurAmount = 0.f;
	PP.bOverride_DynamicGlobalIlluminationMethod = true;
	PP.DynamicGlobalIlluminationMethod = EDynamicGlobalIlluminationMethod::None;
	PP.bOverride_ReflectionMethod = true;
	PP.ReflectionMethod = EReflectionMethod::None;
	Camera->PostProcessBlendWeight = 1.f;

	HullMesh = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("HullMesh"));
	HullMesh->SetupAttachment(RootComponent);
	HullMesh->SetMobility(EComponentMobility::Movable);
	HullMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	HullMesh->bUseAsyncCooking = true;

	auto MakeInstances = [this](const TCHAR* Name, UStaticMesh* Mesh, bool bShadow)
	{
		UInstancedStaticMeshComponent* Instances = CreateDefaultSubobject<UInstancedStaticMeshComponent>(Name);
		Instances->SetupAttachment(RootComponent);
		Instances->SetMobility(EComponentMobility::Movable);
		Instances->SetStaticMesh(Mesh);
		Instances->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Instances->SetCastShadow(bShadow);
		return Instances;
	};
	InnerPoints = MakeInstances(TEXT("InnerPoints"), SphereMesh.Object, true);
	HullPoints = MakeInstances(TEXT("HullPoints"), SphereMesh.Object, true);
	EdgeTubes = MakeInstances(TEXT("EdgeTubes"), CylinderMesh.Object, true);
	NormalShafts = MakeInstances(TEXT("NormalShafts"), CylinderMesh.Object, false);
	NormalTips = MakeInstances(TEXT("NormalTips"), ConeMesh.Object, false);

	Ground = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Ground"));
	Ground->SetupAttachment(RootComponent);
	Ground->SetMobility(EComponentMobility::Movable);
	Ground->SetStaticMesh(PlaneMesh.Object);
	Ground->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Ground->SetCastShadow(false);

	// Une seule lumière principale (ombres, brouillard, translucide) : priorité de la clé au-dessus des deux autres
	auto MakeLight = [this](const TCHAR* Name, const FRotator& Direction, float Lux, const FLinearColor& Color, bool bMain)
	{
		UDirectionalLightComponent* Light = CreateDefaultSubobject<UDirectionalLightComponent>(Name);
		Light->SetupAttachment(RootComponent);
		Light->SetMobility(EComponentMobility::Movable);
		Light->SetRelativeRotation(Direction);
		Light->SetIntensity(Lux);
		Light->SetLightColor(Color);
		Light->SetCastShadows(bMain);
		Light->ForwardShadingPriority = bMain ? 1 : 0;
		return Light;
	};
	KeyLight = MakeLight(TEXT("KeyLight"), FRotator(-52.f, 35.f, 0.f), 6.f, FLinearColor(1.f, 0.96f, 0.9f), true);
	FillLight = MakeLight(TEXT("FillLight"), FRotator(-18.f, 215.f, 0.f), 2.4f, FLinearColor(0.72f, 0.8f, 1.f), false);
	RimLight = MakeLight(TEXT("RimLight"), FRotator(40.f, 125.f, 0.f), 1.2f, FLinearColor(0.85f, 0.88f, 1.f), false);

	Layers.Add(TEXT("faces"), true);
	Layers.Add(TEXT("wire"), true);
	Layers.Add(TEXT("normals"), false);
	Layers.Add(TEXT("labels"), true);
	Layers.Add(TEXT("ground"), true);
	Layers.Add(TEXT("texture"), false);
	Layers.Add(TEXT("spin"), false);
	Layers.Add(TEXT("cells"), true);
}

void AGeom3DViewer::BeginPlay()
{
	Super::BeginPlay();
	SetActorLocationAndRotation(FVector::ZeroVector, FRotator::ZeroRotator);

	FaceColor = MakeColor(FaceTint);
	InnerPoints->SetMaterial(0, MakeColor(PointTint));
	HullPoints->SetMaterial(0, MakeColor(HullTint));
	EdgeTubes->SetMaterial(0, MakeColor(EdgeTint));
	UMaterialInstanceDynamic* NormalColor = MakeColor(NormalTint);
	NormalShafts->SetMaterial(0, NormalColor);
	NormalTips->SetMaterial(0, NormalColor);
	if (GridMaterial)
	{
		Ground->SetMaterial(0, GridMaterial);
	}

	bAvailable = GeomHull3DCall::IsAvailable();
	SetShown(false);
	UpdateCamera();
}

void AGeom3DViewer::EndPlay(const EEndPlayReason::Type Reason)
{
	if (bShown)
	{
		SetShown(false);
	}
	Super::EndPlay(Reason);
}

UMaterialInstanceDynamic* AGeom3DViewer::MakeColor(const TCHAR* Hex)
{
	if (!ShapeMaterial)
	{
		return nullptr;
	}
	UMaterialInstanceDynamic* Material = UMaterialInstanceDynamic::Create(ShapeMaterial, this);
	Material->SetVectorParameterValue(TEXT("Color"), FGeomCanvas::Hex(Hex));
	return Material;
}

void AGeom3DViewer::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (IsLayerOn(TEXT("spin")) && DragId == INDEX_NONE)
	{
		Yaw += SpinSpeed * DeltaSeconds;
	}
	UpdateCamera();
}

void AGeom3DViewer::SetShown(bool bShow)
{
	// TSR laisse des traînées derrière les arêtes claires quand la caméra tourne : FXAA le temps de la vue 3D
	if (IConsoleVariable* AntiAliasing = IConsoleManager::Get().FindConsoleVariable(TEXT("r.AntiAliasingMethod")))
	{
		if (bShow && SavedAntiAliasing == INDEX_NONE)
		{
			SavedAntiAliasing = AntiAliasing->GetInt();
			AntiAliasing->Set(1, ECVF_SetByCode);
		}
		else if (!bShow && SavedAntiAliasing != INDEX_NONE)
		{
			AntiAliasing->Set(SavedAntiAliasing, ECVF_SetByCode);
			SavedAntiAliasing = INDEX_NONE;
		}
	}
	bShown = bShow;
	SetActorHiddenInGame(!bShow);
	SetActorTickEnabled(bShow);
	ApplyVisibility();
}

bool AGeom3DViewer::IsLayerOn(const FString& Name) const
{
	const bool* Value = Layers.Find(Name);
	return Value && *Value;
}

void AGeom3DViewer::ApplyVisibility()
{
	HullMesh->SetVisibility(bShown && IsLayerOn(TEXT("faces")));
	EdgeTubes->SetVisibility(bShown && IsLayerOn(TEXT("wire")));
	NormalShafts->SetVisibility(bShown && IsLayerOn(TEXT("normals")));
	NormalTips->SetVisibility(bShown && IsLayerOn(TEXT("normals")));
	Ground->SetVisibility(bShown && IsLayerOn(TEXT("ground")));
	InnerPoints->SetVisibility(bShown);
	HullPoints->SetVisibility(bShown);
	KeyLight->SetVisibility(bShown);
	FillLight->SetVisibility(bShown);
	RimLight->SetVisibility(bShown);

	UMaterialInterface* Textured = TexturedFaces ? static_cast<UMaterialInterface*>(TexturedFaces.Get()) : GridMaterial.Get();
	UMaterialInterface* Surface = IsLayerOn(TEXT("texture")) && Textured ? Textured : FaceColor.Get();
	if (Surface)
	{
		for (int32 Section = 0; Section < HullMesh->GetNumSections(); ++Section)
		{
			HullMesh->SetMaterial(Section, Surface);
		}
	}
}

// ---------------------------------------------------------------- Points

int32 AGeom3DViewer::AddPoint(const FVector& P)
{
	const int32 Id = NextId++;
	Points.Add(P);
	PointIds.Add(Id);
	OnPointsChanged.Broadcast();
	Recompute();
	return Id;
}

void AGeom3DViewer::RemovePoint(int32 Id)
{
	const int32 Index = PointIds.IndexOfByKey(Id);
	if (Index == INDEX_NONE)
	{
		return;
	}
	Points.RemoveAt(Index);
	PointIds.RemoveAt(Index);
	if (HoverId == Id) HoverId = INDEX_NONE;
	if (DragId == Id) DragId = INDEX_NONE;
	OnPointsChanged.Broadcast();
	Recompute();
}

void AGeom3DViewer::MovePoint(int32 Id, const FVector& P, bool bRecompute)
{
	const int32 Index = PointIds.IndexOfByKey(Id);
	if (Index == INDEX_NONE)
	{
		return;
	}
	const bool bMoved = !Points[Index].Equals(P, SamePoint);
	Points[Index] = P;
	if (bRecompute && (bMoved || bPendingMove))
	{
		bPendingMove = false;
		OnPointsChanged.Broadcast();
		Recompute();
	}
	else if (bMoved)
	{
		bPendingMove = true;
		UpdatePointsMarkers(PointRadiusOf(SceneRadiusOnly()));
	}
}

void AGeom3DViewer::SetAllPoints(const TArray<int32>& Ids, const TArray<FVector>& Positions)
{
	Points.Reset();
	PointIds.Reset();
	NextId = 1;
	for (int32 i = 0; i < Positions.Num(); ++i)
	{
		const int32 Id = Ids.IsValidIndex(i) && Ids[i] > 0 ? Ids[i] : NextId;
		Points.Add(Positions[i]);
		PointIds.Add(Id);
		NextId = FMath::Max(NextId, Id + 1);
	}
	HoverId = INDEX_NONE;
	DragId = INDEX_NONE;
	bGroundPlaced = false;
	OnPointsChanged.Broadcast();
	Recompute();
}

bool AGeom3DViewer::GetPoint(int32 Id, FVector& Out) const
{
	const int32 Index = PointIds.IndexOfByKey(Id);
	if (Index == INDEX_NONE)
	{
		return false;
	}
	Out = Points[Index];
	return true;
}

// ---------------------------------------------------------------- Calcul

void AGeom3DViewer::SetResolveCoplanar(bool bEnabled)
{
	if (bResolveCoplanar == bEnabled)
	{
		return;
	}
	bResolveCoplanar = bEnabled;
	Recompute();
}

void AGeom3DViewer::SetTetrahedraMode(bool bEnabled)
{
	if (bTetrahedra == bEnabled)
	{
		return;
	}
	bTetrahedra = bEnabled;
	Recompute();
}

void AGeom3DViewer::SetTexture(const FString& Name)
{
	TexturedFaces = nullptr;
	if (Name != TEXT("grille"))
	{
		if (!TextureMaterial)
		{
			TextureMaterial = LoadObject<UMaterialInterface>(nullptr, *FString::Printf(TEXT("%s%s.%s"), TextureFolder, TextureMaterialName, TextureMaterialName));
		}
		UTexture2D* Texture = LoadObject<UTexture2D>(nullptr, *FString::Printf(TEXT("%s%s.%s"), TextureFolder, *Name, *Name));
		if (TextureMaterial && Texture)
		{
			TexturedFaces = UMaterialInstanceDynamic::Create(TextureMaterial, this);
			TexturedFaces->SetTextureParameterValue(TEXT("Texture"), Texture);
		}
		else
		{
			UE_LOG(LogMaths_T1, Warning, TEXT("Texture %s ou matériau %s introuvable dans %s : grille utilisée."), *Name, TextureMaterialName, TextureFolder);
		}
	}
	ApplyVisibility();
}

void AGeom3DViewer::SetLayer(const FString& Name, bool bVisible)
{
	const bool bChanged = IsLayerOn(Name) != bVisible;
	Layers.FindOrAdd(Name) = bVisible;
	if (bChanged && bTetrahedra && Name == TEXT("cells"))
	{
		Rebuild();
	}
	ApplyVisibility();
}

void AGeom3DViewer::Recompute()
{
	Hull = FGeomHull3DOutput();
	Tetrahedra.Reset();
	SkippedPoints = 0;
	HullPointIds.Reset();
	LastMs = 0.0;

	if (bTetrahedra)
	{
		RunTetrahedra();
	}
	else
	{
		RunHull();
	}

	TSet<int32> Used;
	for (const FIntVector& Face : Hull.Faces)
	{
		Used.Add(Face.X);
		Used.Add(Face.Y);
		Used.Add(Face.Z);
	}
	for (int32 i = 0; i < Points.Num(); ++i)
	{
		for (const int32 V : Used)
		{
			if (Points[i].Equals(Hull.Vertices[V], SamePoint))
			{
				HullPointIds.Add(PointIds[i]);
				break;
			}
		}
	}

	++ResultSeq;
	Rebuild();
	OnResultChanged.Broadcast();
}

void AGeom3DViewer::RunHull()
{
	bAvailable = GeomHull3DCall::IsAvailable();
	if (bAvailable && Points.Num() >= 4)
	{
		GeomHull3DCall::Run(Points, bResolveCoplanar, Hull, LastMs);
	}
}

void AGeom3DViewer::RunTetrahedra()
{
	bAvailable = true;
	if (Points.Num() < 4)
	{
		return;
	}

	const double Start = FPlatformTime::Seconds();
	GetMutableDefault<UDelaunay3D>()->ComputeDelaunay3D(Points, Hull.Vertices, Tetrahedra, Hull.Faces, SkippedPoints);
	LastMs = (FPlatformTime::Seconds() - Start) * 1000.0;

	TSet<TPair<int32, int32>> Edges;
	for (const FTetrahedron3D& Tetra : Tetrahedra)
	{
		for (int32 a = 0; a < 4; ++a)
		{
			for (int32 b = a + 1; b < 4; ++b)
			{
				Edges.Add(TPair<int32, int32>(FMath::Min(Tetra.VertexIDs[a], Tetra.VertexIDs[b]), FMath::Max(Tetra.VertexIDs[a], Tetra.VertexIDs[b])));
			}
		}
	}
	Hull.EdgeCount = Edges.Num();
}

FVector AGeom3DViewer::TetraCorner(const FTetrahedron3D& Tetra, int32 K) const
{
	const FVector Corner = ToWorld(Hull.Vertices[Tetra.VertexIDs[K]]);
	if (!IsLayerOn(TEXT("cells")))
	{
		return Corner;
	}
	FVector Center = FVector::ZeroVector;
	for (const int32 Id : Tetra.VertexIDs)
	{
		Center += ToWorld(Hull.Vertices[Id]) * 0.25;
	}
	return FMath::Lerp(Center, Corner, CellShrink);
}

// ---------------------------------------------------------------- Rendu

float AGeom3DViewer::SceneRadiusOnly() const
{
	FVector Center;
	return SceneRadius(Center);
}

float AGeom3DViewer::SceneRadius(FVector& OutCenter) const
{
	OutCenter = FVector::ZeroVector;
	if (Points.Num() == 0)
	{
		return 1000.f;
	}
	FBox Box(ForceInit);
	for (const FVector& P : Points)
	{
		Box += ToWorld(P);
	}
	OutCenter = Box.GetCenter();
	float Radius = 0.f;
	for (const FVector& P : Points)
	{
		Radius = FMath::Max(Radius, static_cast<float>(FVector::Dist(ToWorld(P), OutCenter)));
	}
	return FMath::Max(Radius, 100.f);
}

void AGeom3DViewer::Rebuild()
{
	FVector Center;
	const float Radius = SceneRadius(Center);
	const float PointRadius = PointRadiusOf(Radius);

	BuildFaces();
	BuildEdges(PointRadius * 0.32f);
	BuildNormals(Radius * 0.12f, PointRadius * 0.22f);
	UpdatePointsMarkers(PointRadius);

	double MinZ = Center.Z;
	for (const FVector& P : Points)
	{
		MinZ = FMath::Min(MinZ, ToWorld(P).Z);
	}
	// Le sol se place pour un nouveau nuage, puis ne bouge plus, sauf pour rester sous un point qu'on descend
	if (!bGroundPlaced || MinZ < Ground->GetComponentLocation().Z)
	{
		bGroundPlaced = true;
		const double GroundSize = Radius * 7.0;
		Ground->SetWorldLocation(FVector(Center.X, Center.Y, MinZ - Radius * 0.18));
		Ground->SetWorldScale3D(FVector(GroundSize / 100.0, GroundSize / 100.0, 1.0));
	}

	ApplyVisibility();
}

float AGeom3DViewer::PointRadiusOf(float SceneRadiusCm)
{
	return FMath::Clamp(SceneRadiusCm * 0.012f, 1.5f, 80.f);
}

void AGeom3DViewer::BuildFaces()
{
	HullMesh->ClearAllMeshSections();

	// Triangles à dessiner, chacun avec un point intérieur pour orienter sa normale
	struct FDrawTriangle
	{
		FVector A, B, C, Inside;
	};
	TArray<FDrawTriangle> Triangles;

	if (bTetrahedra && IsLayerOn(TEXT("cells")))
	{
		for (const FTetrahedron3D& Tetra : Tetrahedra)
		{
			FVector Corners[4];
			FVector Center = FVector::ZeroVector;
			for (int32 k = 0; k < 4; ++k)
			{
				Corners[k] = TetraCorner(Tetra, k);
				Center += Corners[k] * 0.25;
			}
			for (int32 Skip = 0; Skip < 4; ++Skip)
			{
				const int32 I0 = Skip == 0 ? 1 : 0;
				const int32 I1 = Skip <= 1 ? 2 : 1;
				const int32 I2 = Skip <= 2 ? 3 : 2;
				Triangles.Add({ Corners[I0], Corners[I1], Corners[I2], Center });
			}
		}
	}
	else
	{
		FVector Inside = FVector::ZeroVector;
		for (const FVector& V : Hull.Vertices)
		{
			Inside += ToWorld(V) / Hull.Vertices.Num();
		}
		for (const FIntVector& Face : Hull.Faces)
		{
			Triangles.Add({ ToWorld(Hull.Vertices[Face.X]), ToWorld(Hull.Vertices[Face.Y]), ToWorld(Hull.Vertices[Face.Z]), Inside });
		}
	}
	if (Triangles.Num() == 0)
	{
		return;
	}

	// Chaque face émise dans les deux sens avec la normale extérieure : visible et bien éclairée des deux côtés
	TArray<FVector> Positions, Normals;
	TArray<FVector2D> UVs;
	TArray<FProcMeshTangent> Tangents;
	TArray<int32> Outer, Inner;
	const int32 Count = Triangles.Num();
	Positions.Reserve(Count * 3);
	Normals.Reserve(Count * 3);
	UVs.Reserve(Count * 3);
	Tangents.Reserve(Count * 3);
	Outer.Reserve(Count * 3);
	Inner.Reserve(Count * 3);

	for (const FDrawTriangle& Triangle : Triangles)
	{
		const FVector& A = Triangle.A;
		const FVector& B = Triangle.B;
		const FVector& C = Triangle.C;
		FVector Normal = FVector::CrossProduct(B - A, C - A);
		if (Normal.IsNearlyZero())
		{
			continue;
		}
		Normal.Normalize();
		if (FVector::DotProduct(Normal, A - Triangle.Inside) < 0.0)
		{
			Normal = -Normal;
		}
		const FVector U = (B - A).GetSafeNormal();
		const FVector V = FVector::CrossProduct(Normal, U);

		const int32 Base = Positions.Num();
		for (const FVector& P : { A, B, C })
		{
			Positions.Add(P);
			Normals.Add(Normal);
			UVs.Emplace(FVector::DotProduct(P - A, U) / TextureTile, FVector::DotProduct(P - A, V) / TextureTile);
			Tangents.Emplace(U, false);
		}
		const bool bOutwardOrder = FVector::DotProduct(FVector::CrossProduct(B - A, C - A), Normal) > 0.0;
		Outer.Append(bOutwardOrder ? TArray<int32>{ Base, Base + 1, Base + 2 } : TArray<int32>{ Base, Base + 2, Base + 1 });
		Inner.Append(bOutwardOrder ? TArray<int32>{ Base, Base + 2, Base + 1 } : TArray<int32>{ Base, Base + 1, Base + 2 });
	}

	const TArray<FLinearColor> NoColors;
	HullMesh->CreateMeshSection_LinearColor(0, Positions, Outer, Normals, UVs, NoColors, Tangents, false);
	HullMesh->CreateMeshSection_LinearColor(1, Positions, Inner, Normals, UVs, NoColors, Tangents, false);
}

void AGeom3DViewer::BuildEdges(float Radius)
{
	EdgeTubes->ClearInstances();
	if (bTetrahedra)
	{
		// Toutes les arêtes, intérieures comprises ; rétrécies avec leur tétraèdre quand « cells » est actif
		const bool bCells = IsLayerOn(TEXT("cells"));
		TSet<TPair<int32, int32>> Seen;
		for (const FTetrahedron3D& Tetra : Tetrahedra)
		{
			for (int32 a = 0; a < 4; ++a)
			{
				for (int32 b = a + 1; b < 4; ++b)
				{
					const TPair<int32, int32> Key(FMath::Min(Tetra.VertexIDs[a], Tetra.VertexIDs[b]), FMath::Max(Tetra.VertexIDs[a], Tetra.VertexIDs[b]));
					if (!bCells && Seen.Contains(Key))
					{
						continue;
					}
					Seen.Add(Key);
					EdgeTubes->AddInstance(Segment(TetraCorner(Tetra, a), TetraCorner(Tetra, b), Radius), true);
				}
			}
		}
		return;
	}

	TSet<TPair<int32, int32>> Done;
	for (const FIntVector& Face : Hull.Faces)
	{
		const int32 Corners[3] = { Face.X, Face.Y, Face.Z };
		for (int32 k = 0; k < 3; ++k)
		{
			const int32 A = FMath::Min(Corners[k], Corners[(k + 1) % 3]);
			const int32 B = FMath::Max(Corners[k], Corners[(k + 1) % 3]);
			if (Done.Contains(TPair<int32, int32>(A, B)))
			{
				continue;
			}
			Done.Add(TPair<int32, int32>(A, B));
			EdgeTubes->AddInstance(Segment(ToWorld(Hull.Vertices[A]), ToWorld(Hull.Vertices[B]), Radius), true);
		}
	}
}

void AGeom3DViewer::BuildNormals(float Length, float Radius)
{
	NormalShafts->ClearInstances();
	NormalTips->ClearInstances();
	FVector Inside = FVector::ZeroVector;
	for (const FVector& V : Hull.Vertices)
	{
		Inside += ToWorld(V) / FMath::Max(1, Hull.Vertices.Num());
	}
	for (const FIntVector& Face : Hull.Faces)
	{
		const FVector A = ToWorld(Hull.Vertices[Face.X]);
		const FVector B = ToWorld(Hull.Vertices[Face.Y]);
		const FVector C = ToWorld(Hull.Vertices[Face.Z]);
		FVector Normal = FVector::CrossProduct(B - A, C - A).GetSafeNormal();
		if (Normal.IsNearlyZero())
		{
			continue;
		}
		if (FVector::DotProduct(Normal, A - Inside) < 0.0)
		{
			Normal = -Normal;
		}
		const FVector From = (A + B + C) / 3.0;
		const FVector Neck = From + Normal * Length * 0.75;
		NormalShafts->AddInstance(Segment(From, Neck, Radius), true);
		NormalTips->AddInstance(Segment(Neck, From + Normal * Length, Radius * 2.6f), true);
	}
}

void AGeom3DViewer::UpdatePointsMarkers(float Radius)
{
	InnerPoints->ClearInstances();
	HullPoints->ClearInstances();
	const FVector Scale(Radius / 50.0);
	for (int32 i = 0; i < Points.Num(); ++i)
	{
		const FTransform Marker(FQuat::Identity, ToWorld(Points[i]), Scale);
		(HullPointIds.Contains(PointIds[i]) ? HullPoints : InnerPoints)->AddInstance(Marker, true);
	}
}

// ---------------------------------------------------------------- Caméra

void AGeom3DViewer::SetViewport(const FVector2D& Size, float PanelWidthPx)
{
	if (Size.X > 0.0 && Size.Y > 0.0)
	{
		ViewportSize = Size;
	}
	PanelPx = PanelWidthPx;
}

void AGeom3DViewer::UpdateCamera()
{
	const FRotator Rotation(Pitch, Yaw, 0.f);
	const FRotationMatrix Axes(Rotation);
	const FVector Forward = Axes.GetUnitAxis(EAxis::X);
	const FVector Right = Axes.GetUnitAxis(EAxis::Y);

	// Décalage vers la gauche : le centre de la vue tombe au milieu de la zone libre à droite du panneau
	const double HalfWidth = Distance * FMath::Tan(FMath::DegreesToRadians(FieldOfView * 0.5));
	const double Shift = ViewportSize.X > 0.0 ? PanelPx / ViewportSize.X * HalfWidth : 0.0;
	Camera->SetWorldLocationAndRotation(Target - Forward * Distance - Right * Shift, Rotation);

	// La lumière d'appoint suit la caméra : une face tournée vers l'écran n'est jamais noire
	FillLight->SetWorldRotation(Rotation + FRotator(-15.f, 25.f, 0.f));
}

void AGeom3DViewer::Orbit(const FVector2D& DeltaPixels)
{
	Yaw += DeltaPixels.X * 0.3f;
	Pitch = FMath::Clamp(Pitch - static_cast<float>(DeltaPixels.Y) * 0.3f, -85.f, 85.f);
	UpdateCamera();
}

void AGeom3DViewer::Pan(const FVector2D& DeltaPixels)
{
	const FRotationMatrix Axes(FRotator(Pitch, Yaw, 0.f));
	const double CmPerPixel = 2.0 * Distance * FMath::Tan(FMath::DegreesToRadians(FieldOfView * 0.5)) / FMath::Max(1.0, ViewportSize.X);
	Target += (-Axes.GetUnitAxis(EAxis::Y) * DeltaPixels.X + Axes.GetUnitAxis(EAxis::Z) * DeltaPixels.Y) * CmPerPixel;
	UpdateCamera();
}

void AGeom3DViewer::Zoom(float Factor)
{
	Distance = FMath::Clamp(Distance * Factor, 300.f, 200000.f);
	UpdateCamera();
}

void AGeom3DViewer::FrameAll()
{
	FVector Center;
	const float Radius = SceneRadius(Center);
	Target = Center;

	const double TanHalfX = FMath::Tan(FMath::DegreesToRadians(FieldOfView * 0.5));
	const double Free = FMath::Max(200.0, ViewportSize.X - PanelPx);
	const double HalfX = FMath::Atan(TanHalfX * Free / ViewportSize.X);
	const double HalfY = FMath::Atan(TanHalfX * ViewportSize.Y / ViewportSize.X);
	Distance = Radius * 1.15 / FMath::Sin(FMath::Min(HalfX, HalfY));
	UpdateCamera();
}

FVector AGeom3DViewer::RayToPlane(const FVector& RayOrigin, const FVector& RayDirection, const FVector& Anchor) const
{
	const FVector Normal = Camera->GetForwardVector();
	const FVector Point = ToWorld(Anchor);
	const double Along = FVector::DotProduct(RayDirection, Normal);
	if (FMath::Abs(Along) < UE_SMALL_NUMBER)
	{
		return Anchor;
	}
	const double T = FVector::DotProduct(Point - RayOrigin, Normal) / Along;
	return FromWorld(RayOrigin + RayDirection * T);
}

int32 AGeom3DViewer::FindNearest(const FVector2D& Screen, double MaxPixels, const APlayerController* PC) const
{
	if (!PC)
	{
		return INDEX_NONE;
	}
	int32 Best = INDEX_NONE;
	double BestDist = MaxPixels * MaxPixels;
	double BestDepth = TNumericLimits<double>::Max();
	const FVector Eye = Camera->GetComponentLocation();
	for (int32 i = 0; i < Points.Num(); ++i)
	{
		FVector2D S;
		if (!PC->ProjectWorldLocationToScreen(ToWorld(Points[i]), S))
		{
			continue;
		}
		const double D = FVector2D::DistSquared(S, Screen);
		const double Depth = FVector::DistSquared(Eye, ToWorld(Points[i]));
		if (D <= BestDist && (D < BestDist || Depth < BestDepth))
		{
			BestDist = D;
			BestDepth = Depth;
			Best = PointIds[i];
		}
	}
	return Best;
}

// ---------------------------------------------------------------- Étiquettes (HUD)

void AGeom3DViewer::Paint(UCanvas* InCanvas, const APlayerController* PC)
{
	FGeomCanvas Cv(InCanvas, true);
	if (!Cv.IsValid() || !PC)
	{
		return;
	}
	const float K = FMath::Clamp(DrawScale, 0.75f, 2.f);
	const FVector2D Screen = Cv.GetSize();
	const FLinearColor Ink = FGeomCanvas::Hex(TEXT("#8592A5")), Violet = FGeomCanvas::Hex(TEXT("#C58BFF"));
	const FVector Eye = Camera->GetComponentLocation();

	// Un point est caché s'il n'est sommet d'aucune face tournée vers la caméra (faces opaques)
	TSet<int32> SeenIds;
	const bool bFaces = IsLayerOn(TEXT("faces")) && Hull.Faces.Num() > 0;
	if (bFaces)
	{
		TSet<int32> SeenVertices;
		FVector Inside = FVector::ZeroVector;
		for (const FVector& V : Hull.Vertices)
		{
			Inside += ToWorld(V) / Hull.Vertices.Num();
		}
		for (const FIntVector& Face : Hull.Faces)
		{
			const FVector A = ToWorld(Hull.Vertices[Face.X]);
			FVector Normal = FVector::CrossProduct(ToWorld(Hull.Vertices[Face.Y]) - A, ToWorld(Hull.Vertices[Face.Z]) - A);
			if (FVector::DotProduct(Normal, A - Inside) < 0.0) Normal = -Normal;
			if (FVector::DotProduct(Normal, Eye - A) > 0.0)
			{
				SeenVertices.Add(Face.X);
				SeenVertices.Add(Face.Y);
				SeenVertices.Add(Face.Z);
			}
		}
		for (int32 i = 0; i < Points.Num(); ++i)
		{
			for (const int32 V : SeenVertices)
			{
				if (Points[i].Equals(Hull.Vertices[V], SamePoint))
				{
					SeenIds.Add(PointIds[i]);
					break;
				}
			}
		}
	}
	auto IsHidden = [&](int32 Id) { return bFaces && !SeenIds.Contains(Id); };

	const int32 Focus = DragId != INDEX_NONE ? DragId : HoverId;
	FVector FocusPoint;
	FVector2D FocusScreen;
	if (Focus != INDEX_NONE && GetPoint(Focus, FocusPoint) && PC->ProjectWorldLocationToScreen(ToWorld(FocusPoint), FocusScreen))
	{
		Cv.Ring(FocusScreen, 11.f * K, 1.5f * K, Focus == DragId ? Violet : FLinearColor(1.f, 1.f, 1.f, 0.9f));
	}

	if (IsLayerOn(TEXT("labels")) && Points.Num() <= 80)
	{
		TArray<int32> Order;
		for (int32 i = 0; i < Points.Num(); ++i) Order.Add(i);
		const int32 FocusIndex = PointIds.IndexOfByKey(Focus);
		if (FocusIndex != INDEX_NONE) { Order.Remove(FocusIndex); Order.Insert(FocusIndex, 0); }
		TArray<FBox2D> Placed;
		for (const int32 i : Order)
		{
			FVector2D P;
			if (!PC->ProjectWorldLocationToScreen(ToWorld(Points[i]), P)) continue;
			const FString Label = FString::Printf(TEXT("P%d"), PointIds[i]);
			const FVector2D Min = P + FVector2D(8.0, -20.0) * K;
			const FBox2D Box(Min, Min + Cv.TextSize(Label, K));
			if (Box.Min.X > Screen.X || Box.Min.Y > Screen.Y || Box.Max.X < 0.0 || Box.Max.Y < 0.0) continue;
			const FBox2D Padded(Box.Min - FVector2D(3.0, 0.0), Box.Max + FVector2D(3.0, 0.0));
			if (Placed.ContainsByPredicate([&](const FBox2D& Q) { return Padded.Intersect(Q); })) continue;
			Placed.Add(Box);
			const FLinearColor Color = i == FocusIndex ? FLinearColor::White : FGeomCanvas::WithAlpha(Ink, IsHidden(PointIds[i]) ? 0.35f : 0.95f);
			Cv.Text(Min, Label, Color, K);
		}
	}

	// Repère du cours en bas à droite : X rouge, Y vert, Z bleu
	const FRotationMatrix Axes(Camera->GetComponentRotation());
	const FVector Right = Axes.GetUnitAxis(EAxis::Y), Up = Axes.GetUnitAxis(EAxis::Z);
	const FVector2D Origin(Screen.X - 56.0 * K, Screen.Y - 56.0 * K);
	struct FAxis { FVector Direction; const TCHAR* Color; const TCHAR* Name; };
	const FAxis Gizmo[] = { { FVector(1, 0, 0), TEXT("#FF5D5D"), TEXT("X") }, { FVector(0, 1, 0), TEXT("#6FDC95"), TEXT("Y") }, { FVector(0, 0, 1), TEXT("#5FA8FF"), TEXT("Z") } };
	for (const FAxis& Axis : Gizmo)
	{
		const FVector W = ToWorld(Axis.Direction);
		const FVector2D End = Origin + FVector2D(FVector::DotProduct(W, Right), -FVector::DotProduct(W, Up)) * 30.0 * K;
		Cv.Line(Origin, End, 2.f * K, FGeomCanvas::Hex(Axis.Color));
		Cv.Text(End + FVector2D(3.0, -7.0) * K, Axis.Name, FGeomCanvas::Hex(Axis.Color), K);
	}
}

// ---------------------------------------------------------------- JSON pour la page

FString AGeom3DViewer::PointsToJson() const
{
	int32 Ignored = 0;
	FString Out = TEXT("{\"dim\":3,\"points\":[");
	for (int32 i = 0; i < Points.Num(); ++i)
	{
		Out += FString::Printf(TEXT("%s{\"id\":%d,\"x\":%s,\"y\":%s,\"z\":%s}"), i ? TEXT(",") : TEXT(""), PointIds[i],
			*JsonNum(Points[i].X, Ignored), *JsonNum(Points[i].Y, Ignored), *JsonNum(Points[i].Z, Ignored));
	}
	Out += TEXT("]}");
	return Out;
}

FString AGeom3DViewer::ResultToJson() const
{
	int32 NonFinite = 0;
	FString Verts;
	for (int32 i = 0; i < Hull.Vertices.Num(); ++i)
	{
		const FVector& V = Hull.Vertices[i];
		Verts += FString::Printf(TEXT("%s[%s,%s,%s]"), i ? TEXT(",") : TEXT(""), *JsonNum(V.X, NonFinite), *JsonNum(V.Y, NonFinite), *JsonNum(V.Z, NonFinite));
	}
	FString Faces;
	TSet<int32> Used;
	for (int32 i = 0; i < Hull.Faces.Num(); ++i)
	{
		const FIntVector& F = Hull.Faces[i];
		Faces += FString::Printf(TEXT("%s[%d,%d,%d]"), i ? TEXT(",") : TEXT(""), F.X, F.Y, F.Z);
		Used.Add(F.X);
		Used.Add(F.Y);
		Used.Add(F.Z);
	}
	if (bTetrahedra)
	{
		FString Tets;
		for (int32 i = 0; i < Tetrahedra.Num(); ++i)
		{
			const FTetrahedron3D& T = Tetrahedra[i];
			Tets += FString::Printf(TEXT("%s[%d,%d,%d,%d,%d,%d,%d,%d]"), i ? TEXT(",") : TEXT(""),
				T.VertexIDs[0], T.VertexIDs[1], T.VertexIDs[2], T.VertexIDs[3], T.NeighborIDs[0], T.NeighborIDs[1], T.NeighborIDs[2], T.NeighborIDs[3]);
		}
		return FString::Printf(
			TEXT("{\"algo\":\"tet3d\",\"kind\":\"tet3d\",\"call\":\"UDelaunay3D::ComputeDelaunay3D\",\"ms\":%.4f,\"n\":%d,\"seq\":%d,\"firstId\":%d,\"available\":true,\"coplanar\":true,")
			TEXT("\"verts\":[%s],\"faces\":[%s],\"tets\":[%s],\"counts\":{\"vertices\":%d,\"edges\":%d,\"faces\":%d,\"tetrahedra\":%d,\"skipped\":%d,\"deleted\":0,\"badIndex\":0,\"nonFinite\":%d}}"),
			FMath::IsFinite(LastMs) ? LastMs : 0.0, Points.Num(), ResultSeq, PointIds.Num() ? PointIds[0] : 0, *Verts, *Faces, *Tets,
			Used.Num(), Hull.EdgeCount, Hull.Faces.Num(), Tetrahedra.Num(), SkippedPoints, NonFinite);
	}

	const bool bCanCoplanar = GeomHull3DCall::CanResolveCoplanar();
	const bool bCoplanar = bResolveCoplanar && bCanCoplanar;
	const TCHAR* Call = bCoplanar ? TEXT("ComputeIncrementalConvexHull3D + ResolveCoplanarFaces") : TEXT("ComputeIncrementalConvexHull3D");

	return FString::Printf(
		TEXT("{\"algo\":\"hull3d\",\"kind\":\"hull3d\",\"call\":\"%s\",\"ms\":%.4f,\"n\":%d,\"seq\":%d,\"firstId\":%d,\"available\":%s,\"coplanar\":%s,\"coplanarAvailable\":%s,")
		TEXT("\"verts\":[%s],\"faces\":[%s],\"counts\":{\"vertices\":%d,\"edges\":%d,\"faces\":%d,\"deleted\":%d,\"badIndex\":%d,\"nonFinite\":%d}}"),
		Call, FMath::IsFinite(LastMs) ? LastMs : 0.0, Points.Num(), ResultSeq, PointIds.Num() ? PointIds[0] : 0,
		bAvailable ? TEXT("true") : TEXT("false"), bCoplanar ? TEXT("true") : TEXT("false"), bCanCoplanar ? TEXT("true") : TEXT("false"), *Verts, *Faces,
		Used.Num(), Hull.EdgeCount, Hull.Faces.Num(), Hull.DeletedFaces, Hull.BadIndices, NonFinite);
}
