#include "Delaunay3D.h"

namespace
{
	// Sommet à l'infini des tétraèdres fantômes (hors de l'enveloppe)
	constexpr int32 InfiniteVertex = -1;
	constexpr int32 NoNeighbor = -1;

	struct FCell
	{
		int32 V[4];
		int32 N[4] = { NoNeighbor, NoNeighbor, NoNeighbor, NoNeighbor };
		bool bDead = false;

		bool IsGhost() const
		{
			return V[0] == InfiniteVertex || V[1] == InfiniteVertex || V[2] == InfiniteVertex || V[3] == InfiniteVertex;
		}
	};

	// ---------------------------------------------------------------- Prédicats

	// 6 × volume signé : positif si D est du côté de la normale (B - A) x (C - A)
	double Orient3D(const FVector& A, const FVector& B, const FVector& C, const FVector& D)
	{
		return FVector::DotProduct(FVector::CrossProduct(B - A, C - A), D - A);
	}

	double Det3(const double R0[4], const double R1[4], const double R2[4])
	{
		return R0[0] * (R1[1] * R2[2] - R1[2] * R2[1])
			- R0[1] * (R1[0] * R2[2] - R1[2] * R2[0])
			+ R0[2] * (R1[0] * R2[1] - R1[1] * R2[0]);
	}

	// E strictement dans la sphère de (A, B, C, D) orienté positivement : déterminant 4x4 des lignes
	// (dx, dy, dz, d²) relatives à E, avec marge (5 points cosphériques ne sont pas en conflit)
	bool IsInsideCircumsphere(const FVector& A, const FVector& B, const FVector& C, const FVector& D, const FVector& E)
	{
		double Rows[4][4];
		const FVector Points[4] = { A, B, C, D };
		double Scale = 0.0;
		for (int32 i = 0; i < 4; ++i)
		{
			const FVector Rel = Points[i] - E;
			Rows[i][0] = Rel.X;
			Rows[i][1] = Rel.Y;
			Rows[i][2] = Rel.Z;
			Rows[i][3] = Rel.SquaredLength();
			Scale = FMath::Max(Scale, Rows[i][3]);
		}

		const double Det = -Rows[0][3] * Det3(Rows[1], Rows[2], Rows[3])
			+ Rows[1][3] * Det3(Rows[0], Rows[2], Rows[3])
			- Rows[2][3] * Det3(Rows[0], Rows[1], Rows[3])
			+ Rows[3][3] * Det3(Rows[0], Rows[1], Rows[2]);

		// Négatif quand E est dedans, pour ce sens des lignes
		return -Det > 1e-9 * Scale * Scale * FMath::Sqrt(Scale);
	}

	// E dans le plan de (A, B, C) : strictement dans le cercle circonscrit du triangle
	bool IsInsideCircumcircle3D(const FVector& A, const FVector& B, const FVector& C, const FVector& E)
	{
		const FVector AB = B - A;
		const FVector AC = C - A;
		const FVector Normal = FVector::CrossProduct(AB, AC);
		const double NormalSq = Normal.SquaredLength();
		if (NormalSq <= 0.0)
		{
			return false;
		}
		const FVector Center = A + (FVector::CrossProduct(Normal, AB) * AC.SquaredLength() + FVector::CrossProduct(AC, Normal) * AB.SquaredLength()) / (2.0 * NormalSq);
		return FVector::DistSquared(E, Center) < FVector::DistSquared(A, Center) * (1.0 - 1e-9);
	}

	// Les 3 sommets de la face opposée à Opposite, triés : clé commune aux deux tétraèdres de la face
	FIntVector FaceKey(const FCell& Cell, int32 Opposite)
	{
		int32 Ids[3];
		int32 Count = 0;
		for (int32 j = 0; j < 4; ++j)
		{
			if (j != Opposite)
			{
				Ids[Count++] = Cell.V[j];
			}
		}
		if (Ids[0] > Ids[1]) Swap(Ids[0], Ids[1]);
		if (Ids[1] > Ids[2]) Swap(Ids[1], Ids[2]);
		if (Ids[0] > Ids[1]) Swap(Ids[0], Ids[1]);
		return FIntVector(Ids[0], Ids[1], Ids[2]);
	}

	// ---------------------------------------------------------------- Maillage de tétraèdres

	class FTetrahedralization
	{
	public:
		FTetrahedralization(const TArray<FVector>& InPoints, double InOrientTolerance)
			: Points(InPoints), OrientTolerance(InOrientTolerance)
		{
		}

		TArray<FCell> Cells;

