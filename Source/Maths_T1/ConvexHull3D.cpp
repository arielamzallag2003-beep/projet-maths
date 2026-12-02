#include "ConvexHull3D.h"

namespace
{
	// Calcule un point de référence situé à l'intérieur du volume actuel
	FVector ComputeInteriorCentroid(const TArray<FVertex3D>& Vertices, const TArray<FFace3D>& Faces)
	{
		TSet<int32> ActiveVerts;
		for (const FFace3D& Face : Faces)
		{
			if (!Face.bIsDeleted)
			{
				for (int32 VID : Face.VertexIDs)
				{
					ActiveVerts.Add(VID);
				}
			}
		}

		if (ActiveVerts.Num() == 0) return FVector::ZeroVector;

		FVector Sum = FVector::ZeroVector;
		for (int32 VID : ActiveVerts)
		{
			Sum += Vertices[VID].Position;
		}
		return Sum / static_cast<float>(ActiveVerts.Num());
	}
}

// return positif -> D est visible, return négatif -> D est invisible, return 0 -> les 4 points sont coplanaire
float UConvexHull3D::Orient3D(const FVector& A, const FVector& B, const FVector& C, const FVector& D)
{
	// Vecteurs définissant le triangle (A, B, C) et le vecteur vers le point testé D
	const FVector AB = B - A;
	const FVector AC = C - A;
	const FVector AD = D - A;

	// 1. Calcul de la normale non normalisée du plan (A, B, C) via le produit vectoriel
	const FVector Normal = FVector::CrossProduct(AB, AC);

	// 2. Projection du vecteur AD sur cette normale via le produit scalaire
	return FVector::DotProduct(Normal, AD);
}

int32 UConvexHull3D::GetOrCreateEdge(TArray<FEdge3D>& Edges, TArray<FVertex3D>& Vertices, int32 A, int32 B)
{
	if (A == B) return INDEX_NONE;

	// Normalisation des sommets : toujours stocker le plus petit ID en premier
	const int32 MinID = FMath::Min(A, B);
	const int32 MaxID = FMath::Max(A, B);

	// Vérifie si l'arête existe déjà pour éviter tout doublon
	for (int32 i = 0; i < Edges.Num(); ++i)
	{
		if (Edges[i].V1_ID == MinID && Edges[i].V2_ID == MaxID)
		{
			return i;
		}
	}

	// Création de la nouvelle arête et mise à jour de l'incidence sur les sommets
	FEdge3D NewEdge;
	NewEdge.ID = Edges.Num();
	NewEdge.V1_ID = MinID;
	NewEdge.V2_ID = MaxID;

	const int32 NewEdgeID = Edges.Add(NewEdge);
	Vertices[MinID].IncidentEdgeIDs.AddUnique(NewEdgeID);
	Vertices[MaxID].IncidentEdgeIDs.AddUnique(NewEdgeID);

	return NewEdgeID;
}

int32 UConvexHull3D::CreateOrientedFace(
	TArray<FVertex3D>& Vertices,
	TArray<FEdge3D>& Edges,
	TArray<FFace3D>& Faces,
	int32 A, int32 B, int32 C,
	const FVector& InteriorPoint)
{
	const FVector PosA = Vertices[A].Position;
	const FVector PosB = Vertices[B].Position;
	const FVector PosC = Vertices[C].Position;

	int32 V0 = A;
	int32 V1 = B;
	int32 V2 = C;

	// Si le résultat de Orient3D est positif alors le point intérieur est visible par la face, donc on inverse V1 et V2
	if (Orient3D(PosA, PosB, PosC, InteriorPoint) > 0.0f)
	{
		Swap(V1, V2);
	}

	FFace3D NewFace;
	NewFace.ID = Faces.Num();
	NewFace.VertexIDs = { V0, V1, V2 };
	NewFace.bIsDeleted = false;

	const int32 FaceID = Faces.Add(NewFace);

	// Création / récupération des 3 arêtes du triangle et mise à jour des graphes d'incidence
	const int32 E0 = GetOrCreateEdge(Edges, Vertices, V0, V1);
	const int32 E1 = GetOrCreateEdge(Edges, Vertices, V1, V2);
	const int32 E2 = GetOrCreateEdge(Edges, Vertices, V2, V0);

	Faces[FaceID].EdgeIDs = { E0, E1, E2 };

	for (int32 EID : { E0, E1, E2 })
	{
		if (EID != INDEX_NONE)
		{
			Edges[EID].AdjacentFaceIDs.AddUnique(FaceID);
		}
	}

	for (int32 VID : { V0, V1, V2 })
	{
		Vertices[VID].IncidentFaceIDs.AddUnique(FaceID);
	}

	return FaceID;
}

