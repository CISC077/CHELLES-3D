// CHELLES 3D - Fenetre DECORER / VISITER de l'appartement (29/11/2026), en Slate (aucun Widget Blueprint).
//  - a gauche : le catalogue (Meubles.txt) : ACHETER avec les pieces, POSER ce qu'on a dans ses cartons, VENDRE ;
//  - a droite : le plan de l'appartement vu de dessus : clic = poser / prendre un meuble, molette ou R = tourner,
//    clic droit = annuler, Suppr = ranger le meuble choisi, Echap = fermer ;
//  - onglet VISITER UN AMI : les appartements des autres joueurs (multijoueur) et ta porte ouverte / fermee.
#include "AppartementChelles.h"
#include "AppartementPiece.h"

#include "Brushes/SlateColorBrush.h"
#include "Engine/GameViewportClient.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "Rendering/DrawElements.h"
#include "Styling/CoreStyle.h"
#include "Widgets/DeclarativeSyntaxSupport.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/Layout/SSpacer.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SCompoundWidget.h"
#include "Widgets/SLeafWidget.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

using namespace ChellesAppart;
using namespace ChellesAppartPiece;

namespace
{
	const FSlateBrush* FondDeco()
	{
		static FSlateColorBrush Fond(FLinearColor::White);
		return &Fond;
	}

	const FLinearColor BleuDeco(0.1f, 0.6f, 1.f);
	const FLinearColor OrDeco(1.f, 0.82f, 0.28f);
	const FLinearColor GrisDeco(0.75f, 0.75f, 0.78f);

	FLinearColor CouleurDalle(uint8 Type)
	{
		switch (Type)
		{
		case DalleSortie: return FLinearColor(1.f, 0.15f, 0.15f);
		case DalleHabillage: return FLinearColor(0.85f, 0.25f, 1.f);
		case DalleDepart: return FLinearColor(0.1f, 1.f, 0.35f);
		case DalleDecorer: return BleuDeco;
		case DalleVisiter: return FLinearColor(1.f, 0.5f, 0.05f);
		default: return FLinearColor::White;
		}
	}

	const TCHAR* NomDalle(uint8 Type)
	{
		switch (Type)
		{
		case DalleSortie: return TEXT("SORTIE");
		case DalleHabillage: return TEXT("HABILLAGE");
		case DalleDepart: return TEXT("PARTIR");
		case DalleDecorer: return TEXT("DECORER");
		case DalleVisiter: return TEXT("VISITER");
		default: return TEXT("");
		}
	}

	FSlateFontInfo Police(int32 Taille, bool bGras = true)
	{
		return FCoreStyle::GetDefaultFontStyle(bGras ? "Bold" : "Regular", Taille);
	}

	/** Bouton colore avec un texte. */
	TSharedRef<SWidget> BoutonDeco(const FString& Texte, const FLinearColor& Couleur, TFunction<void()> QuandClic,
		TAttribute<bool> Actif = true, TAttribute<EVisibility> Visible = EVisibility::Visible, int32 TaillePolice = 12)
	{
		return SNew(SButton)
			.ButtonColorAndOpacity(Couleur)
			.ContentPadding(FMargin(8.f, 3.f))
			.IsEnabled(Actif)
			.Visibility(Visible)
			.OnClicked_Lambda([QuandClic]() { QuandClic(); return FReply::Handled(); })
			[
				SNew(STextBlock)
				.Text(FText::FromString(Texte))
				.Font(Police(TaillePolice))
				.ColorAndOpacity(FLinearColor::White)
				.ShadowOffset(FVector2D(1.f, 1.f))
			];
	}
}

// ===================================================================================
//  La fenetre : attrape Echap, R et Suppr quel que soit le bouton qui a le focus
// ===================================================================================

class SFenetreDecoAppartement : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SFenetreDecoAppartement) {}
		SLATE_ARGUMENT(TWeakObjectPtr<AAppartementJoueur>, Appartement)
		SLATE_DEFAULT_SLOT(FArguments, Contenu)
	SLATE_END_ARGS()

	void Construct(const FArguments& Args)
	{
		Appart = Args._Appartement;
		ChildSlot[Args._Contenu.Widget];
	}

	virtual bool SupportsKeyboardFocus() const override { return true; }

	virtual FReply OnKeyDown(const FGeometry& Geo, const FKeyEvent& Touche) override
	{
		AAppartementJoueur* A = Appart.Get();
		if (!A)
		{
			return FReply::Unhandled();
		}
		const FKey K = Touche.GetKey();
		if (K == EKeys::Escape)
		{
			A->FermerDeco();
			return FReply::Handled();
		}
		if (K == EKeys::R)
		{
			Tourner(A, 45.f);
			return FReply::Handled();
		}
		if ((K == EKeys::Delete || K == EKeys::BackSpace) && A->Sauvegarde && A->Sauvegarde->MeublesPoses.IsValidIndex(A->MeubleChoisi))
		{
			A->RangerMeuble(A->MeubleChoisi);
			return FReply::Handled();
		}
		return FReply::Unhandled();
	}

	static void Tourner(AAppartementJoueur* A, float Angle)
	{
		if (!A->MeubleEnMain.IsNone())
		{
			A->YawEnMain = FRotator::NormalizeAxis(A->YawEnMain + Angle);
		}
		else if (A->Sauvegarde && A->Sauvegarde->MeublesPoses.IsValidIndex(A->MeubleChoisi))
		{
			const FMeublePose P = A->Sauvegarde->MeublesPoses[A->MeubleChoisi];
			if (!A->DeplacerMeuble(A->MeubleChoisi, P.X, P.Y, P.Yaw + Angle))
			{
				A->MessageDeco(TEXT("Pas la place de le tourner ici."), FLinearColor(1.f, 0.3f, 0.3f));
			}
		}
	}

