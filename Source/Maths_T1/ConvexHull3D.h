#pragma once

#include "CoreMinimal.h"
#include "UObject/NoExportTypes.h"
#include "GeometryTypes3D.h"
#include "ConvexHull3D.generated.h"

UCLASS(BlueprintType)
class MATHS_T1_API UConvexHull3D : public UObject
{
	GENERATED_BODY()

public:
	
	// Calcule l'enveloppe convexe incrémentale 3D à partir d'un nuage de points
	UFUNCTION(BlueprintCallable, Category = "ComputationalGeometry|ConvexHull3D")
	void ComputeIncrementalConvexHull3D(
		const TArray<FVector>& InputPoints,
		TArray<FVertex3D>& OutVertices,
		TArray<FEdge3D>& OutEdges,
		TArray<FFace3D>& OutFaces);


	// Traite les triangles coplanaires de l'enveloppe convexe (dégénérescences + critère de Delaunay 2D / flip)
	UFUNCTION(BlueprintCallable, Category = "ComputationalGeometry|ConvexHull3D")
	void ResolveCoplanarFaces(
		TArray<FVertex3D>& Vertices,
		TArray<FEdge3D>& Edges,
		TArray<FFace3D>& Faces,
		const FVector& InteriorPoint);

private:
	// return positif -> D est visible, return négatif -> D est invisible, return 0 -> les 4 points sont coplanaire
	static float Orient3D(const FVector& A, const FVector& B, const FVector& C, const FVector& D);

	// Récupère une arête existante entre A et B, ou la crée sans doublon
	int32 GetOrCreateEdge(TArray<FEdge3D>& Edges, TArray<FVertex3D>& Vertices, int32 A, int32 B);

	// Crée une facette triangulaire en forçant sa normale vers l'extérieur (opposé au point intérieur)
	int32 CreateOrientedFace(
		TArray<FVertex3D>& Vertices,
		TArray<FEdge3D>& Edges,
		TArray<FFace3D>& Faces,
		int32 A, int32 B, int32 C,
		const FVector& InteriorPoint);

	// Détache une facette supprimée des listes d'incidence des arêtes et sommets
	void RemoveFace(TArray<FVertex3D>& Vertices, TArray<FEdge3D>& Edges, TArray<FFace3D>& Faces, int32 FaceID);

	void CompactGraph(TArray<FVertex3D>& Vertices, TArray<FEdge3D>& Edges, TArray<FFace3D>& Faces);


	// Vérifie si un triangle 3D est dégénéré (points confondus ou colinéaires / aire nulle)
	static bool IsDegenerateFace(const FVector& A, const FVector& B, const FVector& C);

	// Projette un point 3D dans un repère orthonormé 2D (Origin, AxisU, AxisV) d'un plan
	static FVector2D ProjectPointToPlane2D(const FVector& Point, const FVector& Origin, const FVector& AxisU, const FVector& AxisV);
	
};