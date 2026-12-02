// CHELLES 3D - Caisse du temps de jeu : ecran (compteur a droite sous les pieces, annonce en haut), Slate
#include "CaisseTempsChelles.h"

#include "Brushes/SlateColorBrush.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Notifications/SProgressBar.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

namespace
{
	const FSlateBrush* FondCaisse()
	{
		static FSlateColorBrush Fond(FLinearColor::White);
		return &Fond;
	}

	/** Opacite de l'annonce : 7 s a l'ecran, s'efface la derniere seconde. */
	float OpaciteAnnonce(float Age)
	{
		return Age < 6.f ? 1.f : FMath::Clamp(7.f - Age, 0.f, 1.f);
	}
}

void ACaisseTempsChelles::CreerEcran()
{
	UWorld* W = GetWorld();
	UGameViewportClient* VueJeu = W ? W->GetGameViewport() : nullptr;
	if (!VueJeu || Ecran.IsValid())
	{
		return;
	}
	TWeakObjectPtr<ACaisseTempsChelles> Moi(this);
	Ecran = SNew(SOverlay)
		.Visibility(EVisibility::HitTestInvisible)

		// ---- Compteur : a droite, juste sous le compteur de pieces (ChellesCommerces)
		+ SOverlay::Slot()
		.HAlign(HAlign_Right)
		.VAlign(VAlign_Center)
		.Padding(FMargin(0.f, 70.f, 22.f, 0.f))
		[
			SNew(SBorder)
			.BorderImage(FondCaisse())
			.BorderBackgroundColor(FLinearColor(0.02f, 0.03f, 0.06f, 0.6f))
			.Padding(FMargin(12.f, 5.f, 12.f, 7.f))
			.Visibility_Lambda([Moi]()
			{
				return (Moi.IsValid() && Moi->EcranVisible()) ? EVisibility::HitTestInvisible : EVisibility::Collapsed;
			})
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot()
				.AutoHeight()
				.HAlign(HAlign_Right)
				[
					SNew(STextBlock)
					.Font(FCoreStyle::GetDefaultFontStyle("Bold", 13))
					.ShadowOffset(FVector2D(1.f, 1.f))
					.ShadowColorAndOpacity(FLinearColor(0.f, 0.f, 0.f, 0.8f))
					.ColorAndOpacity_Lambda([Moi]()
					{
						return FSlateColor(Moi.IsValid() ? Moi->CouleurCompteur() : FLinearColor::White);
					})
					.Text_Lambda([Moi]()
					{
						return Moi.IsValid() ? FText::FromString(Moi->TexteCompteur()) : FText::GetEmpty();
					})
				]
				+ SVerticalBox::Slot()
				.AutoHeight()
				.Padding(FMargin(0.f, 4.f, 0.f, 0.f))
				[
					SNew(SBox)
					.HeightOverride(5.f)
					.MinDesiredWidth(190.f)
					[
						SNew(SProgressBar)
						.BorderPadding(FVector2D(0.f, 0.f))
						.Percent_Lambda([Moi]()
						{
							return TOptional<float>(Moi.IsValid() ? Moi->Progression() : 0.f);
						})
						.FillColorAndOpacity_Lambda([Moi]()
						{
							return FSlateColor(Moi.IsValid() ? Moi->CouleurCompteur() : FLinearColor::White);
						})
					]
				]
			]
		]

		// ---- Annonce : en haut au milieu (caisse arrivee, caisse ouverte)
		+ SOverlay::Slot()
		.HAlign(HAlign_Center)
		.VAlign(VAlign_Top)
		.Padding(FMargin(0.f, 150.f, 0.f, 0.f))
		[
			SNew(SBorder)
			.BorderImage(FondCaisse())
			.BorderBackgroundColor_Lambda([Moi]()
			{
				const float A = Moi.IsValid() ? OpaciteAnnonce(Moi->AgeAnnonce()) : 0.f;
				return FSlateColor(FLinearColor(0.02f, 0.03f, 0.06f, 0.7f * A));
			})
			.Padding(FMargin(26.f, 10.f))
			.Visibility_Lambda([Moi]()
			{
				return (Moi.IsValid() && Moi->LireReglages().bActif && !Moi->TexteAnnonce().IsEmpty() && Moi->AgeAnnonce() < 7.f)
					? EVisibility::HitTestInvisible : EVisibility::Collapsed;
			})
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot()
				.AutoHeight()
				.HAlign(HAlign_Center)
				[
					SNew(STextBlock)
					.Font(FCoreStyle::GetDefaultFontStyle("Bold", 28))
					.ShadowOffset(FVector2D(2.f, 2.f))
					.ShadowColorAndOpacity(FLinearColor(0.f, 0.f, 0.f, 0.8f))
					.ColorAndOpacity_Lambda([Moi]()
					{
						if (!Moi.IsValid())
						{
							return FSlateColor(FLinearColor::Transparent);
						}
						FLinearColor C = Moi->CouleurAnnonce();
						C.A = OpaciteAnnonce(Moi->AgeAnnonce());
						return FSlateColor(C);
					})
					.Text_Lambda([Moi]()
					{
						return Moi.IsValid() ? FText::FromString(Moi->TexteAnnonce()) : FText::GetEmpty();
					})
				]
				+ SVerticalBox::Slot()
				.AutoHeight()
				.HAlign(HAlign_Center)
				.Padding(FMargin(0.f, 4.f, 0.f, 0.f))
				[
					SNew(STextBlock)
					.Font(FCoreStyle::GetDefaultFontStyle("Bold", 16))
					.ShadowOffset(FVector2D(1.f, 1.f))
					.ShadowColorAndOpacity(FLinearColor(0.f, 0.f, 0.f, 0.8f))
					.ColorAndOpacity_Lambda([Moi]()
					{
						const float A = Moi.IsValid() ? OpaciteAnnonce(Moi->AgeAnnonce()) : 0.f;
						return FSlateColor(FLinearColor(1.f, 1.f, 1.f, A));
					})
					.Text_Lambda([Moi]()
					{
						return Moi.IsValid() ? FText::FromString(Moi->TexteDetail()) : FText::GetEmpty();
					})
				]
			]
		];
	VueJeu->AddViewportWidgetContent(Ecran.ToSharedRef(), 6);
}

void ACaisseTempsChelles::RetirerEcran()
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
