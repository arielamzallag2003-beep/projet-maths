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
 * Appel de l'enveloppe convexe 3D (UConvexHull3D, branche Enzo/Algos3D) par réflexion.
 *
 * La scène de test n'inclut aucun de ses en-têtes : elle compile et tourne avec ou sans ses
 * fichiers, et rien n'est à modifier le jour où ils arrivent dans main. Les paramètres sont lus
 * dans l'ordre de déclaration (points, sommets, arêtes, faces), les champs des structures par
 * leur nom : Position, VertexIDs, bIsDeleted.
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
