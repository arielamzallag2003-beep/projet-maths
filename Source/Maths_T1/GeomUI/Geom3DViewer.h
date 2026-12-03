#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "GeomHull3DCall.h"
#include "Delaunay3D.h"
#include "Geom3DViewer.generated.h"

class UCameraComponent;
class UCanvas;
class UDirectionalLightComponent;
class UInstancedStaticMeshComponent;
class UMaterialInstanceDynamic;
class UMaterialInterface;
class UProceduralMeshComponent;
class UStaticMesh;
class UStaticMeshComponent;
class APlayerController;

DECLARE_MULTICAST_DELEGATE(FOnGeom3DChanged);

/**
 * Vue 3D de la scène de test : enveloppe (UConvexHull3D via GeomHull3DCall) ou tétraèdres (UDelaunay3D),
 * éclairés, avec arêtes, normales, sol et caméra en orbite. Points dans le repère du cours (main droite,
 * z en haut) : l'affichage retourne y (ToWorld), les algorithmes reçoivent les coordonnées sans retournement.
 */
UCLASS()
class MATHS_T1_API AGeom3DViewer : public AActor
{
	GENERATED_BODY()

public:
	AGeom3DViewer();

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	virtual void Tick(float DeltaSeconds) override;

	/** Affiche la vue 3D (et ses lumières) ou la cache pour revenir à la scène 2D. */
	void SetShown(bool bShow);
	bool IsShown() const { return bShown; }

	// --- Points (repère du cours) ---
	int32 AddPoint(const FVector& P);
	void RemovePoint(int32 Id);
	void MovePoint(int32 Id, const FVector& P, bool bRecompute);
	void SetAllPoints(const TArray<int32>& Ids, const TArray<FVector>& Positions);
	int32 NumPoints() const { return Points.Num(); }
	bool GetPoint(int32 Id, FVector& Out) const;
	double GetLastMs() const { return LastMs; }

	// --- Réglages venant du panneau ---
	void SetResolveCoplanar(bool bEnabled);
	/** Tétraédrisation de Delaunay (partie 3) au lieu de l'enveloppe incrémentale. */
	void SetTetrahedraMode(bool bEnabled);
	bool IsTetrahedraMode() const { return bTetrahedra; }
	void SetLayer(const FString& Name, bool bVisible);
	/** Texture du calque « texture » : "grille" (matériau du moteur) ou le nom d'une texture de /Game/UI/Textures. */
	void SetTexture(const FString& Name);
	void Recompute();

	// --- Caméra ---
	void Orbit(const FVector2D& DeltaPixels);
	void Pan(const FVector2D& DeltaPixels);
	void Zoom(float Factor);
	void FrameAll();
	/** Largeur occupée par le panneau, pour centrer la vue dans la zone libre. */
	void SetViewport(const FVector2D& Size, float PanelWidthPx);

	/** Rayon (monde) coupé par le plan de l'écran qui passe par Anchor (repère du cours). Résultat dans le repère du cours. */
	FVector RayToPlane(const FVector& RayOrigin, const FVector& RayDirection, const FVector& Anchor) const;
	FVector GetOrbitTarget() const { return FromWorld(Target); }
	int32 FindNearest(const FVector2D& Screen, double MaxPixels, const APlayerController* PC) const;

	/** Étiquettes, survol et repère, sur le Canvas du HUD. */
	void Paint(UCanvas* Canvas, const APlayerController* PC);

	FString PointsToJson() const;
	FString ResultToJson() const;

	FOnGeom3DChanged OnPointsChanged;
	FOnGeom3DChanged OnResultChanged;

	int32 HoverId = INDEX_NONE;
	int32 DragId = INDEX_NONE;
	float DrawScale = 1.f;

	static FVector ToWorld(const FVector& P) { return FVector(P.X, -P.Y, P.Z); }
	static FVector FromWorld(const FVector& W) { return FVector(W.X, -W.Y, W.Z); }

private:
	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UCameraComponent> Camera;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UProceduralMeshComponent> HullMesh;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UInstancedStaticMeshComponent> InnerPoints;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UInstancedStaticMeshComponent> HullPoints;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UInstancedStaticMeshComponent> EdgeTubes;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UInstancedStaticMeshComponent> NormalShafts;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UInstancedStaticMeshComponent> NormalTips;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UStaticMeshComponent> Ground;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UDirectionalLightComponent> KeyLight;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UDirectionalLightComponent> FillLight;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UDirectionalLightComponent> RimLight;

	UPROPERTY()
	TObjectPtr<UMaterialInterface> ShapeMaterial;

	UPROPERTY()
	TObjectPtr<UMaterialInterface> GridMaterial;

	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> FaceColor;

	/** M_HullTexture (paramètre « Texture ») et son instance pour la texture choisie, nulle pour la grille. */
	UPROPERTY()
	TObjectPtr<UMaterialInterface> TextureMaterial;

	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> TexturedFaces;

	TArray<FVector> Points;
	TArray<int32> PointIds;
	int32 NextId = 1;

	bool bShown = false;
	int32 SavedAntiAliasing = INDEX_NONE;
	bool bResolveCoplanar = false;
	bool bTetrahedra = false;
	TArray<FTetrahedron3D> Tetrahedra;
	int32 SkippedPoints = 0;
	TMap<FString, bool> Layers;

	bool bAvailable = false;
	FGeomHull3DOutput Hull;
	TSet<int32> HullPointIds;
	double LastMs = 0.0;
	int32 ResultSeq = 0;
	bool bPendingMove = false;
	bool bGroundPlaced = false;

	FVector Target = FVector::ZeroVector;
	float Yaw = -125.f;
	float Pitch = -24.f;
	float Distance = 6000.f;
	FVector2D ViewportSize = FVector2D(1920.0, 1080.0);
	float PanelPx = 0.f;

	bool IsLayerOn(const FString& Name) const;
	void Rebuild();
	void BuildFaces();
	void RunHull();
	void RunTetrahedra();
	/** Sommet K du tétraèdre T, rapproché du centre du tétraèdre quand le calque « cells » est actif. */
	FVector TetraCorner(const FTetrahedron3D& Tetra, int32 K) const;
	void BuildEdges(float Radius);
	void BuildNormals(float Length, float Radius);
	void UpdatePointsMarkers(float Radius);
	void UpdateCamera();
	void ApplyVisibility();
	float SceneRadius(FVector& OutCenter) const;
	float SceneRadiusOnly() const;
	static float PointRadiusOf(float SceneRadiusCm);
	UMaterialInstanceDynamic* MakeColor(const TCHAR* Hex);
};