private:
	TWeakObjectPtr<AAppartementJoueur> Appart;
};

// ===================================================================================
//  Le plan vu de dessus
// ===================================================================================

class SPlanAppartement : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(SPlanAppartement) {}
		SLATE_ARGUMENT(TWeakObjectPtr<AAppartementJoueur>, Appartement)
	SLATE_END_ARGS()

	void Construct(const FArguments& Args)
	{
		Appart = Args._Appartement;
	}

	virtual FVector2D ComputeDesiredSize(float) const override
	{
		return FVector2D(440.f, 578.f);
	}

	// ---- Plan <-> appartement : la porte en bas, le garage en haut, la garde-robe a gauche ----
	static constexpr float XMin = -Longueur * 0.5f;
	static constexpr float XMax = DebutGarage;

	float Echelle(const FGeometry& G) const
	{
		const FVector2D T = G.GetLocalSize();
		return FMath::Min(T.X / Largeur, T.Y / (XMax - XMin));
	}

	FVector2D VersEcran(const FGeometry& G, float X, float Y) const
	{
		const float S = Echelle(G);
		return FVector2D((Y + Largeur * 0.5f) * S, (XMax - X) * S);
	}

	FVector2D VersPiece(const FGeometry& G, const FVector2D& Local) const
	{
		const float S = FMath::Max(Echelle(G), 0.01f);
		const float X = XMax - Local.Y / S;
		const float Y = Local.X / S - Largeur * 0.5f;
		// grille de 10 cm : plus facile d'aligner les meubles
		return FVector2D(FMath::GridSnap(X, 10.f), FMath::GridSnap(Y, 10.f));
	}

	void Rect(FSlateWindowElementList& L, int32 Couche, const FGeometry& G, const FBox2D& Boite, const FLinearColor& Couleur) const
	{
		const FVector2D A = VersEcran(G, Boite.Max.X, Boite.Min.Y);
		const FVector2D B = VersEcran(G, Boite.Min.X, Boite.Max.Y);
		FSlateDrawElement::MakeBox(L, Couche, G.ToPaintGeometry(A, B - A), FondDeco(), ESlateDrawEffect::None, Couleur);
	}

	void Ecrire(FSlateWindowElementList& L, int32 Couche, const FGeometry& G, const FVector2D& Centre, const FString& Texte, int32 Taille,
		const FLinearColor& Couleur) const
	{
		const FSlateFontInfo F = Police(Taille);
		const FVector2D Mesure(Texte.Len() * Taille * 0.62f, Taille * 1.3f);
		FSlateDrawElement::MakeText(L, Couche, G.ToPaintGeometry(Centre - Mesure * 0.5f, Mesure), Texte, F, ESlateDrawEffect::None, Couleur);
	}

	/** Un meuble : rectangle tourne a sa couleur, bord, nom. */
	void DessinerMeuble(FSlateWindowElementList& L, int32 Couche, const FGeometry& G, FName Id, float X, float Y, float Yaw,
		const FLinearColor& Bord, float Opacite) const
	{
		const FMeubleCatalogue* M = TrouverMeuble(Id);
		const FVector T = TailleMeuble(Id);
		const float S = Echelle(G);
		const FVector2D Taille(T.Y * S, T.X * S); // largeur du meuble a l'horizontale quand Yaw = 0
		const FVector2D Centre = VersEcran(G, X, Y);
		FLinearColor C = M ? M->Couleur : FLinearColor::Gray;
		C.A = Opacite;
		const float Angle = FMath::DegreesToRadians(Yaw);
		const FVector2D Cadre = Taille + FVector2D(4.f, 4.f);
		FSlateDrawElement::MakeRotatedBox(L, Couche, G.ToPaintGeometry(Centre - Cadre * 0.5f, Cadre),
			FondDeco(), ESlateDrawEffect::None, Angle, TOptional<FVector2D>(Cadre * 0.5f), FSlateDrawElement::RelativeToElement, Bord);
		FSlateDrawElement::MakeRotatedBox(L, Couche + 1, G.ToPaintGeometry(Centre - Taille * 0.5f, Taille),
			FondDeco(), ESlateDrawEffect::None, Angle, TOptional<FVector2D>(Taille * 0.5f), FSlateDrawElement::RelativeToElement, C);
		// petit trait = le devant du meuble
		const FVector2D Devant = Centre + FVector2D(FMath::Sin(Angle), -FMath::Cos(Angle)) * (Taille.Y * 0.5f);
		FSlateDrawElement::MakeBox(L, Couche + 2, G.ToPaintGeometry(Devant - FVector2D(3.f, 3.f), FVector2D(6.f, 6.f)), FondDeco(),
			ESlateDrawEffect::None, FLinearColor(1.f, 1.f, 1.f, Opacite));
		if (M)
		{
			Ecrire(L, Couche + 3, G, Centre, M->Nom.Left(14), 7, FLinearColor(1.f, 1.f, 1.f, Opacite));
		}
	}

	virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& G, const FSlateRect& Clip, FSlateWindowElementList& L,
		int32 Couche, const FWidgetStyle& Style, bool bParentActif) const override
	{
		const AAppartementJoueur* A = Appart.Get();
		if (!A)
		{
			return Couche;
		}
		const float L2 = Longueur * 0.5f;
		const float W2 = Largeur * 0.5f;
		// Sol, tapis fixe, zones reservees
		Rect(L, Couche, G, FBox2D(FVector2D(XMin, -W2), FVector2D(XMax, W2)), FLinearColor(0.22f, 0.13f, 0.07f));
		Rect(L, Couche + 1, G, FBox2D(FVector2D(-375.f - 260.f, -180.f), FVector2D(-375.f + 260.f, 180.f)), FLinearColor(0.35f, 0.06f, 0.09f));
		Rect(L, Couche + 1, G, FBox2D(FVector2D(-1060.f, -W2), FVector2D(260.f, -W2 + 285.f)), FLinearColor(0.30f, 0.20f, 0.35f, 0.8f));
		Rect(L, Couche + 1, G, FBox2D(FVector2D(-1060.f, W2 - 250.f), FVector2D(260.f, W2)), FLinearColor(0.40f, 0.30f, 0.08f, 0.8f));
		Ecrire(L, Couche + 2, G, VersEcran(G, -400.f, -W2 + 140.f), TEXT("GARDE-ROBE"), 9, GrisDeco);
		Ecrire(L, Couche + 2, G, VersEcran(G, -400.f, W2 - 125.f), TEXT("TROPHEES"), 9, OrDeco);
		const FVector2D Plantes[] = { FVector2D(-L2 + 70.f, -W2 + 70.f), FVector2D(-L2 + 70.f, W2 - 70.f), FVector2D(DebutGarage - 120.f, -W2 + 70.f), FVector2D(DebutGarage - 120.f, W2 - 70.f) };
		for (const FVector2D& P : Plantes)
		{
			Rect(L, Couche + 1, G, FBox2D(P - FVector2D(40.f, 40.f), P + FVector2D(40.f, 40.f)), FLinearColor(0.05f, 0.35f, 0.08f));
		}
		Rect(L, Couche + 1, G, FBox2D(FVector2D(ArriveeX - 100.f, ArriveeY - 100.f), FVector2D(ArriveeX + 100.f, ArriveeY + 100.f)), FLinearColor(1.f, 1.f, 1.f, 0.12f));
		Ecrire(L, Couche + 2, G, VersEcran(G, ArriveeX, ArriveeY), TEXT("ENTREE"), 8, GrisDeco);
		for (const AAppartementJoueur::FDalle& D : A->Dalles)
		{
			FLinearColor C = CouleurDalle(D.Type);
			C.A = 0.7f;
			Rect(L, Couche + 1, G, FBox2D(D.Centre - D.Taille * 0.5f, D.Centre + D.Taille * 0.5f), C);
			Ecrire(L, Couche + 2, G, VersEcran(G, D.Centre.X, D.Centre.Y), NomDalle(D.Type), 7, FLinearColor::White);
		}
		Ecrire(L, Couche + 2, G, FVector2D(G.GetLocalSize().X * 0.5f, 10.f), TEXT("GARAGE"), 9, GrisDeco);
		Ecrire(L, Couche + 2, G, FVector2D(G.GetLocalSize().X * 0.5f, VersEcran(G, XMin, 0.f).Y - 8.f), TEXT("PORTE"), 9, GrisDeco);

		// Meubles poses (les tapis d'abord, dessous)
		const int32 CoucheMeubles = Couche + 4;
		if (A->Sauvegarde)
		{
			for (int32 Passe = 0; Passe < 2; ++Passe)
			{
				for (int32 i = 0; i < A->Sauvegarde->MeublesPoses.Num(); ++i)
				{
					const FMeublePose& P = A->Sauvegarde->MeublesPoses[i];
					if (MeubleAuSol(P.Id) != (Passe == 0))
					{
						continue;
					}
					const bool bChoisi = i == A->MeubleChoisi;
					if (bChoisi && bGlisse)
					{
						continue; // dessine plus bas, a la place ou il est tire
					}
					DessinerMeuble(L, CoucheMeubles + Passe * 4, G, P.Id, P.X, P.Y, P.Yaw,
						bChoisi ? FLinearColor(1.f, 0.9f, 0.1f) : FLinearColor(0.f, 0.f, 0.f, 0.8f), 1.f);
				}
			}
		}
		// Meuble en main ou tire a la souris : vert si la place est libre, rouge sinon
		const int32 CoucheFantome = CoucheMeubles + 10;
		if (bSurvol && !A->MeubleEnMain.IsNone())
		{
			const FVector2D Ici = VersPiece(G, Souris);
			const bool bOk = A->PlaceLibre(A->MeubleEnMain, Ici.X, Ici.Y, A->YawEnMain, INDEX_NONE);
			DessinerMeuble(L, CoucheFantome, G, A->MeubleEnMain, Ici.X, Ici.Y, A->YawEnMain,
				bOk ? FLinearColor(0.2f, 1.f, 0.3f) : FLinearColor(1.f, 0.15f, 0.15f), 0.7f);
		}
		else if (bGlisse && A->Sauvegarde && A->Sauvegarde->MeublesPoses.IsValidIndex(A->MeubleChoisi))
		{
			const FMeublePose& P = A->Sauvegarde->MeublesPoses[A->MeubleChoisi];
			const bool bOk = A->PlaceLibre(P.Id, Tire.X, Tire.Y, P.Yaw, A->MeubleChoisi);
			DessinerMeuble(L, CoucheFantome, G, P.Id, Tire.X, Tire.Y, P.Yaw,
				bOk ? FLinearColor(0.2f, 1.f, 0.3f) : FLinearColor(1.f, 0.15f, 0.15f), 0.7f);
		}
		return CoucheFantome + 4;
	}

	/** Le meuble pose sous la souris (le dernier pose en premier, les tapis en dernier). */
	int32 MeubleSous(const FVector2D& Ici) const
	{
		const AAppartementJoueur* A = Appart.Get();
		if (!A || !A->Sauvegarde)
		{
			return INDEX_NONE;
		}
		int32 Tapis = INDEX_NONE;
		for (int32 i = A->Sauvegarde->MeublesPoses.Num() - 1; i >= 0; --i)
		{
			const FMeublePose& P = A->Sauvegarde->MeublesPoses[i];
			const FVector T = TailleMeuble(P.Id);
			// Le point dans le repere du meuble
			const float Ang = FMath::DegreesToRadians(-P.Yaw);
			const float DX = Ici.X - P.X;
			const float DY = Ici.Y - P.Y;
			const float LX = DX * FMath::Cos(Ang) - DY * FMath::Sin(Ang);
			const float LY = DX * FMath::Sin(Ang) + DY * FMath::Cos(Ang);
			if (FMath::Abs(LX) <= T.X * 0.5f + 10.f && FMath::Abs(LY) <= T.Y * 0.5f + 10.f)
			{
				if (!MeubleAuSol(P.Id))
				{
					return i;
				}
				if (Tapis == INDEX_NONE)
				{
					Tapis = i;
				}
			}
		}
		return Tapis;
	}

	virtual FReply OnMouseButtonDown(const FGeometry& G, const FPointerEvent& E) override
	{
		AAppartementJoueur* A = Appart.Get();
		if (!A || !A->Sauvegarde)
		{
			return FReply::Unhandled();
		}
		Souris = G.AbsoluteToLocal(E.GetScreenSpacePosition());
		const FVector2D Ici = VersPiece(G, Souris);
		if (E.GetEffectingButton() == EKeys::RightMouseButton)
		{
			A->MeubleEnMain = NAME_None;
			A->MeubleChoisi = INDEX_NONE;
			A->MessageDeco(TEXT("Choisis un meuble dans la liste, ou clique sur un meuble du plan."), GrisDeco);
			return FReply::Handled();
		}
		if (E.GetEffectingButton() != EKeys::LeftMouseButton)
		{
			return FReply::Unhandled();
		}
		if (!A->MeubleEnMain.IsNone())
		{
			const FName Id = A->MeubleEnMain;
			if (A->PoserMeuble(Id, Ici.X, Ici.Y, A->YawEnMain) && A->EnStock(Id) <= 0)
			{
				A->MeubleEnMain = NAME_None; // plus rien dans les cartons
			}
			return FReply::Handled();
		}
		const int32 Sous = MeubleSous(Ici);
		A->MeubleChoisi = Sous;
		if (Sous == INDEX_NONE)
		{
			return FReply::Handled();
		}
		const FMeublePose& P = A->Sauvegarde->MeublesPoses[Sous];
		Decalage = FVector2D(P.X, P.Y) - Ici;
		Tire = FVector2D(P.X, P.Y);
		bGlisse = true;
		const FMeubleCatalogue* M = TrouverMeuble(P.Id);
		A->MessageDeco(FString::Printf(TEXT("%s : tire-le pour le déplacer, molette pour tourner, Suppr pour le ranger."), M ? *M->Nom : TEXT("Meuble")), OrDeco);
		return FReply::Handled().CaptureMouse(SharedThis(this));
	}

	virtual FReply OnMouseMove(const FGeometry& G, const FPointerEvent& E) override
	{
		Souris = G.AbsoluteToLocal(E.GetScreenSpacePosition());
		if (bGlisse)
		{
			const FVector2D Ici = VersPiece(G, Souris) + Decalage;
			Tire = FVector2D(FMath::GridSnap(Ici.X, 10.f), FMath::GridSnap(Ici.Y, 10.f));
		}
		return FReply::Handled();
	}

	virtual FReply OnMouseButtonUp(const FGeometry& G, const FPointerEvent& E) override
	{
		if (!bGlisse)
		{
			return FReply::Unhandled();
		}
		bGlisse = false;
		AAppartementJoueur* A = Appart.Get();
		if (A && A->Sauvegarde && A->Sauvegarde->MeublesPoses.IsValidIndex(A->MeubleChoisi))
		{
			const FMeublePose P = A->Sauvegarde->MeublesPoses[A->MeubleChoisi];
			if (FVector2D::Distance(Tire, FVector2D(P.X, P.Y)) > 5.f)
			{
				A->DeplacerMeuble(A->MeubleChoisi, Tire.X, Tire.Y, P.Yaw);
			}
		}
		return FReply::Handled().ReleaseMouseCapture();
	}

	virtual FReply OnMouseWheel(const FGeometry& G, const FPointerEvent& E) override
	{
		if (AAppartementJoueur* A = Appart.Get())
		{
			SFenetreDecoAppartement::Tourner(A, E.GetWheelDelta() > 0.f ? 45.f : -45.f);
		}
		return FReply::Handled();
	}

	virtual void OnMouseEnter(const FGeometry& G, const FPointerEvent& E) override
	{
		bSurvol = true;
	}

	virtual void OnMouseLeave(const FPointerEvent& E) override
	{
		bSurvol = false;
	}

	virtual void OnMouseCaptureLost(const FCaptureLostEvent& E) override
	{
		bGlisse = false;
	}

