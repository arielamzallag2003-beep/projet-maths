#pragma once

#include "CoreMinimal.h"
#include "GeometryTypes3D.generated.h"

// Sommet 3D avec la liste des arêtes et facettes qui y sont reliées
USTRUCT(BlueprintType)
struct FVertex3D
{
	GENERATED_BODY()

	UPROPERTY()
	int32 ID = INDEX_NONE;

	UPROPERTY()
	FVector Position = FVector::ZeroVector;

	UPROPERTY()
	TArray<int32> IncidentEdgeIDs;

	UPROPERTY()
	TArray<int32> IncidentFaceIDs;
	
	UPROPERTY()
	bool bIsDeleted = false;
};

// Arête 3D normalisée (V1_ID < V2_ID) pour éviter les doublons
USTRUCT(BlueprintType)
struct FEdge3D
{
	GENERATED_BODY()

	UPROPERTY()
	int32 ID = INDEX_NONE;

	UPROPERTY()
	int32 V1_ID = INDEX_NONE;

	UPROPERTY()
	int32 V2_ID = INDEX_NONE;

	// IDs des facettes adjacentes à cette arête
	UPROPERTY()
	TArray<int32> AdjacentFaceIDs;
	
	UPROPERTY()
	bool bIsDeleted = false;
};

// Facette triangulaire 3D orientée (normale pointant vers l'extérieur)
USTRUCT(BlueprintType)
struct FFace3D
{
	GENERATED_BODY()

	UPROPERTY()
	int32 ID = INDEX_NONE;

	// Toujours 3 sommets ordonnés en sens anti-horaire vu de l'extérieur
	UPROPERTY()
	TArray<int32> VertexIDs;

	// Toujours 3 arêtes correspondantes
	UPROPERTY()
	TArray<int32> EdgeIDs;

	UPROPERTY()
	bool bIsDeleted = false;
};