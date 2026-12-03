#include "GeomBridge.h"
#include "Geom3DViewer.h"
#include "GeomVisualizer.h"
#include "GeomTestPlayerController.h"
#include "SWebBrowser.h"
#include "Maths_T1.h"

void UGeomBridge::Init(AGeomVisualizer* InVisualizer, AGeomTestPlayerController* InController, TSharedPtr<SWebBrowser> InBrowser)
{
	Visualizer = InVisualizer;
	Controller = InController;
	Browser = InBrowser;

	if (InVisualizer)
	{
		InVisualizer->OnPointsChanged.AddUObject(this, &UGeomBridge::MarkPointsDirty_Internal);
		InVisualizer->OnResultChanged.AddUObject(this, &UGeomBridge::MarkResultDirty_Internal);
		InVisualizer->OnConstructionChanged.AddUObject(this, &UGeomBridge::MarkConstructionDirty_Internal);
	}
}

void UGeomBridge::SetController(AGeomTestPlayerController* InController)
{
	Controller = InController;
	if (InController) InController->SetMode3D(b3D);
}

void UGeomBridge::SetViewer(AGeom3DViewer* InViewer)
{
	Viewer = InViewer;
	if (InViewer)
	{
		InViewer->OnPointsChanged.AddUObject(this, &UGeomBridge::MarkPointsDirty_Internal);
		InViewer->OnResultChanged.AddUObject(this, &UGeomBridge::MarkResultDirty_Internal);
	}
}

void UGeomBridge::SetMode3D(bool bEnabled)
{
	AGeom3DViewer* V3 = Viewer.Get();
	if (!V3) return;
	b3D = bEnabled;
	V3->SetShown(bEnabled);
	if (AGeomTestPlayerController* C = Controller.Get()) C->SetMode3D(bEnabled);
	if (bEnabled && !bFramed3D)
	{
		bFramed3D = true;
		V3->FrameAll();
	}
	LastSentHover = INDEX_NONE - 1;
	bPointsDirty = bResultDirty = true;
	SinceLastPush = 1.f;
}

void UGeomBridge::Exec(const FString& Script) const
{
	if (TSharedPtr<SWebBrowser> B = Browser.Pin())
	{
		B->ExecuteJavascript(Script);
	}
}

void UGeomBridge::Flush(float DeltaSeconds)
{
	if (!bReady) return;
	SinceLastPush += DeltaSeconds;
	SinceLastCursor += DeltaSeconds;

	AGeomVisualizer* V = Visualizer.Get();
	AGeom3DViewer* V3 = b3D ? Viewer.Get() : nullptr;
	if ((V || V3) && (bPointsDirty || bResultDirty || bConstructionDirty) && SinceLastPush >= 0.05f)
	{
		if (bPointsDirty) Exec(FString::Printf(TEXT("window.onGeomPoints&&window.onGeomPoints(%s)"), V3 ? *V3->PointsToJson() : *V->PointsToJson()));
		if (bResultDirty) Exec(FString::Printf(TEXT("window.onGeomResult&&window.onGeomResult(%s)"), V3 ? *V3->ResultToJson() : *V->ResultToJson()));
		if (bConstructionDirty && V) Exec(FString::Printf(TEXT("window.onGeomConstruction&&window.onGeomConstruction(%s)"), *V->ConstructionToJson()));
		bPointsDirty = bResultDirty = bConstructionDirty = false;
		SinceLastPush = 0.f;
	}

	// Point survolé : la page affiche ses informations
	const int32 Hover = V3 ? V3->HoverId : V ? V->HoverId : INDEX_NONE;
	if (Hover != LastSentHover)
	{
		LastSentHover = Hover;
		Exec(FString::Printf(TEXT("window.onGeomHover&&window.onGeomHover(%d)"), LastSentHover));
	}

	AGeomTestPlayerController* C = Controller.Get();
	if (C && !b3D && SinceLastCursor >= 0.1f)
	{
		const FVector2D Cursor = C->GetCursorOnPlane();
		if (!Cursor.Equals(LastSentCursor, 0.5))
		{
			Exec(FString::Printf(TEXT("window.onGeomCursor&&window.onGeomCursor(%.0f,%.0f)"), Cursor.X, Cursor.Y));
			LastSentCursor = Cursor;
		}
		SinceLastCursor = 0.f;
	}
}

void UGeomBridge::PushState()
{
	Exec(FString::Printf(TEXT("window.onGeomState&&window.onGeomState({\"algo\":\"%s\",\"tool\":\"%s\",\"kernel\":%s})"),
		*Algorithm, *Tool, bKernel ? TEXT("true") : TEXT("false")));
}

void UGeomBridge::SetUiScale(float Scale)
{
	UiScale = Scale;
	if (bReady)
	{
		// CEF applique en plus l'échelle d'affichage de Windows (devicePixelRatio) : on la retire
		// pour que la page garde la taille du panneau, sinon elle déborde et se fait rogner.
		Exec(FString::Printf(TEXT("document.documentElement.style.setProperty('--ui-scale',String(%.3f/(window.devicePixelRatio||1)))"), UiScale));
	}
}

void UGeomBridge::PushShortcut(const FString& Name)
{
	if (Name.StartsWith(TEXT("tool:"))) Tool = Name.Mid(5);
	Exec(FString::Printf(TEXT("window.onGeomShortcut&&window.onGeomShortcut(\"%s\")"), *Name));
}