private:
	TWeakObjectPtr<AAppartementJoueur> Appart;
	FVector2D Souris = FVector2D::ZeroVector;
	FVector2D Decalage = FVector2D::ZeroVector;
	FVector2D Tire = FVector2D::ZeroVector;
	bool bGlisse = false;
	bool bSurvol = false;
};

// ===================================================================================
//  Ouvrir / fermer
// ===================================================================================

void AAppartementJoueur::OuvrirDeco(int32 Onglet)
{
	if (!EstLocal() || !bDedans || !Sauvegarde || !ReglagesMeubles().bActif)
	{
		return;
	}
	OngletDeco = FMath::Clamp(Onglet, 0, 1);
	if (FenetreDeco.IsValid())
	{
		if (OngletDeco == 1)
		{
			RemplirVisites();
		}
		return; // deja ouverte : on change seulement d'onglet
	}
	APlayerController* PC = Cast<APlayerController>(GetOwner());
	ULocalPlayer* Joueur = PC ? Cast<ULocalPlayer>(PC->Player) : nullptr;
	UGameViewportClient* Vue = Joueur ? Joueur->ViewportClient : nullptr;
	if (!Vue)
	{
		return;
	}
	MeubleEnMain = NAME_None;
	MeubleChoisi = INDEX_NONE;
	MessageDeco(TEXT("Choisis un meuble dans la liste, puis clique sur le plan pour le poser."), GrisDeco);
	FenetreDeco = CreerFenetreDeco(); // remplit aussi ListeVisites
	RemplirVisites();
	Vue->AddViewportWidgetContent(FenetreDeco.ToSharedRef(), 70);

	bCurseurAvantDeco = PC->bShowMouseCursor;
	PC->bShowMouseCursor = true;
	FInputModeUIOnly Mode;
	Mode.SetWidgetToFocus(FenetreDeco);
	Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
	PC->SetInputMode(Mode);
	Son(ReglagesAppartement().SonPorte);
}