void UConvexHull3D::RemoveFace(
	TArray<FVertex3D>& Vertices,
	TArray<FEdge3D>& Edges,
	TArray<FFace3D>& Faces,
	int32 FaceID)
{
	if (!Faces.IsValidIndex(FaceID) || Faces[FaceID].bIsDeleted) return;

	Faces[FaceID].bIsDeleted = true;

	// Retire la référence de cette facette dans les sommets et arêtes adjacents
	for (int32 VID : Faces[FaceID].VertexIDs)
	{
		if (Vertices.IsValidIndex(VID))
		{
			Vertices[VID].IncidentFaceIDs.Remove(FaceID);
		}
	}

	for (int32 EID : Faces[FaceID].EdgeIDs)
	{
		if (Edges.IsValidIndex(EID))
		{
			Edges[EID].AdjacentFaceIDs.Remove(FaceID);
		}
	}
}

void UConvexHull3D::CompactGraph(
	TArray<FVertex3D>& Vertices,
	TArray<FEdge3D>& Edges,
	TArray<FFace3D>& Faces)
{
	// 1. Construire le mapping Ancien -> Nouvel index pour les FACES (on garde celles non supprimées)
	TArray<int32> OldToNewFaceID;
	OldToNewFaceID.Init(INDEX_NONE, Faces.Num());

	TArray<FFace3D> CompactFaces;
	CompactFaces.Reserve(Faces.Num());

	for (int32 OldFaceIdx = 0; OldFaceIdx < Faces.Num(); ++OldFaceIdx)
	{
		if (!Faces[OldFaceIdx].bIsDeleted && Faces[OldFaceIdx].VertexIDs.Num() == 3)
		{
			const int32 NewFaceIdx = CompactFaces.Add(Faces[OldFaceIdx]);
			CompactFaces[NewFaceIdx].ID = NewFaceIdx;
			OldToNewFaceID[OldFaceIdx] = NewFaceIdx;
		}
	}

	// 2. Construire le mapping Ancien -> Nouvel index pour les ARÊTES
	// On ne garde que les arêtes qui ont au moins une face active adjacente (après remapping des faces)
	TArray<int32> OldToNewEdgeID;
	OldToNewEdgeID.Init(INDEX_NONE, Edges.Num());

	TArray<FEdge3D> CompactEdges;
	CompactEdges.Reserve(Edges.Num());

	for (int32 OldEdgeIdx = 0; OldEdgeIdx < Edges.Num(); ++OldEdgeIdx)
	{
		// On récupère les ID de toutes les faces adjacentes encore valide de l'arrête
		FEdge3D RemappedEdge = Edges[OldEdgeIdx];
		TArray<int32> ValidAdjFaces;

		for (int32 OldAdjFaceID : RemappedEdge.AdjacentFaceIDs)
		{
			if (OldToNewFaceID.IsValidIndex(OldAdjFaceID) && OldToNewFaceID[OldAdjFaceID] != INDEX_NONE)
			{
				ValidAdjFaces.AddUnique(OldToNewFaceID[OldAdjFaceID]);
			}
		}

		// Une arête sans facette active n'appartient plus au maillage
		if (ValidAdjFaces.Num() > 0)
		{
			RemappedEdge.AdjacentFaceIDs = MoveTemp(ValidAdjFaces);
			const int32 NewEdgeIdx = CompactEdges.Add(MoveTemp(RemappedEdge));
			CompactEdges[NewEdgeIdx].ID = NewEdgeIdx;
			OldToNewEdgeID[OldEdgeIdx] = NewEdgeIdx;
		}
	}

	// 3. Construire le mapping Ancien -> Nouvel index pour les SOMMETS
	// On ne garde que les sommets qui ont au moins une face active incidente
	TArray<int32> OldToNewVertexID;
	OldToNewVertexID.Init(INDEX_NONE, Vertices.Num());

	TArray<FVertex3D> CompactVertices;
	CompactVertices.Reserve(Vertices.Num());

	for (int32 OldVertIdx = 0; OldVertIdx < Vertices.Num(); ++OldVertIdx)
	{
		// On récupère les ID de toutes les faces adjacentes encore valide du sommet
		FVertex3D RemappedVert = Vertices[OldVertIdx];
		TArray<int32> ValidIncidentFaces;

		for (int32 OldIncFaceID : RemappedVert.IncidentFaceIDs)
		{
			if (OldToNewFaceID.IsValidIndex(OldIncFaceID) && OldToNewFaceID[OldIncFaceID] != INDEX_NONE)
			{
				ValidIncidentFaces.AddUnique(OldToNewFaceID[OldIncFaceID]);
			}
		}

		// Sommet sans facette active => point intérieur absorbé, on peut le retirer
		if (ValidIncidentFaces.Num() > 0)
		{
			RemappedVert.IncidentFaceIDs = MoveTemp(ValidIncidentFaces);
			const int32 NewVertIdx = CompactVertices.Add(MoveTemp(RemappedVert));
			CompactVertices[NewVertIdx].ID = NewVertIdx;
			OldToNewVertexID[OldVertIdx] = NewVertIdx;
		}
	}

	// 4. Mettre à jour V1_ID / V2_ID des arêtes et reconstruire IncidentEdgeIDs des sommets
	for (FVertex3D& Vert : CompactVertices)
	{
		Vert.IncidentEdgeIDs.Empty();
	}

	for (int32 EdgeIdx = 0; EdgeIdx < CompactEdges.Num(); ++EdgeIdx)
	{
		FEdge3D& Edge = CompactEdges[EdgeIdx];
		Edge.V1_ID = OldToNewVertexID.IsValidIndex(Edge.V1_ID) ? OldToNewVertexID[Edge.V1_ID] : INDEX_NONE;
		Edge.V2_ID = OldToNewVertexID.IsValidIndex(Edge.V2_ID) ? OldToNewVertexID[Edge.V2_ID] : INDEX_NONE;

		if (CompactVertices.IsValidIndex(Edge.V1_ID))
		{
			CompactVertices[Edge.V1_ID].IncidentEdgeIDs.AddUnique(EdgeIdx);
		}
		if (CompactVertices.IsValidIndex(Edge.V2_ID))
		{
			CompactVertices[Edge.V2_ID].IncidentEdgeIDs.AddUnique(EdgeIdx);
		}
	}

	// 5. Mettre à jour VertexIDs et EdgeIDs dans chaque face compactée
	for (FFace3D& Face : CompactFaces)
	{
		for (int32& VID : Face.VertexIDs)
		{
			VID = OldToNewVertexID.IsValidIndex(VID) ? OldToNewVertexID[VID] : INDEX_NONE;
		}

		for (int32& EID : Face.EdgeIDs)
		{
			EID = OldToNewEdgeID.IsValidIndex(EID) ? OldToNewEdgeID[EID] : INDEX_NONE;
		}
	}

	// 6. Remplacer les tableaux d'origine par les versions compactées et cohérentes
	Vertices = MoveTemp(CompactVertices);
	Edges = MoveTemp(CompactEdges);
	Faces = MoveTemp(CompactFaces);
}

