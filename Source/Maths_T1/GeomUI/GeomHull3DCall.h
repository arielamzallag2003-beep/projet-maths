#pragma once

#include "CoreMinimal.h"

/** Enveloppe 3D renvoyée par UConvexHull3D, réduite à ce que la scène dessine et vérifie. */
struct FGeomHull3DOutput
{
	TArray<FVector> Vertices;
	TArray<FIntVector> Faces;
	int32 EdgeCount = 0;
	int32 DeletedFaces = 0;
	int32 BadIndices = 0;
};

/**
 * Appel de UConvexHull3D par réflexion : la scène compile sans ses en-têtes. Paramètres lus dans l'ordre
 * (points, sommets, arêtes, faces), champs par leur nom (Position, VertexIDs, bIsDeleted).
 */
namespace GeomHull3DCall
{
	/** ComputeIncrementalConvexHull3D est-elle dans le module ? */
	bool IsAvailable();

	/** ResolveCoplanarFaces (partie 2) est-elle dans le module ? */
	bool CanResolveCoplanar();

	/** Faux si la fonction est absente. OutMs : durée des appels C++ seuls. */
	bool Run(const TArray<FVector>& Points, bool bResolveCoplanar, FGeomHull3DOutput& Out, double& OutMs);
}
