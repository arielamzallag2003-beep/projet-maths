#include "GeometryMathLibrary.h"

float UGeometryMathLibrary::CrossProduct2D(const FVector& u, const FVector& v)
{
    return u.X * v.Y - u.Y * v.X;
}

float UGeometryMathLibrary::DotProduct2D(const FVector& u, const FVector& v)
{
    return u.X * v.X + u.Y * v.Y;
}

float UGeometryMathLibrary::OrientAngle2D(const FVector& A, const FVector& B, const FVector& C)
{
    FVector AB = B - A;
    FVector AC = C - A;
    return CrossProduct2D(AB, AC);
}

float UGeometryMathLibrary::GetAngle(const FVector& v, const FVector& u)
{
    return acos(DotProduct2D(v, u)/(GetNorm(v) * GetNorm(u)));
}

float UGeometryMathLibrary::GetNorm(const FVector& v)
{
    return sqrt(v.X * v.X + v.Y * v.Y);
}

float UGeometryMathLibrary::MatrixDeterminant3x3(const FMatrix& Matrix)
{
    return Matrix.Determinant();
}

bool UGeometryMathLibrary::InverseMatrix3x3(const FMatrix& InMatrix, FMatrix& OutInverseMatrix)
{
    OutInverseMatrix = InMatrix.Inverse();
    return !FMath::IsNearlyZero(InMatrix.Determinant());
}

bool UGeometryMathLibrary::IsPointInsideTriangle2D(const FVector& P, const FVector& A, const FVector& B, const FVector& C)
{
    float d1 = OrientAngle2D(P, A, B);
    float d2 = OrientAngle2D(P, B, C);
    float d3 = OrientAngle2D(P, C, A);

    bool hasNeg = (d1 < 0) || (d2 < 0) || (d3 < 0);
    bool hasPos = (d1 > 0) || (d2 > 0) || (d3 > 0);

    return !(hasNeg && hasPos);
}

bool UGeometryMathLibrary::IsVisibleFromPoint(const FVector& Point, const FVector& FaceA, const FVector& FaceB, const FVector& Normal)
{
    FVector MidPoint = (FaceA + FaceB) * 0.5f;
    FVector Dir = Point - MidPoint;
    return FVector::DotProduct(Dir, Normal) > 0.0f;
}

FVector UGeometryMathLibrary::ComputeOuterNormal2D(const FVector& A, const FVector& B)
{
    FVector EdgeDir = B - A;
    FVector Normal(-EdgeDir.Y, EdgeDir.X, 0.0f);
    Normal.Normalize();
    return Normal;
}

FVector UGeometryMathLibrary::GetCircumcenter2D(const FVector& A, const FVector& B, const FVector& C, float& OutRadiusSquared)
{
    float D = 2.0f * (A.X * (B.Y - C.Y) + B.X * (C.Y - A.Y) + C.X * (A.Y - B.Y));
    if (FMath::IsNearlyZero(D))
    {
        OutRadiusSquared = 0.0f;
        return A;
    }

    float LenA = A.X * A.X + A.Y * A.Y;
    float LenB = B.X * B.X + B.Y * B.Y;
    float LenC = C.X * C.X + C.Y * C.Y;

    float X = (LenA * (B.Y - C.Y) + LenB * (C.Y - A.Y) + LenC * (A.Y - B.Y)) / D;
    float Y = (LenA * (C.X - B.X) + LenB * (A.X - C.X) + LenC * (B.X - A.X)) / D;

    FVector Center(X, Y, 0.0f);
    OutRadiusSquared = FVector::DistSquared(Center, A);
    return Center;
}


bool UGeometryMathLibrary::IsInsideCircumcircle(const FVector& A, const FVector& B, const FVector& C, const FVector& P)
{
    // On travaille en double (à partir de .X et .Y) pour garder une bonne précision numérique
    const double AX = static_cast<double>(A.X);
    const double AY = static_cast<double>(A.Y);
    const double BX = static_cast<double>(B.X);
    const double BY = static_cast<double>(B.Y);
    const double CX = static_cast<double>(C.X);
    const double CY = static_cast<double>(C.Y);
    const double PX = static_cast<double>(P.X);
    const double PY = static_cast<double>(P.Y);

    // Dénominateur proportionnel à l'aire signée du triangle (A, B, C).
    // S'il est proche de 0, les points sont colinéaires : pas de cercle circonscrit unique.
    const double D = 2.0 * (
        AX * (BY - CY) +
        BX * (CY - AY) +
        CX * (AY - BY)
    );

    if (FMath::Abs(D) <= KINDA_SMALL_NUMBER)
    {
        return false;
    }

    // Normes au carré des vecteurs position (x^2 + y^2) pour calculer le centre du cercle circonscrit
    const double A2 = AX * AX + AY * AY;
    const double B2 = BX * BX + BY * BY;
    const double C2 = CX * CX + CY * CY;

    // Coordonnées (Ux, Uy) du centre du cercle circonscrit au triangle (A, B, C)
    const double Ux = (A2 * (BY - CY) + B2 * (CY - AY) + C2 * (AY - BY)) / D;
    const double Uy = (A2 * (CX - BX) + B2 * (AX - CX) + C2 * (BX - AX)) / D;

    // Rayon au carré du cercle circonscrit (distance au carré entre le centre et le sommet A)
    const double RadiusSq = FMath::Square(AX - Ux) + FMath::Square(AY - Uy);

    // Distance au carré entre le point testé P et le centre du cercle circonscrit
    const double DistSq = FMath::Square(PX - Ux) + FMath::Square(PY - Uy);

    // Strictement à l'intérieur du cercle circonscrit si la distance à P est inférieure au rayon
    return DistSq < RadiusSq;

    
    /*FMatrix Matrix(
        FPlane(A.X - D.X, A.Y - D.Y, FMath::Square(A.X - D.X) + FMath::Square(A.Y - D.Y), 0.0f),
        FPlane(B.X - D.X, B.Y - D.Y, FMath::Square(B.X - D.X) + FMath::Square(B.Y - D.Y), 0.0f),
        FPlane(C.X - D.X, C.Y - D.Y, FMath::Square(C.X - D.X) + FMath::Square(C.Y - D.Y), 0.0f),
        FPlane(0.0f, 0.0f, 0.0f, 1.0f)
    );

    return Matrix.Determinant() > 0.0f;
    */
}