void UConvexHull3D::ComputeIncrementalConvexHull3D(
	const TArray<FVector>& InputPoints,
	TArray<FVertex3D>& OutVertices,
	TArray<FEdge3D>& OutEdges,
	TArray<FFace3D>& OutFaces)
{
	OutVertices.Empty();
	OutEdges.Empty();
	OutFaces.Empty();

	if (InputPoints.Num() < 4) return;

	// Création des sommets
	for (int32 i = 0; i < InputPoints.Num(); ++i)
	{
		FVertex3D Vertex;
		Vertex.ID = i;
		Vertex.Position = InputPoints[i];
		OutVertices.Add(Vertex);
	}

	// --- Étape 1 : Trouver 4 points non coplanaires pour former le tétraèdre initial ---
	int32 idx0 = 0, idx1 = INDEX_NONE, idx2 = INDEX_NONE, idx3 = INDEX_NONE;

	for (int32 i = 1; i < OutVertices.Num(); ++i)
	{
		if (!OutVertices[i].Position.Equals(OutVertices[idx0].Position, KINDA_SMALL_NUMBER))
		{
			idx1 = i;
			break;
		}
	}
	if (idx1 == INDEX_NONE) return;

	for (int32 i = idx1 + 1; i < OutVertices.Num(); ++i)
	{
		const FVector Cross = FVector::CrossProduct(
			OutVertices[idx1].Position - OutVertices[idx0].Position,
			OutVertices[i].Position - OutVertices[idx0].Position);
		if (Cross.SizeSquared() > FMath::Square(KINDA_SMALL_NUMBER))
		{
			idx2 = i;
			break;
		}
	}
	if (idx2 == INDEX_NONE) return;

	for (int32 i = idx2 + 1; i < OutVertices.Num(); ++i)
	{
		const float Vol = FMath::Abs(Orient3D(
			OutVertices[idx0].Position,
			OutVertices[idx1].Position,
			OutVertices[idx2].Position,
			OutVertices[i].Position));
		if (Vol > KINDA_SMALL_NUMBER)
		{
			idx3 = i;
			break;
		}
	}
	if (idx3 == INDEX_NONE) return; // Tous les points sont coplanaires

	// Centre du tétraèdre initial : sert de référence intérieure pour orienter les 4 faces
	const FVector InteriorPoint = (
		OutVertices[idx0].Position +
		OutVertices[idx1].Position +
		OutVertices[idx2].Position +
		OutVertices[idx3].Position) * 0.25f;

	CreateOrientedFace(OutVertices, OutEdges, OutFaces, idx0, idx1, idx2, InteriorPoint);
	CreateOrientedFace(OutVertices, OutEdges, OutFaces, idx0, idx1, idx3, InteriorPoint);
	CreateOrientedFace(OutVertices, OutEdges, OutFaces, idx0, idx2, idx3, InteriorPoint);
	CreateOrientedFace(OutVertices, OutEdges, OutFaces, idx1, idx2, idx3, InteriorPoint);

	TSet<int32> ProcessedPoints = { idx0, idx1, idx2, idx3 };

	// --- Étape 2 : Insertion incrémentale des points restants ---
	// Tous les points sauf ceux du tétraèdre : un point placé avant idx3 est dans le plan du triangle
	// de départ, mais peut être en dehors du triangle, donc un sommet de l'enveloppe
	for (int32 p = 0; p < OutVertices.Num(); ++p)
	{
		if (ProcessedPoints.Contains(p)) continue;

		const FVector P = OutVertices[p].Position;
		//const FVector CurrentInterior = ComputeInteriorCentroid(OutVertices, OutFaces);

		// 2a) Trouver toutes les facettes "vues" depuis le point P
		TArray<int32> VisibleFaceIDs;
		for (int32 f = 0; f < OutFaces.Num(); ++f)
		{
			const FFace3D& Face = OutFaces[f];
			if (Face.bIsDeleted || Face.VertexIDs.Num() < 3) continue;

			const FVector A = OutVertices[Face.VertexIDs[0]].Position;
			const FVector B = OutVertices[Face.VertexIDs[1]].Position;
			const FVector C = OutVertices[Face.VertexIDs[2]].Position;
			

			if (Orient3D(A, B, C, P) > KINDA_SMALL_NUMBER)
			{
				VisibleFaceIDs.Add(f);
			}
		}

		// Si aucune facette n'est vue, P est à l'intérieur de l'enveloppe : rien à modifier
		if (VisibleFaceIDs.Num() == 0)
		{
			continue;
		}

		// 2b) Identifier l'horizon (arêtes appartenant à UNE SEULE facette visible)
		// et dupliquer ces arêtes pour les reconnecter au nouveau sommet p
		TMap<int32, int32> EdgeOccurrenceInVisibleFaces;
		for (int32 FID : VisibleFaceIDs)
		{
			for (int32 EID : OutFaces[FID].EdgeIDs)
			{
				EdgeOccurrenceInVisibleFaces.FindOrAdd(EID) += 1;
			}
		}

		TArray<FEdge3D> DuplicatedHorizonEdges;
		for (const auto& Elem : EdgeOccurrenceInVisibleFaces)
		{
			if (Elem.Value == 1 && OutEdges.IsValidIndex(Elem.Key))
			{
				// Duplication de la structure d'arête d'horizon avant suppression des facettes vues
				DuplicatedHorizonEdges.Add(OutEdges[Elem.Key]);
			}
		}

		// Suppression des facettes visibles (elles deviennent intérieures)
		for (int32 FID : VisibleFaceIDs)
		{
			RemoveFace(OutVertices, OutEdges, OutFaces, FID);
		}

		// Reconnexion : chaque arête d'horizon forme un nouveau triangle avec le sommet p
		for (const FEdge3D& HorizonEdge : DuplicatedHorizonEdges)
		{
			CreateOrientedFace(OutVertices, OutEdges, OutFaces, HorizonEdge.V1_ID, HorizonEdge.V2_ID,
				p, InteriorPoint);
		}

		ProcessedPoints.Add(p);
	}

	// --- Étape 3 : Nettoyage des faces supprimées et des arrêtes et sommets dont toutes les faces
	//				 adjacentes sont supprimées---
	CompactGraph(OutVertices, OutEdges, OutFaces);
}