// ---------------------------------------------------------------- Appels de la page

void UGeomBridge::Ready()
{
	bReady = true;
	UE_LOG(LogMaths_T1, Log, TEXT("Panneau web prêt."));
	PushState();
	SetUiScale(UiScale);
	bPointsDirty = bResultDirty = bConstructionDirty = true;
	SinceLastPush = 1.f; // envoi immédiat au prochain Flush
}

void UGeomBridge::SetAlgorithm(const FString& Id)
{
	EGeomAlgorithm A = EGeomAlgorithm::Jarvis;
	if (Id == TEXT("jarvis")) A = EGeomAlgorithm::Jarvis;
	else if (Id == TEXT("graham")) A = EGeomAlgorithm::Graham;
	else if (Id == TEXT("incr")) A = EGeomAlgorithm::Incremental;
	else if (Id == TEXT("delaunay")) A = EGeomAlgorithm::Delaunay;
	else if (Id == TEXT("voronoi")) A = EGeomAlgorithm::Voronoi;
	else if (Id == TEXT("hull3d") || Id == TEXT("tet3d"))
	{
		Algorithm = Id;
		if (AGeom3DViewer* V3 = Viewer.Get()) V3->SetTetrahedraMode(Id == TEXT("tet3d"));
		SetMode3D(true);
		return;
	}
	else { UE_LOG(LogMaths_T1, Warning, TEXT("Algorithme inconnu : %s"), *Id); return; }

	Algorithm = Id;
	if (b3D) SetMode3D(false);
	if (AGeomVisualizer* V = Visualizer.Get()) V->SetAlgorithm(A);
}

void UGeomBridge::SetPoints3D(const FString& Packed)
{
	TArray<int32> Ids;
	TArray<FVector> Positions;
	TArray<FString> Items;
	Packed.ParseIntoArray(Items, TEXT(";"));
	for (const FString& Item : Items)
	{
		TArray<FString> V;
		Item.ParseIntoArray(V, TEXT(","));
		if (V.Num() == 4)
		{
			Ids.Add(FCString::Atoi(*V[0]));
			Positions.Emplace(FCString::Atod(*V[1]), FCString::Atod(*V[2]), FCString::Atod(*V[3]));
		}
	}
	if (AGeom3DViewer* V3 = Viewer.Get()) V3->SetAllPoints(Ids, Positions);
}

void UGeomBridge::SetCoplanar(bool bEnabled)
{
	if (AGeom3DViewer* V3 = Viewer.Get()) V3->SetResolveCoplanar(bEnabled);
}

void UGeomBridge::SetTexture(const FString& Name)
{
	if (AGeom3DViewer* V3 = Viewer.Get()) V3->SetTexture(Name);
}

void UGeomBridge::SetPoints(const FString& Packed)
{
	TArray<int32> Ids;
	TArray<FVector2D> Positions;
	TArray<FString> Items;
	Packed.ParseIntoArray(Items, TEXT(";"));
	for (const FString& Item : Items)
	{
		TArray<FString> V;
		Item.ParseIntoArray(V, TEXT(","));
		if (V.Num() == 3)
		{
			Ids.Add(FCString::Atoi(*V[0]));
			Positions.Emplace(FCString::Atod(*V[1]), FCString::Atod(*V[2]));
		}
	}
	if (AGeomVisualizer* Vis = Visualizer.Get()) Vis->SetAllPoints(Ids, Positions);
}

void UGeomBridge::SetLayer(const FString& Name, bool bVisible)
{
	if (AGeomVisualizer* V = Visualizer.Get()) V->SetLayer(Name, bVisible);
	if (AGeom3DViewer* V3 = Viewer.Get()) V3->SetLayer(Name, bVisible);
}

void UGeomBridge::SetTool(const FString& InTool)
{
	Tool = InTool;
	AGeomTestPlayerController* C = Controller.Get();
	if (!C) return;
	if (InTool == TEXT("move")) C->SetTool(EGeomTool::Move);
	else if (InTool == TEXT("del")) C->SetTool(EGeomTool::Delete);
	else C->SetTool(EGeomTool::Add);
}

void UGeomBridge::SetKernelMode(bool bEnabled)
{
	bKernel = bEnabled;
	if (AGeomVisualizer* V = Visualizer.Get()) V->SetKernelMode(bEnabled);
}

void UGeomBridge::SetOverlay(const FString& Name, const FString& Packed, const FString& ColorHex)
{
	if (AGeomVisualizer* V = Visualizer.Get()) V->SetOverlay(Name, Packed, FColor::FromHex(ColorHex));
}

void UGeomBridge::SetConstruction(bool bOn, int32 SiteId, int32 Step)
{
	if (AGeomVisualizer* V = Visualizer.Get()) V->SetConstruction(bOn, SiteId, Step);
}

void UGeomBridge::FrameAll()
{
	if (AGeomTestPlayerController* C = Controller.Get()) C->FrameAll();
}

void UGeomBridge::TogglePanel()
{
	if (OnTogglePanel) OnTogglePanel();
}

void UGeomBridge::Recompute()
{
	if (b3D)
	{
		if (AGeom3DViewer* V3 = Viewer.Get()) V3->Recompute();
		return;
	}
	if (AGeomVisualizer* V = Visualizer.Get()) V->Recompute();
}

void UGeomBridge::Log(const FString& Message)
{
	UE_LOG(LogMaths_T1, Log, TEXT("[Web] %s"), *Message);
}
