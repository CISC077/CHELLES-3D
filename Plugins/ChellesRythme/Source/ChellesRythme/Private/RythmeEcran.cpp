// CHELLES 3D - Rythme : ecran (ELIMINE / series, croix au centre, REAPPARITION DANS N, evenements,
// reperes des caisses larguees, bilan de fin de manche). Slate leger, ne prend jamais les clics.
#include "RythmeChelles.h"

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
	const FLinearColor OrangeRythme(1.f, 0.55f, 0.08f, 1.f);
	const FLinearColor RougeRythme(1.f, 0.25f, 0.2f, 1.f);

	const FSlateBrush* FondRythme()
	{
		static FSlateColorBrush Fond(FLinearColor::White);
		return &Fond;
	}

	/** Grand texte : 2,5 s a l'ecran, s'efface la derniere demi-seconde. */
	float OpaciteRythme(float Age)
	{
		return Age < 2.f ? 1.f : FMath::Clamp((2.5f - Age) * 2.f, 0.f, 1.f);
	}

	/** Croix au centre quand on elimine quelqu'un + reperes des caisses larguees. */
	class SDessinRythme : public SLeafWidget
	{
	public:
		SLATE_BEGIN_ARGS(SDessinRythme) {}
		SLATE_END_ARGS()

		void Construct(const FArguments& InArgs, ARythmeChelles* InGestionnaire)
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
			ARythmeChelles* G = Gestionnaire.Get();
			APlayerController* PC = G ? G->PCLocal() : nullptr;
			if (!PC || !G->EcranVisible())
			{
				return LayerId;
			}
			const FSlateBrush* Blanc = FondRythme();
			const FVector2D Taille = AllottedGeometry.GetLocalSize();

			// ---- Croix d'elimination (0,3 s)
			const float AgeKill = G->AgeDuKill();
			if (AgeKill < 0.3f)
			{
				const float A = FMath::Clamp(1.f - AgeKill / 0.3f, 0.f, 1.f);
				const FVector2D C = Taille * 0.5f;
				const float D = 9.f;   // ecart au centre
				const float L = 10.f;  // longueur d'une branche
				TArray<FVector2D> Pts;
				const FVector2D Dirs[4] = { FVector2D(1.f, 1.f), FVector2D(-1.f, 1.f), FVector2D(1.f, -1.f), FVector2D(-1.f, -1.f) };
				for (const FVector2D& Dir : Dirs)
				{
					Pts.Reset();
					Pts.Add(C + Dir * D * 0.7071f);
					Pts.Add(C + Dir * (D + L) * 0.7071f);
					FSlateDrawElement::MakeLines(OutDrawElements, LayerId + 1, AllottedGeometry.ToPaintGeometry(), Pts,
						ESlateDrawEffect::None, FLinearColor(1.f, 0.2f, 0.15f, A), true, 3.f);
				}
			}

			// ---- Caisses larguees : petit repere orange + distance
			TArray<ALargageRythme*> Liste;
			G->Largages(Liste);
			APawn* Moi = PC->GetPawn();
			if (Liste.Num() > 0 && Moi)
			{
				const float Echelle = FMath::Max(AllottedGeometry.Scale, 0.01f);
				const FSlateFontInfo Police = FCoreStyle::GetDefaultFontStyle("Bold", 10);
				for (ALargageRythme* L : Liste)
				{
					const FVector Ou = L->GetActorLocation() + FVector(0.f, 0.f, 160.f);
					FVector2D Pixel;
					if (!UGameplayStatics::ProjectWorldToScreen(PC, Ou, Pixel, true))
					{
						continue;
					}
					const FVector2D Ici = Pixel / Echelle;
					FSlateDrawElement::MakeBox(OutDrawElements, LayerId + 1, AllottedGeometry.ToPaintGeometry(Ici - FVector2D(9.f, 9.f), FVector2D(18.f, 18.f)),
						Blanc, ESlateDrawEffect::None, FLinearColor(0.f, 0.f, 0.f, 0.6f));
					FSlateDrawElement::MakeBox(OutDrawElements, LayerId + 2, AllottedGeometry.ToPaintGeometry(Ici - FVector2D(7.f, 7.f), FVector2D(14.f, 14.f)),
						Blanc, ESlateDrawEffect::None, OrangeRythme);
					const int32 Metres = FMath::RoundToInt(FVector::Dist(Moi->GetActorLocation(), L->GetActorLocation()) / 100.f);
					FSlateDrawElement::MakeText(OutDrawElements, LayerId + 2, AllottedGeometry.ToPaintGeometry(Ici + FVector2D(-30.f, 11.f), FVector2D(120.f, 16.f)),
						FString::Printf(TEXT("LARGAGE %d m"), Metres), Police, ESlateDrawEffect::None, OrangeRythme);
				}
			}
			return LayerId + 2;
		}

	private:
		TWeakObjectPtr<ARythmeChelles> Gestionnaire;
	};
}

