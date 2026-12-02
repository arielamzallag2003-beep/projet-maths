#include "GeomHUD.h"
#include "Geom3DViewer.h"
#include "GeomVisualizer.h"
#include "Engine/Canvas.h"
#include "EngineUtils.h"

void AGeomHUD::DrawHUD()
{
	Super::DrawHUD();
	if (!Canvas)
	{
		return;
	}
	if (!Visualizer.IsValid())
	{
		for (TActorIterator<AGeomVisualizer> It(GetWorld()); It; ++It)
		{
			Visualizer = *It;
			break;
		}
	}
	if (!Viewer.IsValid())
	{
		for (TActorIterator<AGeom3DViewer> It(GetWorld()); It; ++It)
		{
			Viewer = *It;
			break;
		}
	}
	if (AGeom3DViewer* V3 = Viewer.Get(); V3 && V3->IsShown())
	{
		V3->Paint(Canvas, PlayerOwner);
		return;
	}
	if (AGeomVisualizer* V = Visualizer.Get())
	{
		V->Paint(Canvas);
	}
}
