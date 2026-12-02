// CHELLES 3D - Tourelles des cites : lecture de Tourelles.txt, chargement des effets, sons fabriques par le code
#include "TourellesCites.h"

#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

namespace
{
	FReglagesTourellesCites GReglagesCites;
	bool GReglagesCitesLus = false;

	bool CitesOui(const FString& Texte)
	{
		const FString T = Texte.TrimStartAndEnd();
		return T.Equals(TEXT("Oui"), ESearchCase::IgnoreCase) || T.Equals(TEXT("1")) || T.Equals(TEXT("True"), ESearchCase::IgnoreCase)
			|| T.Equals(TEXT("Vrai"), ESearchCase::IgnoreCase) || T.Equals(TEXT("Yes"), ESearchCase::IgnoreCase);
	}

	TArray<FString> CitesListe(const FString& Valeur, const TCHAR* Separateur)
	{
		TArray<FString> Morceaux;
		Valeur.ParseIntoArray(Morceaux, Separateur, true);
		for (FString& M : Morceaux)
		{
			M.TrimStartAndEndInline();
		}
		Morceaux.RemoveAll([](const FString& M) { return M.IsEmpty(); });
		return Morceaux;
	}

	TArray<float> CitesNombres(const FString& Valeur)
	{
		TArray<float> Nombres;
		for (const FString& M : CitesListe(Valeur, TEXT(",")))
		{
			Nombres.Add(FCString::Atof(*M));
		}
		return Nombres;
	}

	bool CitesCouleur(const FString& Valeur, FLinearColor& Couleur)
	{
		const TArray<float> N = CitesNombres(Valeur);
		if (N.Num() < 3)
		{
			return false;
		}
		Couleur = FLinearColor::FromSRGBColor(FColor(
			(uint8)FMath::Clamp((int32)N[0], 0, 255), (uint8)FMath::Clamp((int32)N[1], 0, 255), (uint8)FMath::Clamp((int32)N[2], 0, 255)));
		return true;
	}

