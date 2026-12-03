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
 * Tétraédrisation de Delaunay 3D par insertion incrémentale (méthode de Bowyer-Watson).
 *
 * A. Un tétraèdre de départ est construit sur 4 points non coplanaires, puis chaque point est inséré :
 *    les tétraèdres dont la sphère circonscrite le contient forment une cavité, retirée puis remplie
 *    par des tétraèdres qui relient le point aux faces du bord de la cavité. Les tétraèdres intérieurs
 *    sont conservés, avec leurs voisins par face.
 * B. Le critère de la sphère vide est respecté à chaque insertion, ce qui donne la même triangulation
 *    que les flips 2-3 / 3-2.
 * C. L'enveloppe convexe est extraite : ce sont les faces qui n'appartiennent qu'à un seul tétraèdre.
 *
 * L'extérieur est représenté par des tétraèdres « fantômes » qui relient chaque face de l'enveloppe à
 * un sommet à l'infini : un point hors de l'enveloppe est en conflit avec les fantômes des faces qu'il
 * voit, ce qui évite le super-tétraèdre et ses faces manquantes sur l'enveloppe.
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