void ARythmeChelles::CreerEcran()
{
	UWorld* W = GetWorld();
	UGameViewportClient* VueJeu = W ? W->GetGameViewport() : nullptr;
	if (!VueJeu || Ecran.IsValid())
	{
		return;
	}
	TWeakObjectPtr<ARythmeChelles> Moi(this);
	Ecran = SNew(SOverlay)
		.Visibility(EVisibility::HitTestInvisible)

		// ---- Croix + reperes (toute la vue)
		+ SOverlay::Slot()
		.HAlign(HAlign_Fill)
		.VAlign(VAlign_Fill)
		[
			SNew(SDessinRythme, this)
			.Visibility(EVisibility::HitTestInvisible)
		]

		// ---- ELIMINE / DOUBLE / LARGAGE... : un peu sous le centre
		+ SOverlay::Slot()
		.HAlign(HAlign_Center)
		.VAlign(VAlign_Center)
		.Padding(FMargin(0.f, 170.f, 0.f, 0.f))
		[
			SNew(SVerticalBox)
			.Visibility_Lambda([Moi]()
			{
				return (Moi.IsValid() && Moi->EcranVisible() && !Moi->TexteGrand().IsEmpty() && Moi->AgeDuTexte() < 2.5f)
					? EVisibility::HitTestInvisible : EVisibility::Collapsed;
			})
			+ SVerticalBox::Slot()
			.AutoHeight()
			.HAlign(HAlign_Center)
			[
				SNew(STextBlock)
				.Font(FCoreStyle::GetDefaultFontStyle("Bold", 26))
				.ShadowOffset(FVector2D(2.f, 2.f))
				.ShadowColorAndOpacity(FLinearColor(0.f, 0.f, 0.f, 0.85f))
				.ColorAndOpacity_Lambda([Moi]()
				{
					if (!Moi.IsValid())
					{
						return FSlateColor(FLinearColor::Transparent);
					}
					FLinearColor C = Moi->CouleurGrand();
					C.A = OpaciteRythme(Moi->AgeDuTexte());
					return FSlateColor(C);
				})
				.Text_Lambda([Moi]()
				{
					return Moi.IsValid() ? FText::FromString(Moi->TexteGrand()) : FText::GetEmpty();
				})
			]
			+ SVerticalBox::Slot()
			.AutoHeight()
			.HAlign(HAlign_Center)
			[
				SNew(STextBlock)
				.Font(FCoreStyle::GetDefaultFontStyle("Bold", 14))
				.ShadowOffset(FVector2D(1.f, 1.f))
				.ShadowColorAndOpacity(FLinearColor(0.f, 0.f, 0.f, 0.85f))
				.ColorAndOpacity_Lambda([Moi]()
				{
					const float A = Moi.IsValid() ? OpaciteRythme(Moi->AgeDuTexte()) : 0.f;
					return FSlateColor(FLinearColor(1.f, 1.f, 1.f, A));
				})
				.Text_Lambda([Moi]()
				{
					return Moi.IsValid() ? FText::FromString(Moi->TextePetit()) : FText::GetEmpty();
				})
			]
		]

		// ---- REAPPARITION DANS 3 : au centre
		+ SOverlay::Slot()
		.HAlign(HAlign_Center)
		.VAlign(VAlign_Center)
		.Padding(FMargin(0.f, 0.f, 0.f, 120.f))
		[
			SNew(SBorder)
			.BorderImage(FondRythme())
			.BorderBackgroundColor(FSlateColor(FLinearColor(0.f, 0.f, 0.f, 0.55f)))
			.Padding(FMargin(24.f, 8.f, 24.f, 10.f))
			.Visibility_Lambda([Moi]()
			{
				return (Moi.IsValid() && Moi->EcranVisible() && !Moi->TexteReapparition().IsEmpty())
					? EVisibility::HitTestInvisible : EVisibility::Collapsed;
			})
			[
				SNew(STextBlock)
				.Font(FCoreStyle::GetDefaultFontStyle("Bold", 24))
				.ColorAndOpacity(FSlateColor(RougeRythme))
				.Text_Lambda([Moi]()
				{
					return Moi.IsValid() ? FText::FromString(Moi->TexteReapparition()) : FText::GetEmpty();
				})
			]
		]

		// ---- Bilan de fin de manche : a droite
		+ SOverlay::Slot()
		.HAlign(HAlign_Right)
		.VAlign(VAlign_Center)
		.Padding(FMargin(0.f, 0.f, 40.f, 0.f))
		[
			SNew(SBorder)
			.BorderImage(FondRythme())
			.BorderBackgroundColor(FSlateColor(FLinearColor(0.02f, 0.02f, 0.05f, 0.8f)))
			.Padding(FMargin(18.f, 12.f))
			.Visibility_Lambda([Moi]()
			{
				return (Moi.IsValid() && Moi->EcranVisible() && Moi->BilanVisible())
					? EVisibility::HitTestInvisible : EVisibility::Collapsed;
			})
			[
				SNew(STextBlock)
				.Font(FCoreStyle::GetDefaultFontStyle("Bold", 13))
				.ColorAndOpacity(FSlateColor(FLinearColor::White))
				.ShadowOffset(FVector2D(1.f, 1.f))
				.ShadowColorAndOpacity(FLinearColor(0.f, 0.f, 0.f, 0.8f))
				.Text_Lambda([Moi]()
				{
					return Moi.IsValid() ? FText::FromString(Moi->TexteBilan()) : FText::GetEmpty();
				})
			]
		];
	VueJeu->AddViewportWidgetContent(Ecran.ToSharedRef(), 6);
}

void ARythmeChelles::RetirerEcran()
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
