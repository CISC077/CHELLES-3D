// CHELLES 3D - Soutien : ecran (annonce "AMI REANIME +15 RUBIX", "SUR L'OBJECTIF x2", reperes des ennemis marques), Slate
#include "SoutienChelles.h"

#include "Brushes/SlateColorBrush.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Rendering/DrawElements.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SLeafWidget.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

namespace
{
	const FLinearColor OrangeSoutien(1.f, 0.55f, 0.08f, 1.f);
	const FLinearColor VertSoutien(0.35f, 1.f, 0.45f, 1.f);
	const FLinearColor OrSoutien(1.f, 0.82f, 0.25f, 1.f);
	const FLinearColor CyanSoutien(0.3f, 0.9f, 1.f, 1.f);

	const FSlateBrush* FondSoutien()
	{
		static FSlateColorBrush Fond(FLinearColor::White);
		return &Fond;
	}

	/** Annonce : 2,5 s a l'ecran, s'efface la derniere demi-seconde. */
	float OpaciteSoutien(float Age)
	{
		return Age < 2.f ? 1.f : FMath::Clamp((2.5f - Age) * 2.f, 0.f, 1.f);
	}

	/** Dessine un petit repere orange (et la distance) au-dessus de chaque ennemi marque. */
	class SMarquesSoutien : public SLeafWidget
	{
	public:
		SLATE_BEGIN_ARGS(SMarquesSoutien) {}
		SLATE_END_ARGS()

		void Construct(const FArguments& InArgs, ASoutienChelles* InGestionnaire)
		{
			Gestionnaire = InGestionnaire;
		}

		virtual FVector2D ComputeDesiredSize(float) const override
		{
			return FVector2D(16.f, 16.f);
		}

		virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
			FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override
		{
			ASoutienChelles* G = Gestionnaire.Get();
			APlayerController* PC = G ? G->PCLocal() : nullptr;
			APawn* Moi = PC ? PC->GetPawn() : nullptr;
			if (!Moi || !G->EcranVisible())
			{
				return LayerId;
			}
			TArray<AMarqueSoutien*> Liste;
			G->Reperes(Liste);
			if (Liste.Num() == 0)
			{
				return LayerId;
			}
			const float Echelle = FMath::Max(AllottedGeometry.Scale, 0.01f);
			const FSlateFontInfo Police = FCoreStyle::GetDefaultFontStyle("Bold", 10);
			const FSlateBrush* Blanc = FondSoutien();
			for (AMarqueSoutien* M : Liste)
			{
				const FVector Ou = M->Cible->GetActorLocation() + FVector(0.f, 0.f, 130.f);
				FVector2D Pixel;
				if (!UGameplayStatics::ProjectWorldToScreen(PC, Ou, Pixel, true))
				{
					continue;
				}
				const FVector2D Ici = Pixel / Echelle;
				FSlateDrawElement::MakeBox(OutDrawElements, LayerId + 1, AllottedGeometry.ToPaintGeometry(Ici - FVector2D(8.f, 8.f), FVector2D(16.f, 16.f)),
					Blanc, ESlateDrawEffect::None, FLinearColor(0.f, 0.f, 0.f, 0.6f));
				FSlateDrawElement::MakeBox(OutDrawElements, LayerId + 2, AllottedGeometry.ToPaintGeometry(Ici - FVector2D(6.f, 6.f), FVector2D(12.f, 12.f)),
					Blanc, ESlateDrawEffect::None, OrangeSoutien);
				const int32 Metres = FMath::RoundToInt(FVector::Dist(Moi->GetActorLocation(), M->Cible->GetActorLocation()) / 100.f);
				FSlateDrawElement::MakeText(OutDrawElements, LayerId + 2, AllottedGeometry.ToPaintGeometry(Ici + FVector2D(-16.f, 10.f), FVector2D(80.f, 16.f)),
					FString::Printf(TEXT("%d m"), Metres), Police, ESlateDrawEffect::None, OrangeSoutien);
			}
			return LayerId + 2;
		}

	private:
		TWeakObjectPtr<ASoutienChelles> Gestionnaire;
	};
}

