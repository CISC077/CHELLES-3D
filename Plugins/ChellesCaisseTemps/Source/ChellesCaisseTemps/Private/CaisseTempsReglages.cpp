// CHELLES 3D - Caisse du temps de jeu : lecture de CaisseTemps.txt
#include "CaisseTempsTypes.h"

#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

namespace ChellesCaisseTemps
{
	namespace
	{
		bool CaisseEstOui(const FString& Texte)
		{
			return Texte.Equals(TEXT("Oui"), ESearchCase::IgnoreCase) || Texte.Equals(TEXT("1")) || Texte.Equals(TEXT("true"), ESearchCase::IgnoreCase)
				|| Texte.Equals(TEXT("Yes"), ESearchCase::IgnoreCase);
		}

		/** "40-80" ou "60" */
		void CaisseIntervalle(const FString& Texte, int32& Min, int32& Max)
		{
			FString A, B;
			if (Texte.Split(TEXT("-"), &A, &B))
			{
				Min = FMath::Clamp(FCString::Atoi(*A.TrimStartAndEnd()), 0, 100000);
				Max = FMath::Clamp(FCString::Atoi(*B.TrimStartAndEnd()), Min, 100000);
			}
			else
			{
				Min = Max = FMath::Clamp(FCString::Atoi(*Texte), 0, 100000);
			}
		}

		void CaisseParDefaut(FReglagesCaisseTemps& R)
		{
			R = FReglagesCaisseTemps();
			FLotCaisse& C = R.Lots[Commune];
			C.PiecesMin = 40; C.PiecesMax = 80; C.XP = 50; C.bVie = false; C.Mitrailleuse = 50; C.Flammes = 0;
			FLotCaisse& Ra = R.Lots[Rare];
			Ra.PiecesMin = 100; Ra.PiecesMax = 150; Ra.XP = 120; Ra.bVie = true; Ra.Mitrailleuse = 100; Ra.Flammes = 50;
			FLotCaisse& L = R.Lots[Legendaire];
			L.PiecesMin = 250; L.PiecesMax = 350; L.XP = 300; L.bVie = true; L.Mitrailleuse = 200; L.Flammes = 100;
		}
	}

