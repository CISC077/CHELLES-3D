// CHELLES 3D - Mode CONSTRUCTION : HUD (Slate, sans asset). Style lobby bleu CHELLES 3D, barre d'outils en COLONNE a droite.
#pragma once

#include "CoreMinimal.h"
#include "Widgets/DeclarativeSyntaxSupport.h"
#include "Widgets/SCompoundWidget.h"
#include "Widgets/SLeafWidget.h"

class AConstructionChelles;

/** HUD du mode CONSTRUCTION. Ne prend jamais la souris (HitTestInvisible) : les menus restent cliquables. */
class SHudConstruction : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SHudConstruction) {}
		SLATE_ARGUMENT(TWeakObjectPtr<AConstructionChelles>, Chef)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);

private:
	TSharedRef<SWidget> PlaqueOutil(int32 Index);
	TSharedRef<SWidget> LigneMateriau(int32 Index);

	TWeakObjectPtr<AConstructionChelles> Chef;
};

/** Viseur du mode CONSTRUCTION (croix blanche, point jaune). */
class SViseurConstruction : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(SViseurConstruction) {}
	SLATE_END_ARGS()

	void Construct(const FArguments&) {}
	virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D(28.f, 28.f); }
	virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& Geometrie, const FSlateRect& Clip,
		FSlateWindowElementList& Sortie, int32 Couche, const FWidgetStyle& Style, bool bParentEnabled) const override;
};