void AAppartementJoueur::FermerDeco()
{
	if (!FenetreDeco.IsValid())
	{
		return;
	}
	APlayerController* PC = Cast<APlayerController>(GetOwner());
	ULocalPlayer* Joueur = PC ? Cast<ULocalPlayer>(PC->Player) : nullptr;
	if (Joueur && Joueur->ViewportClient)
	{
		Joueur->ViewportClient->RemoveViewportWidgetContent(FenetreDeco.ToSharedRef());
	}
	FenetreDeco.Reset();
	ListeVisites.Reset();
	MeubleEnMain = NAME_None;
	MeubleChoisi = INDEX_NONE;
	if (PC)
	{
		PC->bShowMouseCursor = bCurseurAvantDeco;
		PC->SetInputMode(FInputModeGameOnly());
	}
	if (FSlateApplication::IsInitialized())
	{
		FSlateApplication::Get().SetAllUserFocusToGameViewport();
	}
	if (Sauvegarde)
	{
		EcrireSauvegarde();
	}
}

// ===================================================================================
//  Contenu de la fenetre
// ===================================================================================

TSharedRef<SWidget> AAppartementJoueur::CreerFenetreDeco()
{
	TWeakObjectPtr<AAppartementJoueur> Moi(this);
	auto VisibleSi = [Moi](int32 Onglet)
	{
		return TAttribute<EVisibility>::Create([Moi, Onglet]()
		{
			return Moi.IsValid() && Moi->OngletDeco == Onglet ? EVisibility::Visible : EVisibility::Collapsed;
		});
	};
	auto CouleurOnglet = [Moi](int32 Onglet, const FLinearColor& C)
	{
		return TAttribute<FSlateColor>::Create([Moi, Onglet, C]()
		{
			return FSlateColor(Moi.IsValid() && Moi->OngletDeco == Onglet ? C : C * 0.35f);
		});
	};

	return SNew(SFenetreDecoAppartement)
		.Appartement(Moi)
		[
			SNew(SBox)
			.HAlign(HAlign_Center)
			.VAlign(VAlign_Center)
			[
				SNew(SBorder)
				.BorderImage(FondDeco())
				.BorderBackgroundColor(FLinearColor(0.02f, 0.03f, 0.06f, 0.93f))
				.Padding(FMargin(14.f))
				[
					SNew(SVerticalBox)
					// ---- Titre, onglets, pieces, FERMER ----
					+ SVerticalBox::Slot().AutoHeight()
					[
						SNew(SHorizontalBox)
						+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.f, 0.f, 16.f, 0.f)
						[
							SNew(STextBlock)
							.Text(FText::FromString(ReglagesAppartement().Titre))
							.Font(Police(20))
							.ColorAndOpacity(FLinearColor::White)
						]
						+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(4.f, 0.f)
						[
							SNew(SButton)
							.ButtonColorAndOpacity(CouleurOnglet(0, BleuDeco))
							.ContentPadding(FMargin(12.f, 4.f))
							.OnClicked_Lambda([Moi]() { if (Moi.IsValid()) { Moi->OngletDeco = 0; } return FReply::Handled(); })
							[
								SNew(STextBlock).Text(FText::FromString(TEXT("DÉCORER"))).Font(Police(13)).ColorAndOpacity(FLinearColor::White)
							]
						]
						+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(4.f, 0.f)
						[
							SNew(SButton)
							.ButtonColorAndOpacity(CouleurOnglet(1, FLinearColor(1.f, 0.5f, 0.05f)))
							.ContentPadding(FMargin(12.f, 4.f))
							.Visibility(ReglagesMeubles().bVisites ? EVisibility::Visible : EVisibility::Collapsed)
							.OnClicked_Lambda([Moi]() { if (Moi.IsValid()) { Moi->OngletDeco = 1; Moi->RemplirVisites(); } return FReply::Handled(); })
							[
								SNew(STextBlock).Text(FText::FromString(TEXT("VISITER UN AMI"))).Font(Police(13)).ColorAndOpacity(FLinearColor::White)
							]
						]
						+ SHorizontalBox::Slot().FillWidth(1.f)
						[
							SNew(SSpacer)
						]
						+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(12.f, 0.f)
						[
							SNew(STextBlock)
							.Font(Police(16))
							.ColorAndOpacity(OrDeco)
							.Text_Lambda([Moi]()
							{
								const int32 N = Moi.IsValid() ? Moi->PiecesJoueur() : -1;
								return FText::FromString(N >= 0 ? FString::Printf(TEXT("%d  PIÈCES"), N) : FString(TEXT("PIÈCES : non installées")));
							})
						]
						+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
						[
							BoutonDeco(TEXT("FERMER"), FLinearColor(0.8f, 0.1f, 0.1f), [Moi]() { if (Moi.IsValid()) { Moi->FermerDeco(); } }, true, EVisibility::Visible, 13)
						]
					]
					// ---- Message ----
					+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 8.f)
					[
						SNew(STextBlock)
						.Font(Police(12))
						.Text_Lambda([Moi]() { return FText::FromString(Moi.IsValid() ? Moi->TexteMsgDeco : FString()); })
						.ColorAndOpacity_Lambda([Moi]() { return FSlateColor(Moi.IsValid() ? Moi->CouleurMsgDeco : FLinearColor::White); })
					]
					// ---- Onglet DECORER : catalogue + plan ----
					+ SVerticalBox::Slot().AutoHeight()
					[
						SNew(SHorizontalBox)
						.Visibility(VisibleSi(0))
						+ SHorizontalBox::Slot().AutoWidth()
						[
							SNew(SBox)
							.WidthOverride(450.f)
							.HeightOverride(620.f)
							[
								CreerListeMeubles()
							]
						]
						+ SHorizontalBox::Slot().AutoWidth().Padding(14.f, 0.f, 0.f, 0.f)
						[
							SNew(SVerticalBox)
							+ SVerticalBox::Slot().AutoHeight()
							[
								SNew(SBorder)
								.BorderImage(FondDeco())
								.BorderBackgroundColor(FLinearColor(0.5f, 0.5f, 0.55f))
								.Padding(FMargin(2.f))
								[
									SNew(SPlanAppartement).Appartement(Moi)
								]
							]
							+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 6.f, 0.f, 0.f)
							[
								SNew(SHorizontalBox)
								+ SHorizontalBox::Slot().AutoWidth().Padding(0.f, 0.f, 6.f, 0.f)
								[
									BoutonDeco(TEXT("TOURNER"), FLinearColor(0.2f, 0.4f, 0.8f), [Moi]() { if (Moi.IsValid()) { SFenetreDecoAppartement::Tourner(Moi.Get(), 45.f); } },
										TAttribute<bool>::Create([Moi]() { return Moi.IsValid() && (!Moi->MeubleEnMain.IsNone() || Moi->MeubleChoisi != INDEX_NONE); }))
								]
								+ SHorizontalBox::Slot().AutoWidth().Padding(0.f, 0.f, 6.f, 0.f)
								[
									BoutonDeco(TEXT("RANGER"), FLinearColor(0.6f, 0.35f, 0.1f), [Moi]() { if (Moi.IsValid()) { Moi->RangerMeuble(Moi->MeubleChoisi); } },
										TAttribute<bool>::Create([Moi]() { return Moi.IsValid() && Moi->Sauvegarde && Moi->Sauvegarde->MeublesPoses.IsValidIndex(Moi->MeubleChoisi); }))
								]
								+ SHorizontalBox::Slot().FillWidth(1.f)
								[
									SNew(SSpacer)
								]
								+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
								[
									SNew(STextBlock)
									.Font(Police(11))
									.ColorAndOpacity(GrisDeco)
									.Text_Lambda([Moi]()
									{
										return FText::FromString(Moi.IsValid() && Moi->Sauvegarde
											? FString::Printf(TEXT("%d / %d meubles posés"), Moi->Sauvegarde->MeublesPoses.Num(), ReglagesMeubles().MaxMeubles)
											: FString());
									})
								]
							]
						]
					]
					// ---- Onglet VISITER ----
					+ SVerticalBox::Slot().AutoHeight()
					[
						SNew(SBox)
						.WidthOverride(904.f)
						.HeightOverride(620.f)
						.Visibility(VisibleSi(1))
						[
							SNew(SVerticalBox)
							+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 0.f, 0.f, 8.f)
							[
								SNew(SHorizontalBox)
								+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
								[
									SNew(STextBlock)
									.Font(Police(14))
									.ColorAndOpacity(FLinearColor::White)
									.Text_Lambda([Moi]()
									{
										const bool bFerme = Moi.IsValid() && Moi->Sauvegarde && Moi->Sauvegarde->bPorteFermee;
										return FText::FromString(bFerme ? TEXT("Ta porte est FERMÉE : personne ne peut venir.")
											: TEXT("Ta porte est OUVERTE : les autres joueurs peuvent venir voir ta déco."));
									})
								]
								+ SHorizontalBox::Slot().AutoWidth().Padding(12.f, 0.f)
								[
									BoutonDeco(TEXT("OUVRIR / FERMER MA PORTE"), FLinearColor(0.6f, 0.35f, 0.05f), [Moi]() { if (Moi.IsValid()) { Moi->ChangerPorte(); } })
								]
								+ SHorizontalBox::Slot().FillWidth(1.f)
								[
									SNew(SSpacer)
								]
								+ SHorizontalBox::Slot().AutoWidth()
								[
									BoutonDeco(TEXT("ACTUALISER"), FLinearColor(0.2f, 0.4f, 0.8f), [Moi]() { if (Moi.IsValid()) { Moi->RemplirVisites(); } })
								]
							]
							+ SVerticalBox::Slot().FillHeight(1.f)
							[
								SNew(SScrollBox)
								+ SScrollBox::Slot()
								[
									SAssignNew(ListeVisites, SVerticalBox)
								]
							]
						]
					]
					// ---- Aide ----
					+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 8.f, 0.f, 0.f)
					[
						SNew(STextBlock)
						.Font(Police(10, false))
						.ColorAndOpacity(GrisDeco)
						.Text(FText::FromString(TEXT("Clic gauche : poser / prendre un meuble   •   Molette ou R : tourner   •   Clic droit : annuler   •   Suppr : ranger   •   Échap : fermer")))
					]
				]
			]
		];
}

