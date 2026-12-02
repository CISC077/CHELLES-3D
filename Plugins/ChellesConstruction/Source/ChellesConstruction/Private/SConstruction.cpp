// CHELLES 3D - Mode CONSTRUCTION : HUD. Palette du lobby (bleu nuit, bleu roi, blanc, jaune d'accent), plaques blanches penchees.
// Disposition propre a CHELLES 3D : outils empiles en colonne a droite, materiaux dessous, aide en bas a gauche.
#include "SConstruction.h"
#include "ConstructionChelles.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Text/STextBlock.h"
#include "Styling/CoreStyle.h"
#include "Rendering/DrawElements.h"
#include "Math/TransformCalculus2D.h"

namespace ChellesConstructionHud
{
	const FLinearColor Nuit(0.010f, 0.025f, 0.110f, 1.f);
	const FLinearColor BleuRoi(0.030f, 0.130f, 0.380f, 1.f);
	const FLinearColor Jaune(1.000f, 0.880f, 0.050f, 1.f);
	const FLinearColor BlancHud(0.96f, 0.97f, 1.f, 1.f);

	FLinearColor Transparence(const FLinearColor& C, float A) { return FLinearColor(C.R, C.G, C.B, A); }
	FSlateFontInfo Grasse(int32 Taille) { return FCoreStyle::GetDefaultFontStyle(TEXT("Bold"), Taille); }
	FSlateFontInfo Simple(int32 Taille) { return FCoreStyle::GetDefaultFontStyle(TEXT("Regular"), Taille); }
	const FSlateBrush* Pinceau() { return FCoreStyle::Get().GetBrush(TEXT("WhiteBrush")); }
	FSlateRenderTransform Penche() { return FSlateRenderTransform(FShear2D(-0.18f, 0.f)); }
}

using namespace ChellesConstructionHud;