	void LireReglagesCites()
	{
		FReglagesTourellesCites R;
		R.NomsIgnores = { TEXT("Tree"), TEXT("Arbre"), TEXT("Foliage"), TEXT("Lamp"), TEXT("Lampadaire"), TEXT("Pole"), TEXT("Poteau"),
			TEXT("Antenna"), TEXT("Antenne"), TEXT("Crane"), TEXT("Grue"), TEXT("Sky"), TEXT("Nuage"), TEXT("Cloud") };

		const FString Chemin = FPaths::Combine(DossierTourellesCites(), TEXT("Tourelles.txt"));
		TArray<FString> Lignes;
		if (!FFileHelper::LoadFileToStringArray(Lignes, *Chemin))
		{
			UE_LOG(LogTemp, Warning, TEXT("[TourellesCites] %s introuvable : reglages par defaut."), *Chemin);
		}
		bool bIgnoresVides = false;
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
			auto Est = [&Cle](const TCHAR* Nom) { return Cle.Equals(Nom, ESearchCase::IgnoreCase); };

			if (Est(TEXT("Actif")))                     R.bActif = CitesOui(Valeur);
			else if (Est(TEXT("PlacementAuto")))        R.bAuto = CitesOui(Valeur);
			else if (Est(TEXT("HauteurImmeubleMin")))   R.HauteurMin = FMath::Clamp(N, 4.f, 100.f) * 100.f;
			else if (Est(TEXT("SurfaceCiteMin")))       R.SurfaceMin = FMath::Clamp(N, 100.f, 200000.f);
			else if (Est(TEXT("ImmeublesMin")))         R.ImmeublesMin = FMath::Clamp((int32)N, 1, 50);
			else if (Est(TEXT("NombreCitesMax")))       R.MaxCites = FMath::Clamp((int32)N, 0, 40);
			else if (Est(TEXT("TourellesParCite")))     R.TourellesParCite = FMath::Clamp((int32)N, 1, 8);
			else if (Est(TEXT("DistanceDevantFacade"))) R.DistanceDevant = FMath::Clamp(N, 2.f, 60.f) * 100.f;
			else if (Est(TEXT("EcartEntreTourelles")))  R.EcartMin = FMath::Clamp(N, 3.f, 500.f) * 100.f;
			else if (Est(TEXT("FinesseSondage")))       R.TailleCase = FMath::Clamp(N, 2.f, 30.f) * 100.f;
			else if (Est(TEXT("DistanceRegroupement"))) R.DistanceRegroupement = FMath::Clamp(N, 5.f, 200.f) * 100.f;
			else if (Est(TEXT("RayonRecherche")))       R.RayonRecherche = FMath::Clamp(N, 50.f, 10000.f) * 100.f;
			else if (Est(TEXT("PasUnImmeuble")))
			{
				if (!bIgnoresVides) { R.NomsIgnores.Reset(); bIgnoresVides = true; }
				R.NomsIgnores.Append(CitesListe(Valeur, TEXT(",")));
			}
			else if (Est(TEXT("Place")))
			{
				// Place=X,Y,Z  ou  Place=X,Y,Z,Cap  (coordonnees Unreal en cm, donnees par Chelles.Tourelles Ici)
				const TArray<float> V = CitesNombres(Valeur);
				if (V.Num() >= 3)
				{
					FPlaceTourelleCite P;
					P.Position = FVector(V[0], V[1], V[2]);
					P.Cap = V.Num() >= 4 ? V[3] : 0.f;
					P.bManuelle = true;
					R.Places.Add(P);
				}
			}
			else if (Est(TEXT("Interdit")))
			{
				// Interdit=X,Y,Rayon(m)
				const TArray<float> V = CitesNombres(Valeur);
				if (V.Num() >= 2)
				{
					FInterditTourelleCite I;
					I.Centre = FVector2D(V[0], V[1]);
					I.Rayon = (V.Num() >= 3 ? V[2] : 15.f) * 100.f;
					R.Interdits.Add(I);
				}
			}
			else if (Est(TEXT("PorteeMetres")))         R.PorteeMetres = FMath::Clamp(N, 5.f, 200.f);
			else if (Est(TEXT("AlerteMetres")))         R.AlerteMetres = FMath::Clamp(N, 0.f, 100.f);
			else if (Est(TEXT("DelaiAvantTir")))        R.DelaiAvantTir = FMath::Clamp(N, 0.f, 10.f);
			else if (Est(TEXT("TirsParSeconde")))       R.TirsParSeconde = FMath::Clamp(N, 0.1f, 10.f);
			else if (Est(TEXT("Degats")))               R.Degats = FMath::Clamp(N, 0.f, 1000.f);
			else if (Est(TEXT("Precision")))            R.Precision = FMath::Clamp(N > 1.f ? N / 100.f : N, 0.f, 1.f);
			else if (Est(TEXT("VitesseRotation")))      R.VitesseRotation = FMath::Clamp(N, 0.5f, 30.f);
			else if (Est(TEXT("CoupsPourDetruire")))    R.CoupsPourDetruire = FMath::Clamp(N, 1.f, 100.f);
			else if (Est(TEXT("DegatsReference")))      R.DegatsReference = FMath::Max(1.f, N);
			else if (Est(TEXT("CoupsDesEnnemis")))      R.bCoupsDesEnnemis = CitesOui(Valeur);
			else if (Est(TEXT("PorteeArmesJoueur")))    R.PorteeTirJoueur = FMath::Clamp(N, 5.f, 1000.f) * 100.f;
			else if (Est(TEXT("ReapparitionMinutes")))  R.ReapparitionMinutes = FMath::Clamp(N, 0.f, 600.f);
			else if (Est(TEXT("Taille")))               R.Echelle = FMath::Clamp(N, 0.3f, 4.f);
			else if (Est(TEXT("CouleurCorps")))         CitesCouleur(Valeur, R.CouleurCorps);
			else if (Est(TEXT("CouleurBande")))         CitesCouleur(Valeur, R.CouleurAccent);
			else if (Est(TEXT("CouleurOeilRepos")))     CitesCouleur(Valeur, R.CouleurOeilRepos);
			else if (Est(TEXT("CouleurOeilAlerte")))    CitesCouleur(Valeur, R.CouleurOeilAlerte);
			else if (Est(TEXT("CouleurTraceur")))       CitesCouleur(Valeur, R.CouleurTraceur);
			else if (Est(TEXT("Modele")))               R.Modele = Valeur;
			else if (Est(TEXT("DureeFlammes")))         R.DureeFlammes = FMath::Clamp(N, 0.f, 120.f);
			else if (Est(TEXT("DistanceEffets")))       R.DistanceEffets = FMath::Clamp(N, 10.f, 1000.f) * 100.f;
			else if (Est(TEXT("VolumeTir")))            R.VolumeTir = FMath::Clamp(N, 0.f, 4.f);
			else if (Est(TEXT("VolumeExplosion")))      R.VolumeExplosion = FMath::Clamp(N, 0.f, 4.f);
			else if (Est(TEXT("EffetExplosion")))       R.EffetExplosion = Valeur;
			else if (Est(TEXT("EffetFeu")))             R.EffetFeu = Valeur;
			else if (Est(TEXT("EffetFumee")))           R.EffetFumee = Valeur;
			else if (Est(TEXT("EffetEtincelles")))      R.EffetEtincelles = Valeur;
			else if (Est(TEXT("SonExplosion")))         R.SonExplosion = Valeur;
		}
		GReglagesCites = R;
		UE_LOG(LogTemp, Log, TEXT("[TourellesCites] Reglages lus : actif=%d auto=%d, %d places a la main, portee %.0f m, %.1f tirs/s, degats %.0f, detruite en %.0f coups"),
			R.bActif ? 1 : 0, R.bAuto ? 1 : 0, R.Places.Num(), R.PorteeMetres, R.TirsParSeconde, R.Degats, R.CoupsPourDetruire);
	}
}