	void ChargerReglagesCaisse(FReglagesCaisseTemps& R)
	{
		CaisseParDefaut(R);
		const FString Chemin = FPaths::Combine(FPaths::ProjectPluginsDir(), TEXT("ChellesCaisseTemps"), TEXT("CaisseTemps.txt"));
		TArray<FString> Lignes;
		if (!FFileHelper::LoadFileToStringArray(Lignes, *Chemin))
		{
			UE_LOG(LogTemp, Warning, TEXT("[CaisseTemps] %s introuvable : reglages par defaut."), *Chemin);
			return;
		}
		const TCHAR* NomsLots[NombreRaretes] = { TEXT("Commune"), TEXT("Rare"), TEXT("Legendaire") };
		for (FString Ligne : Lignes)
		{
			Ligne.TrimStartAndEndInline();
			if (Ligne.IsEmpty() || Ligne.StartsWith(TEXT("#")) || Ligne.StartsWith(TEXT(";")))
			{
				continue;
			}
			FString Cle, Valeur;
			if (!Ligne.Split(TEXT("="), &Cle, &Valeur))
			{
				continue;
			}
			Cle.TrimStartAndEndInline();
			Valeur.TrimStartAndEndInline();
			const float N = FCString::Atof(*Valeur.Replace(TEXT(","), TEXT(".")));
			const int32 I = FMath::RoundToInt(N);
			auto Est = [&Cle](const TCHAR* Nom) { return Cle.Equals(Nom, ESearchCase::IgnoreCase); };

			if (Est(TEXT("Caisse.Active"))) R.bActif = CaisseEstOui(Valeur);
			else if (Est(TEXT("Caisse.Minutes"))) R.Intervalle = FMath::Clamp(N, 0.5f, 600.f) * 60.f;
			else if (Est(TEXT("Caisse.AbsenceMinutes"))) R.Absence = FMath::Clamp(N, 0.f, 120.f) * 60.f;
			else if (Est(TEXT("Caisse.Distance"))) R.Distance = FMath::Clamp(N, 1.f, 20.f) * 100.f;
			else if (Est(TEXT("Caisse.Suivre"))) R.Suivre = FMath::Clamp(N, 20.f, 1000.f) * 100.f;
			else if (Est(TEXT("Chance.Rare"))) R.ChanceRare = FMath::Clamp(I, 0, 100);
			else if (Est(TEXT("Chance.Legendaire"))) R.ChanceLegendaire = FMath::Clamp(I, 0, 100);
			else if (Est(TEXT("Legendaire.ToutesLes"))) R.LegendaireToutesLes = FMath::Clamp(I, 0, 1000);
			else if (Est(TEXT("Afficher"))) R.bAfficher = CaisseEstOui(Valeur);
			else if (Est(TEXT("Meuble.Des")))
			{
				if (Valeur.StartsWith(TEXT("Comm"), ESearchCase::IgnoreCase)) R.MeubleDes = Commune;
				else if (Valeur.StartsWith(TEXT("Rare"), ESearchCase::IgnoreCase)) R.MeubleDes = Rare;
				else if (Valeur.StartsWith(TEXT("L"), ESearchCase::IgnoreCase)) R.MeubleDes = Legendaire;
				else R.MeubleDes = 255; // Non / Jamais
			}
			else if (Est(TEXT("Modele.Caisse"))) R.ModeleCaisse = Valeur;
			else if (Est(TEXT("Modele.Ouverte"))) R.ModeleOuvert = Valeur;
			else if (Est(TEXT("Son.Arrivee"))) R.SonArrivee = Valeur;
			else if (Est(TEXT("Son.Ouverture"))) R.SonOuverture = Valeur;
			else
			{
				for (int32 r = 0; r < NombreRaretes; ++r)
				{
					const FString Debut = FString(NomsLots[r]) + TEXT(".");
					if (!Cle.StartsWith(Debut, ESearchCase::IgnoreCase))
					{
						continue;
					}
					const FString Quoi = Cle.Mid(Debut.Len());
					FLotCaisse& L = R.Lots[r];
					if (Quoi.Equals(TEXT("Pieces"), ESearchCase::IgnoreCase)) CaisseIntervalle(Valeur, L.PiecesMin, L.PiecesMax);
					else if (Quoi.Equals(TEXT("XP"), ESearchCase::IgnoreCase)) L.XP = FMath::Clamp(I, 0, 100000);
					else if (Quoi.Equals(TEXT("Vie"), ESearchCase::IgnoreCase)) L.bVie = CaisseEstOui(Valeur);
					else if (Quoi.Equals(TEXT("Mitrailleuse"), ESearchCase::IgnoreCase)) L.Mitrailleuse = FMath::Clamp(I, 0, 100000);
					else if (Quoi.Equals(TEXT("Flammes"), ESearchCase::IgnoreCase)) L.Flammes = FMath::Clamp(I, 0, 100000);
					break;
				}
			}
		}
	}

	FLinearColor CouleurCaisse(uint8 Rarete)
	{
		switch (Rarete)
		{
		case Rare: return FLinearColor(0.65f, 0.2f, 1.f);
		case Legendaire: return FLinearColor(1.f, 0.7f, 0.1f);
		default: return FLinearColor(0.2f, 0.85f, 1.f);
		}
	}

	const TCHAR* NomCaisse(uint8 Rarete)
	{
		switch (Rarete)
		{
		case Rare: return TEXT("CAISSE RARE");
		case Legendaire: return TEXT("CAISSE LÉGENDAIRE");
		default: return TEXT("CAISSE DE BUTIN");
		}
	}
}