TSharedRef<SWidget> AAppartementJoueur::CreerListeMeubles()
{
	TWeakObjectPtr<AAppartementJoueur> Moi(this);
	TSharedRef<SScrollBox> Liste = SNew(SScrollBox);
	const TArray<FMeubleCatalogue>& Cat = ReglagesMeubles().Catalogue;
	for (int32 i = 0; i < Cat.Num(); ++i)
	{
		const FMeubleCatalogue& M = Cat[i];
		const FName Id = M.Id;
		const FLinearColor Pastille = M.Couleur;
		const bool bAGagner = M.EstAGagner();
		FString Prix;
		if (bAGagner)
		{
			Prix = FString::Printf(TEXT("À GAGNER : %s"), *M.TexteCondition);
		}
		else
		{
			Prix = M.Prix > 0 ? FString::Printf(TEXT("%d pièces"), M.Prix) : FString(TEXT("GRATUIT"));
		}
		const int32 PrixMeuble = M.Prix;
		Liste->AddSlot()
		.Padding(FMargin(0.f, 0.f, 6.f, 4.f))
		[
			SNew(SBorder)
			.BorderImage(FondDeco())
			.BorderBackgroundColor_Lambda([Moi, Id]()
			{
				const bool bEnMain = Moi.IsValid() && Moi->MeubleEnMain == Id;
				return FSlateColor(bEnMain ? FLinearColor(0.10f, 0.30f, 0.50f, 0.9f) : FLinearColor(0.08f, 0.09f, 0.13f, 0.9f));
			})
			.Padding(FMargin(8.f, 5.f))
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.f, 0.f, 8.f, 0.f)
				[
					SNew(SBox).WidthOverride(18.f).HeightOverride(18.f)
					[
						SNew(SBorder).BorderImage(FondDeco()).BorderBackgroundColor(Pastille)
					]
				]
				+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)
				[
					SNew(SVerticalBox)
					+ SVerticalBox::Slot().AutoHeight()
					[
						SNew(STextBlock).Text(FText::FromString(M.Nom)).Font(Police(12)).ColorAndOpacity(FLinearColor::White)
					]
					+ SVerticalBox::Slot().AutoHeight()
					[
						SNew(STextBlock)
						.Font(Police(9, false))
						.Text_Lambda([Moi, Id, Prix]()
						{
							const int32 N = Moi.IsValid() ? Moi->EnStock(Id) : 0;
							return FText::FromString(N > 0 ? FString::Printf(TEXT("%s   •   %d dans tes cartons"), *Prix, N) : Prix);
						})
						.ColorAndOpacity_Lambda([Moi, Id, bAGagner]()
						{
							const int32 N = Moi.IsValid() ? Moi->EnStock(Id) : 0;
							return FSlateColor(N > 0 ? FLinearColor(0.4f, 1.f, 0.5f) : (bAGagner ? FLinearColor(0.85f, 0.6f, 1.f) : OrDeco));
						})
					]
				]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(4.f, 0.f, 0.f, 0.f)
				[
					BoutonDeco(PrixMeuble > 0 ? TEXT("ACHETER") : TEXT("PRENDRE"), FLinearColor(0.75f, 0.55f, 0.05f),
						[Moi, Id]() { if (Moi.IsValid()) { Moi->AcheterMeuble(Id); } },
						TAttribute<bool>::Create([Moi, PrixMeuble]() { return Moi.IsValid() && Moi->PiecesJoueur() >= PrixMeuble; }),
						bAGagner ? EVisibility::Collapsed : EVisibility::Visible, 10)
				]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(4.f, 0.f, 0.f, 0.f)
				[
					BoutonDeco(TEXT("POSER"), FLinearColor(0.1f, 0.55f, 0.2f),
						[Moi, Id]()
						{
							if (Moi.IsValid())
							{
								Moi->MeubleEnMain = Id;
								Moi->YawEnMain = 0.f;
								Moi->MeubleChoisi = INDEX_NONE;
								Moi->MessageDeco(TEXT("Clique sur le plan pour le poser (molette pour le tourner)."), FLinearColor(0.3f, 1.f, 0.4f));
							}
						},
						TAttribute<bool>::Create([Moi, Id]() { return Moi.IsValid() && Moi->EnStock(Id) > 0; }), EVisibility::Visible, 10)
				]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(4.f, 0.f, 0.f, 0.f)
				[
					BoutonDeco(TEXT("VENDRE"), FLinearColor(0.45f, 0.1f, 0.1f),
						[Moi, Id]() { if (Moi.IsValid()) { Moi->VendreMeuble(Id); } },
						true,
						TAttribute<EVisibility>::Create([Moi, Id, bAGagner, PrixMeuble]()
						{
							return Moi.IsValid() && !bAGagner && PrixMeuble > 0 && Moi->EnStock(Id) > 0 ? EVisibility::Visible : EVisibility::Collapsed;
						}), 10)
				]
			]
		];
	}
	if (Cat.Num() == 0)
	{
		Liste->AddSlot()
		[
			SNew(STextBlock)
			.Font(Police(12))
			.ColorAndOpacity(GrisDeco)
			.Text(FText::FromString(TEXT("Aucun meuble : vérifie Plugins\\ChellesAppartement\\Meubles.txt")))
		];
	}
	return Liste;
}

