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

	// Partie 1
	
	// return positif -> D est visible, return négatif -> D est invisible, return 0 -> les 4 points sont coplanaire
	static float Orient3D(const FVector& A, const FVector& B, const FVector& C, const FVector& D);

	// Récupère une arête existante entre A et B, ou la crée sans doublon
	static int32 GetOrCreateEdge(TArray<FEdge3D>& Edges, TArray<FVertex3D>& Vertices, int32 A, int32 B);

	// Crée une facette triangulaire en forçant sa normale vers l'extérieur (opposé au point intérieur)
	static int32 CreateOrientedFace(
		TArray<FVertex3D>& Vertices,
		TArray<FEdge3D>& Edges,
		TArray<FFace3D>& Faces,
		int32 A, int32 B, int32 C,
		const FVector& InteriorPoint);

	// Détache une facette supprimée des listes d'incidence des arêtes et sommets
	static void RemoveFace(TArray<FVertex3D>& Vertices, TArray<FEdge3D>& Edges, TArray<FFace3D>& Faces, int32 FaceID);

	void CompactGraph(TArray<FVertex3D>& Vertices, TArray<FEdge3D>& Edges, TArray<FFace3D>& Faces);


	// Partie 2
	
	// Vérifie si un triangle 3D est dégénéré (points confondus ou colinéaires / aire nulle)
	static bool IsDegenerateFace(const FVector& A, const FVector& B, const FVector& C);

	// Projette un point 3D dans un repère orthonormé 2D (Origin, AxisU, AxisV) d'un plan
	static FVector ProjectPointToPlane2D(const FVector& Point, const FVector& Origin, const FVector& AxisU, const FVector& AxisV);
	
	// Remplace toutes les occurrences d'un ID de sommet par un autre dans les arêtes et faces
	// Sert à fusionner l'ancien sommet avec le nouveau
	static void ReplaceVertexReference(
		TArray<FVertex3D>& Vertices,
		TArray<FEdge3D>& Edges,
		TArray<FFace3D>& Faces,
		int32 OldVertexID,
		int32 NewVertexID);

	// Remplace toutes les occurrences d'un ID d'arête par un autre dans les sommets et faces
	// Sert à fusionner l'ancienne arête avec la nouvelle (les deux sont attachées aux mêmes points)
	static void ReplaceEdgeReference(
		TArray<FVertex3D>& Vertices,
		TArray<FEdge3D>& Edges,
		TArray<FFace3D>& Faces,
		int32 OldEdgeID,
		int32 NewEdgeID);

	// Cherche toutes les paires d'arêtes réliées aux deux même sommets qui sont incidentes au sommet VertexID
	// et les fusionnent entre elles
	static void FindAndFuseEdges(
		TArray<FVertex3D>& Vertices,
		TArray<FEdge3D>& Edges,
		TArray<FFace3D>& Faces,
		int32 VertexID);

	// Nettoie les arêtes dégénérées (sommets identiques) ou orphelines après modification du graphe
	static void CleanupInvalidEdges(
		TArray<FVertex3D>& Vertices,
		TArray<FEdge3D>& Edges,
		TArray<FFace3D>& Faces);

	// Répare un triangle dégénéré et supprime le(s) sommet(s) confondu(s) ou aligné(s)
	static void RepairDegenerateTriangle(
		TArray<FVertex3D>& Vertices,
		TArray<FEdge3D>& Edges,
		TArray<FFace3D>& Faces,
		int32 FaceID,
		float CoincidentTolerance = KINDA_SMALL_NUMBER);
};