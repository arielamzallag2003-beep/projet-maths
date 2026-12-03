#include "GeomHull3DCall.h"
#include "UObject/Class.h"
#include "UObject/UnrealType.h"
#include "UObject/UObjectGlobals.h"

namespace
{
	const TCHAR* HullClassPath = TEXT("/Script/Maths_T1.ConvexHull3D");
	const FName ComputeName(TEXT("ComputeIncrementalConvexHull3D"));
	const FName CoplanarName(TEXT("ResolveCoplanarFaces"));

	UClass* FindHullClass()
	{
		return FindObject<UClass>(nullptr, HullClassPath);
	}

	UFunction* FindHullFunction(FName Name)
	{
		const UClass* Class = FindHullClass();
		return Class ? Class->FindFunctionByName(Name) : nullptr;
	}

	bool IsVectorStruct(const FProperty* Property)
	{
		const FStructProperty* Struct = CastField<FStructProperty>(Property);
		return Struct && Struct->Struct == TBaseStructure<FVector>::Get();
	}

	/** Mémoire des paramètres d'une UFunction : initialisée, puis détruite avec les tableaux qu'elle contient. */
	class FCallFrame
	{
	public:
		explicit FCallFrame(UFunction* InFunction)
			: Function(InFunction)
		{
			Memory = static_cast<uint8*>(FMemory::Malloc(FMath::Max<int32>(1, Function->ParmsSize), Function->GetMinAlignment()));
			FMemory::Memzero(Memory, FMath::Max<int32>(1, Function->ParmsSize));
			Function->InitializeStruct(Memory);
			for (TFieldIterator<FProperty> It(Function); It && It->HasAnyPropertyFlags(CPF_Parm); ++It)
			{
				if (!It->HasAnyPropertyFlags(CPF_ReturnParm))
				{
					Params.Add(*It);
				}
			}
		}

		~FCallFrame()
		{
			Function->DestroyStruct(Memory);
			FMemory::Free(Memory);
		}

		FCallFrame(const FCallFrame&) = delete;
		FCallFrame& operator=(const FCallFrame&) = delete;

		/** Index-ième paramètre de type tableau, dans l'ordre de déclaration. */
		FArrayProperty* Array(int32 Index) const
		{
			int32 Found = 0;
			for (FProperty* Param : Params)
			{
				if (FArrayProperty* ArrayParam = CastField<FArrayProperty>(Param))
				{
					if (Found++ == Index)
					{
						return ArrayParam;
					}
				}
			}
			return nullptr;
		}

		FProperty* VectorParam() const
		{
			for (FProperty* Param : Params)
			{
				if (IsVectorStruct(Param))
				{
					return Param;
				}
			}
			return nullptr;
		}

		void* Value(const FProperty* Param) const
		{
			return Param->ContainerPtrToValuePtr<void>(Memory);
		}

		void Call(UObject* Target)
		{
			Target->ProcessEvent(Function, Memory);
		}

	private:
		UFunction* Function = nullptr;
		uint8* Memory = nullptr;
		TArray<FProperty*> Params;
	};

	bool SameElementType(const FArrayProperty* A, const FArrayProperty* B)
	{
		const FStructProperty* SA = A ? CastField<FStructProperty>(A->Inner) : nullptr;
		const FStructProperty* SB = B ? CastField<FStructProperty>(B->Inner) : nullptr;
		return SA && SB && SA->Struct == SB->Struct;
	}