		void AddStartTetrahedron(int32 A, int32 B, int32 C, int32 D)
		{
			if (Orient3D(Points[A], Points[B], Points[C], Points[D]) < 0.0)
			{
				Swap(B, C);
			}
			FCell Start;
			Start.V[0] = A; Start.V[1] = B; Start.V[2] = C; Start.V[3] = D;
			Cells.Add(Start);

			// Un fantôme par face : sommet opposé -> infini, deux sommets échangés pour l'orienter vers l'extérieur
			TArray<int32> Created = { 0 };
			for (int32 i = 0; i < 4; ++i)
			{
				FCell Ghost = Start;
				Ghost.V[i] = InfiniteVertex;
				Swap(Ghost.V[(i + 1) % 4], Ghost.V[(i + 2) % 4]);
				Created.Add(Cells.Add(Ghost));
			}
			LinkFaces(Created);
		}

		// Faux si le point est confondu avec un sommet déjà inséré (aucun tétraèdre en conflit)
		bool Insert(int32 PointID)
		{
			int32 Seed = INDEX_NONE;
			for (int32 c = 0; c < Cells.Num() && Seed == INDEX_NONE; ++c)
			{
				if (!Cells[c].bDead && IsInConflict(Cells[c], PointID))
				{
					Seed = c;
				}
			}
			if (Seed == INDEX_NONE)
			{
				return false;
			}

			// Cavité : tétraèdres en conflit reliés par leurs faces
			TSet<int32> Cavity = { Seed };
			TArray<int32> Stack = { Seed };
			while (Stack.Num() > 0)
			{
				const int32 Current = Stack.Pop(EAllowShrinking::No);
				for (int32 i = 0; i < 4; ++i)
				{
					const int32 Next = Cells[Current].N[i];
					if (Next != NoNeighbor && !Cavity.Contains(Next) && IsInConflict(Cells[Next], PointID))
					{
						Cavity.Add(Next);
						Stack.Add(Next);
					}
				}
			}

			// Chaque face du bord est reliée au point : V[i] -> point à la même place, orientation conservée
			TArray<int32> Created;
			for (const int32 CellID : Cavity)
			{
				for (int32 i = 0; i < 4; ++i)
				{
					const int32 Outside = Cells[CellID].N[i];
					if (Cavity.Contains(Outside))
					{
						continue;
					}
					FCell Fresh;
					FMemory::Memcpy(Fresh.V, Cells[CellID].V, sizeof(Fresh.V));
					Fresh.V[i] = PointID;
					Fresh.N[i] = Outside;
					const int32 FreshID = Cells.Add(Fresh);
					Created.Add(FreshID);
					for (int32 k = 0; k < 4; ++k)
					{
						if (Cells[Outside].N[k] == CellID)
						{
							Cells[Outside].N[k] = FreshID;
						}
					}
				}
			}
			for (const int32 CellID : Cavity)
			{
				Cells[CellID].bDead = true;
			}

			LinkFaces(Created);
			return true;
		}

	private:
		const TArray<FVector>& Points;
		double OrientTolerance;

		bool IsInConflict(const FCell& Cell, int32 PointID) const
		{
			const FVector& P = Points[PointID];
			if (!Cell.IsGhost())
			{
				return IsInsideCircumsphere(Points[Cell.V[0]], Points[Cell.V[1]], Points[Cell.V[2]], Points[Cell.V[3]], P);
			}

			// Fantôme : en conflit si P voit la face depuis l'extérieur, ou s'il est dans son plan et dans son cercle
			FVector Corners[4];
			FVector Face[3];
			int32 FaceCount = 0;
			for (int32 j = 0; j < 4; ++j)
			{
				Corners[j] = Cell.V[j] == InfiniteVertex ? P : Points[Cell.V[j]];
				if (Cell.V[j] != InfiniteVertex)
				{
					Face[FaceCount++] = Points[Cell.V[j]];
				}
			}
			const double Side = Orient3D(Corners[0], Corners[1], Corners[2], Corners[3]);
			if (Side > OrientTolerance) return true;
			if (Side < -OrientTolerance) return false;
			return IsInsideCircumcircle3D(Face[0], Face[1], Face[2], P);
		}

		// Relie entre eux les tétraèdres donnés qui partagent une face
		void LinkFaces(const TArray<int32>& CellIDs)
		{
			TMap<FIntVector, TPair<int32, int32>> Open;
			for (const int32 CellID : CellIDs)
			{
				for (int32 i = 0; i < 4; ++i)
				{
					if (Cells[CellID].N[i] != NoNeighbor)
					{
						continue;
					}
					const FIntVector Key = FaceKey(Cells[CellID], i);
					if (const TPair<int32, int32>* Other = Open.Find(Key))
					{
						Cells[CellID].N[i] = Other->Key;
						Cells[Other->Key].N[Other->Value] = CellID;
						Open.Remove(Key);
					}
					else
					{
						Open.Add(Key, TPair<int32, int32>(CellID, i));
					}
				}
			}
		}
	};
}

// ---------------------------------------------------------------- Point d'entrée (A, B, C)

