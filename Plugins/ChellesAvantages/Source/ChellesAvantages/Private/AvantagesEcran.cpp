// CHELLES 3D - Avantages : ecran (3 cartes a choisir, bandeau de la carte en cours, annonce), Slate
#include "AvantagesChelles.h"

#include "Brushes/SlateColorBrush.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

namespace
{
	const FLinearColor OrAvantage(1.f, 0.78f, 0.2f, 1.f);
	const FLinearColor CyanAvantage(0.3f, 0.9f, 1.f, 1.f);

	const FSlateBrush* FondAvantage()
	{
		static FSlateColorBrush Fond(FLinearColor::White);
		return &Fond;
	}

	float OpaciteAvantage(float Age)
	{
		return Age < 3.f ? 1.f : FMath::Clamp(3.5f - Age, 0.f, 1.f) * 2.f;
	}
}

TSharedRef<SWidget> AAvantagesChelles::CreerFenetre()
{
	TWeakObjectPtr<AAvantagesChelles> Moi(this);
	TSharedRef<SHorizontalBox> Rangee = SNew(SHorizontalBox);
	for (int32 i = 0; i < CartesLocales.Num() && i < 3; ++i)
	{
		const uint8 Carte = CartesLocales[i];
		const bool bPuissante = (PuissantesLocales & (1 << i)) != 0;
		const FLinearColor Bord = bPuissante ? OrAvantage : CyanAvantage;
		Rangee->AddSlot()
		.AutoWidth()
		.Padding(FMargin(12.f, 0.f))
		[
			SNew(SBox)
			.WidthOverride(230.f)
			.HeightOverride(250.f)
			[
				SNew(SButton)
				.ButtonColorAndOpacity(Bord)
				.ContentPadding(FMargin(4.f))
				.OnClicked_Lambda([Moi, i]()
				{
					if (Moi.IsValid())
					{
						Moi->Cliquer(i);
					}
					return FReply::Handled();
				})
				[
					SNew(SBorder)
					.BorderImage(FondAvantage())
					.BorderBackgroundColor(FLinearColor(0.03f, 0.04f, 0.08f, 0.95f))
					.Padding(FMargin(12.f))
					[
						SNew(SVerticalBox)
						+ SVerticalBox::Slot()
						.AutoHeight()
						.HAlign(HAlign_Center)
						[
							SNew(STextBlock)
							.Font(FCoreStyle::GetDefaultFontStyle("Bold", 12))
							.ColorAndOpacity(FSlateColor(OrAvantage))
							.Text(FText::FromString(bPuissante ? TEXT("PUISSANTE") : TEXT(" ")))
						]
						+ SVerticalBox::Slot()
						.AutoHeight()
						.HAlign(HAlign_Center)
						.Padding(FMargin(0.f, 18.f, 0.f, 18.f))
						[
							SNew(STextBlock)
							.Font(FCoreStyle::GetDefaultFontStyle("Bold", 22))
							.ColorAndOpacity(FSlateColor(Bord))
							.Text(FText::FromString(NomCarte(Carte)))
						]
						+ SVerticalBox::Slot()
						.FillHeight(1.f)
						.HAlign(HAlign_Center)
						[
							SNew(STextBlock)
							.Font(FCoreStyle::GetDefaultFontStyle("Regular", 14))
							.ColorAndOpacity(FSlateColor(FLinearColor::White))
							.Justification(ETextJustify::Center)
							.AutoWrapText(true)
							.Text(FText::FromString(TexteCarte(Carte, bPuissante)))
						]
					]
				]
			]
		];
	}

	return SNew(SOverlay)
		+ SOverlay::Slot()
		.HAlign(HAlign_Fill)
		.VAlign(VAlign_Fill)
		[
			SNew(SBorder)
			.BorderImage(FondAvantage())
			.BorderBackgroundColor(FLinearColor(0.f, 0.f, 0.f, 0.45f))
			.HAlign(HAlign_Center)
			.VAlign(VAlign_Center)
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot()
				.AutoHeight()
				.HAlign(HAlign_Center)
				.Padding(FMargin(0.f, 0.f, 0.f, 18.f))
				[
					SNew(STextBlock)
					.Font(FCoreStyle::GetDefaultFontStyle("Bold", 26))
					.ShadowOffset(FVector2D(2.f, 2.f))
					.ColorAndOpacity(FSlateColor(FLinearColor::White))
					.Text_Lambda([Moi]()
					{
						const int32 S = Moi.IsValid() ? FMath::CeilToInt(Moi->SecondesPourChoisir()) : 0;
						return FText::FromString(FString::Printf(TEXT("CHOISIS TON AVANTAGE  (%d s)"), S));
					})
				]
				+ SVerticalBox::Slot()
				.AutoHeight()
				.HAlign(HAlign_Center)
				[
					Rangee
				]
				+ SVerticalBox::Slot()
				.AutoHeight()
				.HAlign(HAlign_Center)
				.Padding(FMargin(0.f, 14.f, 0.f, 0.f))
				[
					SNew(STextBlock)
					.Font(FCoreStyle::GetDefaultFontStyle("Regular", 13))
					.ColorAndOpacity(FSlateColor(FLinearColor(0.8f, 0.8f, 0.8f)))
					.Text(FText::FromString(TEXT("Clique sur une carte. Elle dure jusqu'\u00E0 ta mort ou la manche suivante.\nChaque mort donne un point de compensation : au prochain tirage, une carte devient PUISSANTE.")))
					.Justification(ETextJustify::Center)
				]
			]
		];
}