	/** Lit les tableaux sommets / arêtes / faces d'un appel (indices des paramètres tableaux). */
	bool ReadHull(const FCallFrame& Frame, int32 VertexArray, int32 EdgeArray, int32 FaceArray, FGeomHull3DOutput& Out)
	{
		const FArrayProperty* VertexParam = Frame.Array(VertexArray);
		const FArrayProperty* EdgeParam = Frame.Array(EdgeArray);
		const FArrayProperty* FaceParam = Frame.Array(FaceArray);
		const FStructProperty* VertexType = VertexParam ? CastField<FStructProperty>(VertexParam->Inner) : nullptr;
		const FStructProperty* FaceType = FaceParam ? CastField<FStructProperty>(FaceParam->Inner) : nullptr;
		if (!VertexType || !FaceType || !EdgeParam)
		{
			return false;
		}

		const FProperty* PositionField = VertexType->Struct->FindPropertyByName(TEXT("Position"));
		const FArrayProperty* IdsField = CastField<FArrayProperty>(FaceType->Struct->FindPropertyByName(TEXT("VertexIDs")));
		const FBoolProperty* DeletedField = CastField<FBoolProperty>(FaceType->Struct->FindPropertyByName(TEXT("bIsDeleted")));
		if (!IsVectorStruct(PositionField) || !IdsField || !CastField<FIntProperty>(IdsField->Inner))
		{
			return false;
		}

		Out = FGeomHull3DOutput();

		FScriptArrayHelper Vertices(VertexParam, Frame.Value(VertexParam));
		Out.Vertices.Reserve(Vertices.Num());
		for (int32 i = 0; i < Vertices.Num(); ++i)
		{
			Out.Vertices.Add(*PositionField->ContainerPtrToValuePtr<FVector>(Vertices.GetRawPtr(i)));
		}

		FScriptArrayHelper Edges(EdgeParam, Frame.Value(EdgeParam));
		Out.EdgeCount = Edges.Num();

		FScriptArrayHelper Faces(FaceParam, Frame.Value(FaceParam));
		for (int32 i = 0; i < Faces.Num(); ++i)
		{
			const uint8* Face = Faces.GetRawPtr(i);
			if (DeletedField && DeletedField->GetPropertyValue_InContainer(Face))
			{
				++Out.DeletedFaces;
				continue;
			}
			const TArray<int32>& Ids = *IdsField->ContainerPtrToValuePtr<TArray<int32>>(Face);
			const bool bValid = Ids.Num() == 3 && Out.Vertices.IsValidIndex(Ids[0]) && Out.Vertices.IsValidIndex(Ids[1]) && Out.Vertices.IsValidIndex(Ids[2]);
			if (!bValid)
			{
				++Out.BadIndices;
				continue;
			}
			Out.Faces.Emplace(Ids[0], Ids[1], Ids[2]);
		}
		return true;
	}
}

namespace GeomHull3DCall
{
	bool IsAvailable()
	{
		return FindHullFunction(ComputeName) != nullptr;
	}

	bool CanResolveCoplanar()
	{
		return FindHullFunction(CoplanarName) != nullptr;
	}

	bool Run(const TArray<FVector>& Points, bool bResolveCoplanar, FGeomHull3DOutput& Out, double& OutMs)
	{
		Out = FGeomHull3DOutput();
		OutMs = 0.0;

		UClass* Class = FindHullClass();
		UFunction* Compute = FindHullFunction(ComputeName);
		if (!Class || !Compute)
		{
			return false;
		}
		UObject* Target = Class->GetDefaultObject();

		// ComputeIncrementalConvexHull3D(InputPoints, OutVertices, OutEdges, OutFaces)
		FCallFrame Frame(Compute);
		const FArrayProperty* Input = Frame.Array(0);
		if (!Input || !IsVectorStruct(Input->Inner))
		{
			return false;
		}
		*static_cast<TArray<FVector>*>(Frame.Value(Input)) = Points;

		double Start = FPlatformTime::Seconds();
		Frame.Call(Target);
		OutMs = (FPlatformTime::Seconds() - Start) * 1000.0;

		if (!ReadHull(Frame, 1, 2, 3, Out))
		{
			return false;
		}

		// ResolveCoplanarFaces(Vertices, Edges, Faces, InteriorPoint) : reprend la sortie telle quelle
		UFunction* Coplanar = bResolveCoplanar ? FindHullFunction(CoplanarName) : nullptr;
		if (!Coplanar || Out.Faces.Num() == 0)
		{
			return true;
		}

		FCallFrame Second(Coplanar);
		FProperty* InteriorParam = Second.VectorParam();
		bool bCompatible = InteriorParam != nullptr;
		for (int32 k = 0; k < 3 && bCompatible; ++k)
		{
			bCompatible = SameElementType(Second.Array(k), Frame.Array(k + 1));
		}
		if (!bCompatible)
		{
			return true;
		}
		for (int32 k = 0; k < 3; ++k)
		{
			Second.Array(k)->CopyCompleteValue(Second.Value(Second.Array(k)), Frame.Value(Frame.Array(k + 1)));
		}

		FVector Interior = FVector::ZeroVector;
		for (const FVector& V : Out.Vertices)
		{
			Interior += V / Out.Vertices.Num();
		}
		*static_cast<FVector*>(Second.Value(InteriorParam)) = Interior;

		Start = FPlatformTime::Seconds();
		Second.Call(Target);
		OutMs += (FPlatformTime::Seconds() - Start) * 1000.0;

		ReadHull(Second, 0, 1, 2, Out);
		return true;
	}
}