FString DossierTourellesCites()
{
	return FPaths::Combine(FPaths::ProjectPluginsDir(), TEXT("ChellesTourellesCites"));
}

const FReglagesTourellesCites& ReglagesTourellesCites()
{
	if (!GReglagesCitesLus)
	{
		LireReglagesCites();
		GReglagesCitesLus = true;
	}
	return GReglagesCites;
}

void RelireReglagesTourellesCites()
{
	LireReglagesCites();
	GReglagesCitesLus = true;
}

UObject* ChargerObjetTourellesCites(const FString& Chemins, UClass* Classe)
{
	for (FString Chemin : CitesListe(Chemins, TEXT(";")))
	{
		if (Chemin.Equals(TEXT("Aucun"), ESearchCase::IgnoreCase) || Chemin.Equals(TEXT("Rien"), ESearchCase::IgnoreCase))
		{
			return nullptr;
		}
		// "StaticMesh'/Game/...'" (Copy Reference) -> /Game/...
		int32 Guillemet = INDEX_NONE;
		if (Chemin.FindChar(TEXT('\''), Guillemet))
		{
			Chemin = Chemin.Mid(Guillemet + 1);
			Chemin.RemoveFromEnd(TEXT("'"));
		}
		if (!Chemin.Contains(TEXT(".")))
		{
			Chemin += TEXT(".") + FPaths::GetBaseFilename(Chemin);
		}
		if (UObject* Objet = StaticLoadObject(Classe, nullptr, *Chemin, nullptr, LOAD_NoWarn | LOAD_Quiet))
		{
			return Objet;
		}
	}
	return nullptr;
}

// ====================================================================== Sons

namespace
{
	const int32 FrequenceSonCite = 44100;
}

USonTourelleCite::USonTourelleCite(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	SetSampleRate(FrequenceSonCite);
	NumChannels = 1;
	Duration = INDEFINITELY_LOOPING_DURATION;
	bLooping = false;
	SoundGroup = SOUNDGROUP_Default;
}

int32 USonTourelleCite::OnGeneratePCMAudio(TArray<uint8>& OutAudio, int32 NumSamples)
{
	OutAudio.Reset();
	OutAudio.AddZeroed(NumSamples * sizeof(int16));
	int16* Sortie = reinterpret_cast<int16*>(OutAudio.GetData());
	const float DeuxPi = 2.f * PI;

	for (int32 i = 0; i < NumSamples; ++i)
	{
		const float T = (float)Echantillon / (float)FrequenceSonCite;
		++Echantillon;
		float Valeur = 0.f;
		if (Genre == 0)
		{
			// Tir sec et metallique : claquement de bruit + petit "piou" qui descend
			if (T < 0.2f)
			{
				Graine = Graine * 1664525u + 1013904223u;
				const float Blanc = ((Graine >> 9) & 0xFFFF) / 32768.f - 1.f;
				Bruit += 0.55f * (Blanc - Bruit);
				const float Hauteur = 220.f + 900.f * FMath::Exp(-T * 30.f);
				Phase += DeuxPi * Hauteur / (float)FrequenceSonCite;
				if (Phase > DeuxPi) Phase -= DeuxPi;
				Valeur = (0.7f * Bruit * FMath::Exp(-T * 45.f) + 0.45f * FMath::Sin(Phase) * FMath::Exp(-T * 18.f))
					* FMath::Clamp(T / 0.0015f, 0.f, 1.f);
			}
		}
		else
		{
			// Alerte : deux bips graves "tu es repere"
			const bool bSon = (T < 0.12f) || (T > 0.2f && T < 0.32f);
			if (bSon)
			{
				Phase += DeuxPi * 330.f / (float)FrequenceSonCite;
				if (Phase > DeuxPi) Phase -= DeuxPi;
				Valeur = 0.35f * (FMath::Sin(Phase) > 0.f ? 1.f : -1.f) * 0.6f;
			}
		}
		Sortie[i] = (int16)FMath::Clamp((int32)(Valeur * 32767.f), -32767, 32767);
	}
	return NumSamples;
}