bool UConvexHull3D::IsDegenerateFace(const FVector& A, const FVector& B, const FVector& C)
{
	// Deux fois l'aire du triangle vaut ||(B - A) x (C - A)||
	const FVector Cross = FVector::CrossProduct(B - A, C - A);
	return Cross.SizeSquared() <= FMath::Square(KINDA_SMALL_NUMBER);
}

FVector2D UConvexHull3D::ProjectPointToPlane2D(
	const FVector& Point,
	const FVector& Origin,
	const FVector& AxisU,
	const FVector& AxisV)
{
	const FVector Delta = Point - Origin;
	return FVector2D(FVector::DotProduct(Delta, AxisU), FVector::DotProduct(Delta, AxisV));
}

void UConvexHull3D::ResolveCoplanarFaces(
	TArray<FHullVertex3D>& Vertices,
	TArray<FHullEdge3D>& Edges,
	TArray<FHullFace3D>& Faces,
	const FVector& InteriorPoint)
{
	// --- 1. Détection et suppression des triangles dégénérés ---
	for (int32 f = 0; f < Faces.Num(); ++f)
	{
		if (Faces[f].bIsDeleted || Faces[f].VertexIDs.Num() < 3)
		{
			continue;
		}

		const FVector A = Vertices[Faces[f].VertexIDs[0]].Position;
		const FVector B = Vertices[Faces[f].VertexIDs[1]].Position;
		const FVector C = Vertices[Faces[f].VertexIDs[2]].Position;

		if (IsDegenerateFace(A, B, C))
		{
			RemoveFace(Vertices, Edges, Faces, f);
		}
	}

	// --- 2. Parcours des arêtes partagées par 2 faces coplanaires et flip selon Delaunay 2D ---
	bool bFlipped = false;
	int32 IterationCount = 0;
	const int32 MaxIterations = Edges.Num() * 4 + 16;

	do
	{
		bFlipped = false;
		++IterationCount;

		for (int32 e = 0; e < Edges.Num(); ++e)
		{
			const FHullEdge3D& Edge = Edges[e];

			// Sur une enveloppe convexe fermée, une arête valide a exactement 2 faces adjacentes
			if (Edge.AdjacentFaceIDs.Num() != 2)
			{
				continue;
			}

			const int32 Face1ID = Edge.AdjacentFaceIDs[0];
			const int32 Face2ID = Edge.AdjacentFaceIDs[1];

			if (!Faces.IsValidIndex(Face1ID) || !Faces.IsValidIndex(Face2ID))
			{
				continue;
			}

			const FHullFace3D& Face1 = Faces[Face1ID];
			const FHullFace3D& Face2 = Faces[Face2ID];

			if (Face1.bIsDeleted || Face2.bIsDeleted || Face1.VertexIDs.Num() < 3 || Face2.VertexIDs.Num() < 3)
			{
				continue;
			}

			const FVector A1 = Vertices[Face1.VertexIDs[0]].Position;
			const FVector B1 = Vertices[Face1.VertexIDs[1]].Position;
			const FVector C1 = Vertices[Face1.VertexIDs[2]].Position;

			const FVector A2 = Vertices[Face2.VertexIDs[0]].Position;
			const FVector B2 = Vertices[Face2.VertexIDs[1]].Position;
			const FVector C2 = Vertices[Face2.VertexIDs[2]].Position;

			// Vérifie si les deux faces adjacentes sont coplanaires
			if (!AreFacesCoplanar(A1, B1, C1, A2, B2, C2))
			{
				continue;
			}

			// Trouve les sommets opposés à l'arête partagée (V1_ID, V2_ID) dans chaque triangle
			int32 Opp1 = INDEX_NONE;
			for (int32 VID : Face1.VertexIDs)
			{
				if (VID != Edge.V1_ID && VID != Edge.V2_ID)
				{
					Opp1 = VID;
					break;
				}
			}

			int32 Opp2 = INDEX_NONE;
			for (int32 VID : Face2.VertexIDs)
			{
				if (VID != Edge.V1_ID && VID != Edge.V2_ID)
				{
					Opp2 = VID;
					break;
				}
			}

			if (Opp1 == INDEX_NONE || Opp2 == INDEX_NONE || Opp1 == Opp2)
			{
				continue;
			}

			// Construit une base orthonormée 2D (AxisU, AxisV) dans le plan commun
			const FVector Origin = Vertices[Edge.V1_ID].Position;
			const FVector AxisU = (Vertices[Edge.V2_ID].Position - Origin).GetSafeNormal();
			const FVector PlaneNormal = FVector::CrossProduct(B1 - A1, C1 - A1).GetSafeNormal();
			const FVector AxisV = FVector::CrossProduct(PlaneNormal, AxisU).GetSafeNormal();

			if (AxisU.IsNearlyZero() || AxisV.IsNearlyZero())
			{
				continue;
			}

			const FVector2D P_V1   = ProjectPointToPlane2D(Vertices[Edge.V1_ID].Position, Origin, AxisU, AxisV);
			const FVector2D P_V2   = ProjectPointToPlane2D(Vertices[Edge.V2_ID].Position, Origin, AxisU, AxisV);
			const FVector2D P_Opp1 = ProjectPointToPlane2D(Vertices[Opp1].Position, Origin, AxisU, AxisV);
			const FVector2D P_Opp2 = ProjectPointToPlane2D(Vertices[Opp2].Position, Origin, AxisU, AxisV);

			// Critère de Delaunay 2D : si Opp2 est dans le cercle circonscrit de (V1, V2, Opp1),
			// la diagonale (Opp1, Opp2) est préférable à (V1, V2)
			if (IsPointInsideCircumcircle2D(P_V1, P_V2, P_Opp1, P_Opp2))
			{
				// Vérifie que le quadrilatère (V1, Opp1, V2, Opp2) est convexe pour que le flip soit valide
				const double Cross1 =
					(static_cast<double>(P_Opp2.X) - static_cast<double>(P_Opp1.X)) * (static_cast<double>(P_V1.Y) - static_cast<double>(P_Opp1.Y)) -
					(static_cast<double>(P_Opp2.Y) - static_cast<double>(P_Opp1.Y)) * (static_cast<double>(P_V1.X) - static_cast<double>(P_Opp1.X));

				const double Cross2 =
					(static_cast<double>(P_Opp2.X) - static_cast<double>(P_Opp1.X)) * (static_cast<double>(P_V2.Y) - static_cast<double>(P_Opp1.Y)) -
					(static_cast<double>(P_Opp2.Y) - static_cast<double>(P_Opp1.Y)) * (static_cast<double>(P_V2.X) - static_cast<double>(P_Opp1.X));

				if (Cross1 * Cross2 >= 0.0)
				{
					continue;
				}

				// Remplace les 2 anciennes faces par 2 nouvelles faces partageant l'arête (Opp1, Opp2)
				RemoveFace(Vertices, Edges, Faces, Face1ID);
				RemoveFace(Vertices, Edges, Faces, Face2ID);

				CreateOrientedFace(Vertices, Edges, Faces, Opp1, Opp2, Edge.V1_ID, InteriorPoint);
				CreateOrientedFace(Vertices, Edges, Faces, Opp1, Opp2, Edge.V2_ID, InteriorPoint);

				bFlipped = true;
				break; // Redémarre le balayage proprement avec l'incidence mise à jour
			}
		}
	} while (bFlipped && IterationCount < MaxIterations);
}