void SHudConstruction::Construct(const FArguments& InArgs)
{
	Chef = InArgs._Chef;
	TWeakObjectPtr<AConstructionChelles> C = Chef;
	// Regle CHELLES 3D (02/12) : un widget plein ecran ne doit jamais attraper la souris
	SetVisibility(EVisibility::HitTestInvisible);

	TSharedRef<SVerticalBox> Colonne = SNew(SVerticalBox);
	Colonne->AddSlot().AutoHeight().HAlign(HAlign_Right).Padding(FMargin(0.f, 0.f, 0.f, 8.f))
	[
		SNew(SBorder)
		.BorderImage(Pinceau())
		.BorderBackgroundColor(Jaune)
		.Padding(FMargin(16.f, 4.f))
		.RenderTransform(Penche())
		.RenderTransformPivot(FVector2D(0.5f, 0.5f))
		[
			SNew(STextBlock)
			.Text(FText::FromString(TEXT("CONSTRUCTION")))
			.Font(Grasse(20))
			.ColorAndOpacity(Nuit)
		]
	];
	for (int32 i = 0; i < ChellesConstruction::NombreOutils; ++i)
	{
		Colonne->AddSlot().AutoHeight().HAlign(HAlign_Right).Padding(FMargin(0.f, 3.f))[ PlaqueOutil(i) ];
	}
	Colonne->AddSlot().AutoHeight().HAlign(HAlign_Right).Padding(FMargin(0.f, 14.f, 0.f, 4.f))
	[
		SNew(STextBlock)
		.Text(FText::FromString(TEXT("MAT\u00C9RIAUX  (clic droit)")))
		.Font(Grasse(12))
		.ColorAndOpacity(Transparence(BlancHud, 0.8f))
		.ShadowOffset(FVector2D(1.f, 1.f))
	];
	for (int32 i = 0; i < ChellesConstruction::NombreMateriaux; ++i)
	{
		Colonne->AddSlot().AutoHeight().HAlign(HAlign_Right).Padding(FMargin(0.f, 2.f))[ LigneMateriau(i) ];
	}
	Colonne->AddSlot().AutoHeight().HAlign(HAlign_Right).Padding(FMargin(0.f, 8.f, 0.f, 0.f))
	[
		SNew(STextBlock)
		.Text_Lambda([C]()
		{
			return FText::FromString(C.IsValid() ? FString::Printf(TEXT("%d morceaux pos\u00E9s"), C->NombrePieces()) : FString());
		})
		.Font(Simple(12))
		.ColorAndOpacity(Transparence(BlancHud, 0.75f))
		.ShadowOffset(FVector2D(1.f, 1.f))
	];

	auto Ligne = [](TFunction<FText()> Texte, const FLinearColor& Couleur, int32 Taille, bool bGras)
	{
		return SNew(STextBlock)
			.Text_Lambda(MoveTemp(Texte))
			.Font(bGras ? Grasse(Taille) : Simple(Taille))
			.ColorAndOpacity(Couleur)
			.Justification(ETextJustify::Left)
			.AutoWrapText(true);
	};

	ChildSlot
	[
		SNew(SOverlay)
		+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)
		[
			SNew(SViseurConstruction)
			.Visibility_Lambda([C]() { return (C.IsValid() && C->OutilEnMain()) ? EVisibility::HitTestInvisible : EVisibility::Collapsed; })
		]
		+ SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Center).Padding(FMargin(0.f, 0.f, 34.f, 0.f))
		[
			SNew(SBorder)
			.BorderImage(FCoreStyle::Get().GetBrush(TEXT("NoBorder")))
			.Padding(FMargin(0.f))
			.ColorAndOpacity_Lambda([C]() { return FLinearColor(1.f, 1.f, 1.f, (C.IsValid() && C->OutilEnMain()) ? 1.f : 0.45f); })
			[
				Colonne
			]
		]
		+ SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Bottom).Padding(FMargin(28.f, 0.f, 0.f, 150.f))
		[
			SNew(SBox)
			.MaxDesiredWidth(760.f)
			[
				SNew(SBorder)
				.BorderImage(Pinceau())
				.BorderBackgroundColor(Transparence(Nuit, 0.72f))
				.Padding(FMargin(14.f, 10.f))
				[
					SNew(SVerticalBox)
					+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Left)
					[
						Ligne([C]() { return FText::FromString(C.IsValid() ? C->TexteAide() : FString()); }, Transparence(BlancHud, 0.9f), 13, false)
					]
					+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Left).Padding(FMargin(0.f, 4.f, 0.f, 0.f))
					[
						Ligne([C]() { return FText::FromString(C.IsValid() ? C->TexteCible() : FString()); }, Transparence(BlancHud, 0.75f), 13, true)
					]
					+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Left).Padding(FMargin(0.f, 4.f, 0.f, 0.f))
					[
						Ligne([C]() { return FText::FromString(C.IsValid() ? C->TexteMessage() : FString()); }, Jaune, 15, true)
					]
				]
			]
		]
	];
}

TSharedRef<SWidget> SHudConstruction::PlaqueOutil(int32 Index)
{
	TWeakObjectPtr<AConstructionChelles> C = Chef;
	auto Choisi = [C, Index]() { return C.IsValid() && C->GetOutil() == Index; };
	return SNew(SBox)
		.WidthOverride_Lambda([Choisi]() { return FOptionalSize(Choisi() ? 190.f : 160.f); })
		[
			SNew(SBorder)
			.BorderImage(Pinceau())
			.BorderBackgroundColor_Lambda([Choisi]() { return Choisi() ? Jaune : Transparence(BlancHud, 0.88f); })
			.Padding(FMargin(12.f, 5.f))
			.RenderTransform(Penche())
			.RenderTransformPivot(FVector2D(0.5f, 0.5f))
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(FMargin(0.f, 0.f, 10.f, 0.f))
				[
					SNew(SBorder)
					.BorderImage(Pinceau())
					.BorderBackgroundColor(BleuRoi)
					.Padding(FMargin(7.f, 1.f))
					[
						SNew(STextBlock)
						.Text(FText::AsNumber(Index + 1))
						.Font(Grasse(14))
						.ColorAndOpacity(BlancHud)
					]
				]
				+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)
				[
					SNew(STextBlock)
					.Text(FText::FromString(ChellesConstruction::NomOutil(Index)))
					.Font_Lambda([Choisi]() { return Grasse(Choisi() ? 19 : 15); })
					.ColorAndOpacity(Nuit)
				]
			]
		];
}