void AAvantagesChelles::CreerEcran()
{
	UWorld* W = GetWorld();
	UGameViewportClient* VueJeu = W ? W->GetGameViewport() : nullptr;
	if (!VueJeu || Ecran.IsValid())
	{
		return;
	}
	TWeakObjectPtr<AAvantagesChelles> Moi(this);
	Ecran = SNew(SOverlay)
		.Visibility(EVisibility::HitTestInvisible)

		// ---- Carte en cours : a gauche, au-dessus de la barre de vie
		+ SOverlay::Slot()
		.HAlign(HAlign_Left)
		.VAlign(VAlign_Bottom)
		.Padding(FMargin(22.f, 0.f, 0.f, 170.f))
		[
			SNew(STextBlock)
			.Font(FCoreStyle::GetDefaultFontStyle("Bold", 12))
			.ShadowOffset(FVector2D(1.f, 1.f))
			.ShadowColorAndOpacity(FLinearColor(0.f, 0.f, 0.f, 0.8f))
			.ColorAndOpacity(FSlateColor(OrAvantage))
			.Visibility_Lambda([Moi]()
			{
				return (Moi.IsValid() && Moi->EcranVisible()) ? EVisibility::HitTestInvisible : EVisibility::Collapsed;
			})
			.Text_Lambda([Moi]()
			{
				return Moi.IsValid() ? FText::FromString(Moi->TexteBandeau()) : FText::GetEmpty();
			})
		]

		// ---- Annonce de la carte choisie : en haut au milieu
		+ SOverlay::Slot()
		.HAlign(HAlign_Center)
		.VAlign(VAlign_Top)
		.Padding(FMargin(0.f, 110.f, 0.f, 0.f))
		[
			SNew(STextBlock)
			.Font(FCoreStyle::GetDefaultFontStyle("Bold", 22))
			.ShadowOffset(FVector2D(2.f, 2.f))
			.ShadowColorAndOpacity(FLinearColor(0.f, 0.f, 0.f, 0.8f))
			.Visibility_Lambda([Moi]()
			{
				return (Moi.IsValid() && Moi->EcranVisible() && Moi->AgeDeLAnnonce() < 3.5f && !Moi->TexteAnnonce().IsEmpty())
					? EVisibility::HitTestInvisible : EVisibility::Collapsed;
			})
			.ColorAndOpacity_Lambda([Moi]()
			{
				FLinearColor C = OrAvantage;
				C.A = Moi.IsValid() ? FMath::Min(1.f, OpaciteAvantage(Moi->AgeDeLAnnonce())) : 0.f;
				return FSlateColor(C);
			})
			.Text_Lambda([Moi]()
			{
				return Moi.IsValid() ? FText::FromString(Moi->TexteAnnonce()) : FText::GetEmpty();
			})
		];
	VueJeu->AddViewportWidgetContent(Ecran.ToSharedRef(), 5);
}

void AAvantagesChelles::RetirerEcran()
{
	if (!Ecran.IsValid())
	{
		return;
	}
	UWorld* W = GetWorld();
	if (UGameViewportClient* VueJeu = W ? W->GetGameViewport() : nullptr)
	{
		VueJeu->RemoveViewportWidgetContent(Ecran.ToSharedRef());
	}
	Ecran.Reset();
}