void AAppartementJoueur::RemplirVisites()
{
	if (!ListeVisites.IsValid())
	{
		return;
	}
	ListeVisites->ClearChildren();
	TWeakObjectPtr<AAppartementJoueur> Moi(this);
	AAppartementAnnuaire* Annuaire = nullptr;
	for (TActorIterator<AAppartementAnnuaire> It(GetWorld()); It; ++It)
	{
		Annuaire = *It;
		break;
	}
	int32 Nombre = 0;
	if (Annuaire)
	{
		for (const FPorteAppartement& P : Annuaire->Portes)
		{
			if (P.Numero == Numero)
			{
				continue; // c'est moi
			}
			++Nombre;
			const int32 N = P.Numero;
			const bool bOuverte = P.bOuverte;
			ListeVisites->AddSlot()
			.AutoHeight()
			.Padding(FMargin(0.f, 0.f, 0.f, 6.f))
			[
				SNew(SBorder)
				.BorderImage(FondDeco())
				.BorderBackgroundColor(FLinearColor(0.08f, 0.09f, 0.13f, 0.9f))
				.Padding(FMargin(12.f, 8.f))
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)
					[
						SNew(SVerticalBox)
						+ SVerticalBox::Slot().AutoHeight()
						[
							SNew(STextBlock)
							.Text(FText::FromString(FString::Printf(TEXT("Chez %s"), P.Nom.IsEmpty() ? TEXT("un joueur") : *P.Nom)))
							.Font(Police(15))
							.ColorAndOpacity(FLinearColor::White)
						]
						+ SVerticalBox::Slot().AutoHeight()
						[
							SNew(STextBlock)
							.Text(FText::FromString(FString::Printf(TEXT("%d meuble%s   •   %d visiteur%s en ce moment   •   porte %s"),
								P.Meubles, P.Meubles > 1 ? TEXT("s") : TEXT(""), P.Visiteurs, P.Visiteurs > 1 ? TEXT("s") : TEXT(""),
								bOuverte ? TEXT("OUVERTE") : TEXT("FERMÉE"))))
							.Font(Police(10, false))
							.ColorAndOpacity(bOuverte ? FLinearColor(0.4f, 1.f, 0.5f) : FLinearColor(1.f, 0.4f, 0.4f))
						]
					]
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
					[
						BoutonDeco(TEXT("VISITER"), FLinearColor(1.f, 0.5f, 0.05f),
							[Moi, N]()
							{
								if (Moi.IsValid())
								{
									Moi->FermerDeco();
									Moi->ServeurVisiter(N);
								}
							}, bOuverte, EVisibility::Visible, 13)
					]
				]
			];
		}
	}
	if (Nombre == 0)
	{
		ListeVisites->AddSlot()
		.AutoHeight()
		[
			SNew(STextBlock)
			.Font(Police(13))
			.ColorAndOpacity(GrisDeco)
			.AutoWrapText(true)
			.Text(FText::FromString(TEXT("Personne d'autre n'est connecté pour l'instant. En multijoueur, les appartements des autres joueurs apparaissent ici : clique sur VISITER pour aller voir leur déco (s'ils ont laissé leur porte ouverte).")))
		];
	}
}