bool UDelaunay3D::ComputeDelaunay3D(
	const TArray<FVector>& InputPoints,
	TArray<FVector>& OutVertices,
	TArray<FTetrahedron3D>& OutTetrahedra,
	TArray<FIntVector>& OutHullFaces,
	int32& OutSkippedPoints)
{
	OutVertices.Reset();
	OutTetrahedra.Reset();
	OutHullFaces.Reset();
	OutSkippedPoints = 0;

	if (InputPoints.Num() < 4)
	{
		return false;
	}

	// Tolérances relatives à la taille du nuage
	const FBox Bounds(InputPoints);
	const double Size = FMath::Max(Bounds.GetSize().Length(), UE_DOUBLE_KINDA_SMALL_NUMBER);
	const double MergeTolerance = 1e-9 * Size;
	const double OrientTolerance = 1e-12 * Size * Size * Size;

	// Points confondus : un seul sommet
	for (const FVector& P : InputPoints)
	{
		const bool bKnown = OutVertices.ContainsByPredicate([&](const FVector& V) { return V.Equals(P, MergeTolerance); });
		if (bKnown)
		{
			++OutSkippedPoints;
		}
		else
		{
			OutVertices.Add(P);
		}
	}

	// A. Tétraèdre de départ : 4 points non coplanaires
	const int32 Count = OutVertices.Num();
	int32 Idx1 = INDEX_NONE, Idx2 = INDEX_NONE, Idx3 = INDEX_NONE;
	if (Count >= 2)
	{
		Idx1 = 1;
	}
	for (int32 i = 2; i < Count && Idx1 != INDEX_NONE && Idx2 == INDEX_NONE; ++i)
	{
		const FVector Normal = FVector::CrossProduct(OutVertices[Idx1] - OutVertices[0], OutVertices[i] - OutVertices[0]);
		if (Normal.SquaredLength() > FMath::Square(1e-9 * Size * Size))
		{
			Idx2 = i;
		}
	}
	for (int32 i = Idx2 + 1; Idx2 != INDEX_NONE && i < Count && Idx3 == INDEX_NONE; ++i)
	{
		if (FMath::Abs(Orient3D(OutVertices[0], OutVertices[Idx1], OutVertices[Idx2], OutVertices[i])) > OrientTolerance)
		{
			Idx3 = i;
		}
	}
	if (Idx3 == INDEX_NONE)
	{
		return false;
	}

	FTetrahedralization Mesh(OutVertices, OrientTolerance);
	Mesh.AddStartTetrahedron(0, Idx1, Idx2, Idx3);

	// Insertion de tous les autres points, y compris ceux placés avant Idx3
	for (int32 p = 0; p < Count; ++p)
	{
		if (p == 0 || p == Idx1 || p == Idx2 || p == Idx3)
		{
			continue;
		}
		if (!Mesh.Insert(p))
		{
			++OutSkippedPoints;
		}
	}

	// Tétraèdres réels (sans le sommet à l'infini), renumérotés ; un voisin fantôme devient -1
	TArray<int32> NewIndex;
	NewIndex.Init(INDEX_NONE, Mesh.Cells.Num());
	for (int32 c = 0; c < Mesh.Cells.Num(); ++c)
	{
		if (!Mesh.Cells[c].bDead && !Mesh.Cells[c].IsGhost())
		{
			NewIndex[c] = OutTetrahedra.AddDefaulted();
		}
	}
	for (int32 c = 0; c < Mesh.Cells.Num(); ++c)
	{
		if (NewIndex[c] == INDEX_NONE)
		{
			continue;
		}
		FTetrahedron3D& Tetra = OutTetrahedra[NewIndex[c]];
		for (int32 i = 0; i < 4; ++i)
		{
			Tetra.VertexIDs.Add(Mesh.Cells[c].V[i]);
			const int32 Neighbor = Mesh.Cells[c].N[i];
			Tetra.NeighborIDs.Add(Neighbor == NoNeighbor ? NoNeighbor : NewIndex[Neighbor]);
		}
	}

	// C. Enveloppe : faces qui n'appartiennent qu'à un seul tétraèdre, normale vers l'extérieur
	for (const FTetrahedron3D& Tetra : OutTetrahedra)
	{
		for (int32 i = 0; i < 4; ++i)
		{
			if (Tetra.NeighborIDs[i] != NoNeighbor)
			{
				continue;
			}
			int32 Face[3];
			int32 FaceCount = 0;
			for (int32 j = 0; j < 4; ++j)
			{
				if (j != i)
				{
					Face[FaceCount++] = Tetra.VertexIDs[j];
				}
			}
			if (Orient3D(OutVertices[Face[0]], OutVertices[Face[1]], OutVertices[Face[2]], OutVertices[Tetra.VertexIDs[i]]) > 0.0)
			{
				Swap(Face[1], Face[2]);
			}
			OutHullFaces.Emplace(Face[0], Face[1], Face[2]);
		}
	}

	return OutTetrahedra.Num() > 0;
}
