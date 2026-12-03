#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "GeomBridge.generated.h"

class AGeomVisualizer;
class AGeom3DViewer;
class AGeomTestPlayerController;
class SWebBrowser;

/**
 * Pont entre la page web et la scène de test.
 *
 * Page -> C++ : l'objet est lié sous le nom « geom » (SWebBrowser::BindUObject).
 *   Dans la page : window.ue.geom.setalgorithm("graham"). Unreal met les noms
 *   en minuscules et chaque appel renvoie une Promise.
 * C++ -> page : ExecuteJavascript appelle window.onGeomPoints / onGeomResult /
 *   onGeomState / onGeomCursor / onGeomShortcut / onGeomConstruction.
 *
 * Les envois vers la page sont regroupés (Flush, 20 fois par seconde au plus) :
 * le navigateur intégré repeint sur le CPU, inutile de lui envoyer chaque frame.
 */
UCLASS()
class MATHS_T1_API UGeomBridge : public UObject
{
	GENERATED_BODY()

public:
	void Init(AGeomVisualizer* InVisualizer, AGeomTestPlayerController* InController, TSharedPtr<SWebBrowser> InBrowser);

	void SetController(AGeomTestPlayerController* InController);

	/** Vue 3D (algorithme "hull3d") : ses points et son résultat remplacent ceux de la scène 2D. */
	void SetViewer(AGeom3DViewer* InViewer);
	bool Is3D() const { return b3D; }

	/** À appeler à chaque tick : envoie ce qui a changé. */
	void Flush(float DeltaSeconds);

	void PushShortcut(const FString& Name);

	bool IsReady() const { return bReady; }

	/** Échelle de l'interface transmise à la page (variable CSS --ui-scale). */
	void SetUiScale(float Scale);

	// ---- Appelées par la page (JavaScript) ----

	/** La page est chargée : on lui envoie l'état complet. */
	UFUNCTION()
	void Ready();

	/** "jarvis" | "graham" | "incr" | "delaunay" | "voronoi" | "hull3d" */
	UFUNCTION()
	void SetAlgorithm(const FString& Id);

	/** Remplace tous les points. Format : "id,x,y;id,x,y;..." */
	UFUNCTION()
	void SetPoints(const FString& Packed);

	/** Points de la vue 3D, repère du cours. Format : "id,x,y,z;id,x,y,z;..." */
	UFUNCTION()
	void SetPoints3D(const FString& Packed);

	/** Vue 3D : appeler ResolveCoplanarFaces (partie 2) après l'enveloppe. */
	UFUNCTION()
	void SetCoplanar(bool bEnabled);

	/** Vue 3D : texture des faces, "grille" ou le nom d'une texture de /Game/UI/Textures (T_Bois…). */
	UFUNCTION()
	void SetTexture(const FString& Name);

	/** Calques dessinés par le C++ : "hull", "edges", "labels", "grid" ; en 3D "faces", "wire", "normals", "ground", "texture", "spin". */
	UFUNCTION()
	void SetLayer(const FString& Name, bool bVisible);

	/** "add" | "move" | "del" */
	UFUNCTION()
	void SetTool(const FString& Tool);

	/** Delaunay uniquement : ajout / suppression via DelaunayKernel_AddPoint / RemovePoint. */
	UFUNCTION()
	void SetKernelMode(bool bEnabled);

	/** Calque calculé par la page. Format : "x1,y1,x2,y2;..." ; chaîne vide = retirer. Couleur "#RRGGBB". */
	UFUNCTION()
	void SetOverlay(const FString& Name, const FString& Packed, const FString& ColorHex);

	/**
	 * Voronoï : construction pas à pas d'une région. SiteId <= 0 garde le site courant,
	 * un nouveau site repart de l'étape 0. Réponse : window.onGeomConstruction({...}).
	 */
	UFUNCTION()
	void SetConstruction(bool bOn, int32 SiteId, int32 Step);

	UFUNCTION()
	void FrameAll();

	/** Masque ou affiche le panneau (comme la touche H dans le niveau). */
	UFUNCTION()
	void TogglePanel();

	/** Branché par le GameMode, qui possède le panneau. */
	TFunction<void()> OnTogglePanel;

	UFUNCTION()
	void Recompute();

	/** Écrit un message de la page dans le journal Unreal (LogMaths_T1). */
	UFUNCTION()
	void Log(const FString& Message);

private:
	TWeakObjectPtr<AGeomVisualizer> Visualizer;
	TWeakObjectPtr<AGeom3DViewer> Viewer;
	TWeakObjectPtr<AGeomTestPlayerController> Controller;
	TWeakPtr<SWebBrowser> Browser;

	bool bReady = false;
	bool bPointsDirty = false;
	bool bResultDirty = false;
	bool bConstructionDirty = false;
	float SinceLastPush = 0.f;
	float SinceLastCursor = 0.f;
	FVector2D LastSentCursor = FVector2D(1e30, 1e30);
	FString Algorithm = TEXT("jarvis");
	FString Tool = TEXT("add");
	bool bKernel = false;
	bool b3D = false;
	bool bFramed3D = false;
	float UiScale = 1.f;
	int32 LastSentHover = INDEX_NONE;

	void MarkPointsDirty_Internal() { bPointsDirty = true; }
	void MarkResultDirty_Internal() { bResultDirty = true; }
	void MarkConstructionDirty_Internal() { bConstructionDirty = true; }
	void Exec(const FString& Script) const;
	void PushState();
	void SetMode3D(bool bEnabled);
};