void ASoutienChelles::CreerEcran()
{
	UWorld* W = GetWorld();
	UGameViewportClient* VueJeu = W ? W->GetGameViewport() : nullptr;
	if (!VueJeu || Ecran.IsValid())
	{
		return;
	}
	TWeakObjectPtr<ASoutienChelles> Moi(this);
	Ecran = SNew(SOverlay)
		.Visibility(EVisibility::HitTestInvisible)

		// ---- Reperes des ennemis marques (toute la vue, ne prend jamais les clics)
		+ SOverlay::Slot()
		.HAlign(HAlign_Fill)
		.VAlign(VAlign_Fill)
		[
			SNew(SMarquesSoutien, this)
			.Visibility(EVisibility::HitTestInvisible)
		]

		// ---- Annonce d'un geste de soutien : en bas au milieu, au-dessus de la barre de vie
		+ SOverlay::Slot()
		.HAlign(HAlign_Center)
		.VAlign(VAlign_Bottom)
		.Padding(FMargin(0.f, 0.f, 0.f, 210.f))
		[
			SNew(SBorder)
			.BorderImage(FondSoutien())
			.BorderBackgroundColor_Lambda([Moi]()
			{
				const float A = Moi.IsValid() ? OpaciteSoutien(Moi->AgeDeLAnnonce()) : 0.f;
				return FSlateColor(FLinearColor(0.02f, 0.04f, 0.03f, 0.6f * A));
			})
			.Padding(FMargin(20.f, 6.f, 20.f, 8.f))
			.Visibility_Lambda([Moi]()
			{
				return (Moi.IsValid() && Moi->EcranVisible() && !Moi->TexteAnnonce().IsEmpty() && Moi->AgeDeLAnnonce() < 2.5f)
					? EVisibility::HitTestInvisible : EVisibility::Collapsed;
			})
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot()
				.AutoHeight()
				.HAlign(HAlign_Center)
				[
					SNew(STextBlock)
					.Font(FCoreStyle::GetDefaultFontStyle("Bold", 20))
					.ShadowOffset(FVector2D(2.f, 2.f))
					.ShadowColorAndOpacity(FLinearColor(0.f, 0.f, 0.f, 0.8f))
					.ColorAndOpacity_Lambda([Moi]()
					{
						FLinearColor C = VertSoutien;
						C.A = Moi.IsValid() ? OpaciteSoutien(Moi->AgeDeLAnnonce()) : 0.f;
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
				[
					SNew(STextBlock)
					.Font(FCoreStyle::GetDefaultFontStyle("Bold", 15))
					.ShadowOffset(FVector2D(1.f, 1.f))
					.ShadowColorAndOpacity(FLinearColor(0.f, 0.f, 0.f, 0.8f))
					.Visibility_Lambda([Moi]()
					{
						return (Moi.IsValid() && !Moi->TexteGainAnnonce().IsEmpty()) ? EVisibility::HitTestInvisible : EVisibility::Collapsed;
					})
					.ColorAndOpacity_Lambda([Moi]()
					{
						FLinearColor C = OrSoutien;
						C.A = Moi.IsValid() ? OpaciteSoutien(Moi->AgeDeLAnnonce()) : 0.f;
						return FSlateColor(C);
					})
					.Text_Lambda([Moi]()
					{
						return Moi.IsValid() ? FText::FromString(Moi->TexteGainAnnonce()) : FText::GetEmpty();
					})
				]
			]
		]

		// ---- Sur l'objectif : petit bandeau fixe
		+ SOverlay::Slot()
		.HAlign(HAlign_Center)
		.VAlign(VAlign_Bottom)
		.Padding(FMargin(0.f, 0.f, 0.f, 175.f))
		[
			SNew(STextBlock)
			.Font(FCoreStyle::GetDefaultFontStyle("Bold", 13))
			.ShadowOffset(FVector2D(1.f, 1.f))
			.ShadowColorAndOpacity(FLinearColor(0.f, 0.f, 0.f, 0.8f))
			.ColorAndOpacity(FSlateColor(CyanSoutien))
			.Visibility_Lambda([Moi]()
			{
				return (Moi.IsValid() && Moi->EcranVisible() && Moi->SurObjectif()) ? EVisibility::HitTestInvisible : EVisibility::Collapsed;
			})
			.Text_Lambda([Moi]()
			{
				if (!Moi.IsValid())
				{
					return FText::GetEmpty();
				}
				const float X = Moi->LireReglages().ObjectifMultiplicateur;
				return FText::FromString(X > 1.f ? FString::Printf(TEXT("> SUR L'OBJECTIF : RUBIX x%g <"), X) : FString(TEXT("> SUR L'OBJECTIF <")));
			})
		];
	VueJeu->AddViewportWidgetContent(Ecran.ToSharedRef(), 5);
}

void ASoutienChelles::RetirerEcran()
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