TSharedRef<SWidget> SHudConstruction::LigneMateriau(int32 Index)
{
	TWeakObjectPtr<AConstructionChelles> C = Chef;
	auto Choisi = [C, Index]() { return C.IsValid() && C->GetMateriauChoisi() == Index; };
	const FLinearColor Teinte = ChellesConstruction::CouleurMateriau(Index) * 1.6f;
	return SNew(SBorder)
		.BorderImage(Pinceau())
		.BorderBackgroundColor_Lambda([Choisi]() { return Choisi() ? Jaune : Transparence(Nuit, 0.7f); })
		.Padding(FMargin(3.f))
		[
			SNew(SBorder)
			.BorderImage(Pinceau())
			.BorderBackgroundColor(Transparence(Nuit, 0.85f))
			.Padding(FMargin(8.f, 3.f))
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(FMargin(0.f, 0.f, 8.f, 0.f))
				[
					SNew(SBox).WidthOverride(16.f).HeightOverride(16.f)
					[
						SNew(SBorder).BorderImage(Pinceau()).BorderBackgroundColor(FLinearColor(Teinte.R, Teinte.G, Teinte.B, 1.f))
					]
				]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
				[
					SNew(SBox).WidthOverride(90.f)
					[
						SNew(STextBlock)
						.Text(FText::FromString(ChellesConstruction::NomMateriau(Index)))
						.Font(Grasse(13))
						.ColorAndOpacity_Lambda([Choisi]() { return FSlateColor(Choisi() ? Jaune : BlancHud); })
					]
				]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
				[
					SNew(SBox).WidthOverride(52.f)
					[
						SNew(STextBlock)
						.Text_Lambda([C, Index]()
						{
							if (!C.IsValid())
							{
								return FText::GetEmpty();
							}
							return C->StockInfini() ? FText::FromString(TEXT("\u221E")) : FText::AsNumber(C->GetStock(Index));
						})
						.Font(Grasse(15))
						.ColorAndOpacity_Lambda([C, Index]()
						{
							const bool bManque = C.IsValid() && !C->StockInfini() && C->GetStock(Index) < C->GetCout();
							return FSlateColor(bManque ? FLinearColor(1.f, 0.25f, 0.2f) : BlancHud);
						})
						.Justification(ETextJustify::Right)
					]
				]
			]
		];
}

int32 SViseurConstruction::OnPaint(const FPaintArgs&, const FGeometry& Geometrie, const FSlateRect&,
	FSlateWindowElementList& Sortie, int32 Couche, const FWidgetStyle&, bool) const
{
	const FVector2D M = Geometrie.GetLocalSize() * 0.5f;
	const float Bras = 9.f;
	const float Trou = 4.f;
	const FVector2D Directions[] = { FVector2D(1.f, 0.f), FVector2D(-1.f, 0.f), FVector2D(0.f, 1.f), FVector2D(0.f, -1.f) };
	for (const FVector2D& D : Directions)
	{
		TArray<FVector2D> Trait;
		Trait.Add(M + D * Trou);
		Trait.Add(M + D * (Trou + Bras));
		FSlateDrawElement::MakeLines(Sortie, Couche, Geometrie.ToPaintGeometry(), Trait, ESlateDrawEffect::None, BlancHud, true, 2.f);
	}
	TArray<FVector2D> Point;
	Point.Add(M - FVector2D(1.5f, 0.f));
	Point.Add(M + FVector2D(1.5f, 0.f));
	FSlateDrawElement::MakeLines(Sortie, Couche + 1, Geometrie.ToPaintGeometry(), Point, ESlateDrawEffect::None, Jaune, true, 3.f);
	return Couche + 1;
}
