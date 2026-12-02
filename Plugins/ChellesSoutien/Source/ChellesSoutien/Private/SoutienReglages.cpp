// CHELLES 3D - Soutien : lecture de Soutien.txt
#include "SoutienChelles.h"

#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

namespace
{
	bool SoutienEstOui(const FString& Texte)
	{
		return Texte.Equals(TEXT("Oui"), ESearchCase::IgnoreCase) || Texte.Equals(TEXT("1")) || Texte.Equals(TEXT("true"), ESearchCase::IgnoreCase)
			|| Texte.Equals(TEXT("Yes"), ESearchCase::IgnoreCase);
	}
}

void FReglagesSoutien::Lire()
{
	*this = FReglagesSoutien();
	const FString Chemin = FPaths::Combine(FPaths::ProjectPluginsDir(), TEXT("ChellesSoutien"), TEXT("Soutien.txt"));
	TArray<FString> Lignes;
	if (!FFileHelper::LoadFileToStringArray(Lignes, *Chemin))
	{
		UE_LOG(LogTemp, Warning, TEXT("[Soutien] %s introuvable : reglages par defaut."), *Chemin);
		return;
	}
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

		if (Est(TEXT("Soutien.Actif"))) bActif = SoutienEstOui(Valeur);
		else if (Est(TEXT("Soutien.Afficher"))) bAfficher = SoutienEstOui(Valeur);
		else if (Est(TEXT("Rubix.Reanimation"))) GainReanimation = FMath::Clamp(I, 0, 10000);
		else if (Est(TEXT("Rubix.Soin"))) GainSoin = FMath::Clamp(I, 0, 10000);
		else if (Est(TEXT("Rubix.Munitions"))) GainMunitions = FMath::Clamp(I, 0, 10000);
		else if (Est(TEXT("Rubix.Objectif"))) GainObjectif = FMath::Clamp(I, 0, 10000);
		else if (Est(TEXT("Rubix.Marquage"))) GainMarquage = FMath::Clamp(I, 0, 10000);
		else if (Est(TEXT("Objectif.Rayon"))) ObjectifRayon = FMath::Clamp(N, 2.f, 200.f) * 100.f;
		else if (Est(TEXT("Objectif.Secondes"))) ObjectifIntervalle = FMath::Clamp(N, 1.f, 600.f);
		else if (Est(TEXT("Objectif.Multiplicateur"))) ObjectifMultiplicateur = FMath::Clamp(N, 1.f, 10.f);
		else if (Est(TEXT("Objectif.Mairie"))) bObjectifMairie = SoutienEstOui(Valeur);
		else if (Est(TEXT("Objectif.Refuge"))) bObjectifRefuge = SoutienEstOui(Valeur);
		else if (Est(TEXT("Objectif.Zones"))) bObjectifZones = SoutienEstOui(Valeur);
		else if (Est(TEXT("Munitions.Rayon"))) MunitionsRayon = FMath::Clamp(N, 1.f, 100.f) * 100.f;
		else if (Est(TEXT("Munitions.Mitrailleuse"))) MunitionsMitrailleuse = FMath::Clamp(I, 0, 10000);
		else if (Est(TEXT("Munitions.Flammes"))) MunitionsFlammes = FMath::Clamp(I, 0, 10000);
		else if (Est(TEXT("Munitions.AmisMax"))) MunitionsAmisMax = FMath::Clamp(I, 1, 16);
		else if (Est(TEXT("Marquage"))) bMarquage = SoutienEstOui(Valeur);
		else if (Est(TEXT("Marquage.Visee"))) MarquageVisee = FMath::Clamp(N, 0.1f, 5.f);
		else if (Est(TEXT("Marquage.Duree"))) MarquageDuree = FMath::Clamp(N, 2.f, 120.f);
		else if (Est(TEXT("Marquage.Portee"))) MarquagePortee = FMath::Clamp(N, 5.f, 500.f) * 100.f;
		else if (Est(TEXT("Marquage.Max"))) MarquageMax = FMath::Clamp(I, 1, 20);
		else if (Est(TEXT("Marquage.MemeSiTuLeTues"))) bMarquageMemeSiTuLeTues = SoutienEstOui(Valeur);
		else if (Est(TEXT("Son.Soutien"))) SonSoutien = Valeur;
		else if (Est(TEXT("Son.Marque"))) SonMarque = Valeur;
	}
}
