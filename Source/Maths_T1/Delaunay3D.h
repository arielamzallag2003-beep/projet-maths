#pragma once

#include "CoreMinimal.h"
#include "UObject/NoExportTypes.h"
#include "Delaunay3D.generated.h"

// Tétraèdre de la triangulation de Delaunay 3D
USTRUCT(BlueprintType)
struct FTetrahedron3D
{
	GENERATED_BODY()

	// 4 indices dans OutVertices, orientés positivement (Orient3D(V0, V1, V2, V3) > 0)
	UPROPERTY(BlueprintReadOnly, Category = "ComputationalGeometry|Delaunay3D")
	TArray<int32> VertexIDs;

	// NeighborIDs[i] : tétraèdre qui partage la face opposée au sommet i, -1 sur l'enveloppe
	UPROPERTY(BlueprintReadOnly, Category = "ComputationalGeometry|Delaunay3D")
	TArray<int32> NeighborIDs;
};

/**
 * Partie 3 : tétraédrisation de Delaunay 3D par Bowyer-Watson (cavité des sphères en conflit).
 * A : tétraèdre de départ puis insertion (Insert) · B : sphère vide (IsInsideCircumsphere)
 * C : enveloppe = faces à un seul tétraèdre. L'extérieur est fait de tétraèdres fantômes (sommet infini).
 */
UCLASS(BlueprintType)
class MATHS_T1_API UDelaunay3D : public UObject
{
	GENERATED_BODY()

public:
	// Faux si les points sont tous coplanaires (aucun volume). OutSkippedPoints : points confondus avec un sommet.
	UFUNCTION(BlueprintCallable, Category = "ComputationalGeometry|Delaunay3D")
	bool ComputeDelaunay3D(
		const TArray<FVector>& InputPoints,
		TArray<FVector>& OutVertices,
		TArray<FTetrahedron3D>& OutTetrahedra,
		TArray<FIntVector>& OutHullFaces,
		int32& OutSkippedPoints);
};
