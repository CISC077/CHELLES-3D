// CHELLES 3D - Reactions aux tirs : lecture de Reactions.txt et chargement des effets / sons
#include "ReactionsChelles.h"

#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Particles/ParticleSystem.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundBase.h"

namespace
{
	bool ReactionsLireOui(const FString& Valeur)
	{
		return Valeur.Equals(TEXT("Oui"), ESearchCase::IgnoreCase) || Valeur.Equals(TEXT("1"))
			|| Valeur.Equals(TEXT("True"), ESearchCase::IgnoreCase) || Valeur.Equals(TEXT("Vrai"), ESearchCase::IgnoreCase);
	}

	TArray<FString> ReactionsListe(const FString& Valeur, const TCHAR* Separateur)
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

	/** Charge le premier chemin valable parmi "chemin1 ; chemin2 ; ...". "Aucun" = rien. */
	template <typename T>
	T* ReactionsCharger(const FString& Chemins)
	{
		for (FString Chemin : ReactionsListe(Chemins, TEXT(";")))
		{
			if (Chemin.Equals(TEXT("Aucun"), ESearchCase::IgnoreCase) || Chemin.Equals(TEXT("Rien"), ESearchCase::IgnoreCase))
			{
				return nullptr;
			}
			// "SoundWave'/Game/...'" (Copy Reference) -> /Game/...
			int32 Guillemet = INDEX_NONE;
			if (Chemin.FindChar(TEXT('\''), Guillemet))
			{
				Chemin = Chemin.Mid(Guillemet + 1).LeftChop(Chemin.EndsWith(TEXT("'")) ? 1 : 0);
			}
			if (!Chemin.Contains(TEXT(".")))
			{
				Chemin += TEXT(".") + FPaths::GetBaseFilename(Chemin);
			}
			if (T* Objet = LoadObject<T>(nullptr, *Chemin, nullptr, LOAD_NoWarn | LOAD_Quiet))
			{
				return Objet;
			}
		}
		return nullptr;
	}
}

FString AReactionsChelles::CheminReglages() const
{
	return FPaths::Combine(FPaths::ProjectPluginsDir(), TEXT("ChellesReactions"), TEXT("Reactions.txt"));
}

void AReactionsChelles::ChargerReglages()
{
	FReglagesReactions R; // valeurs par defaut
	R.ClassesPassants = { TEXT("PassantCharacter") };
	R.ClassesVehicules = { TEXT("VehiculeCirculation"), TEXT("WheeledVehicle"), TEXT("VoitureTouchee") };
	R.ClassesExclues = { TEXT("Bus"), TEXT("Motoneige"), TEXT("Snowmobile"), TEXT("Horse"), TEXT("Cheval") };
	R.PhrasesDouleur = { TEXT("AIE !"), TEXT("OUILLE !"), TEXT("AAAH !") };
	R.PhrasesColere = { TEXT("HE ! T'ES MALADE ?!"), TEXT("CA VA PAS LA TETE ?!"), TEXT("J'APPELLE LA POLICE !"),
		TEXT("TU VAS VOIR TOI !"), TEXT("ESPECE DE FOU !") };
	R.EffetFumee = TEXT("/Game/StarterContent/Particles/P_Smoke");
	R.EffetFeu = TEXT("/Game/StarterContent/Particles/P_Fire");
	R.EffetExplosion = TEXT("/Game/StarterContent/Particles/P_Explosion");
	R.EffetEtincelles = TEXT("/Game/StarterContent/Particles/P_Sparks");
	R.SonImpact = TEXT("Aucun");
	R.SonFeu = TEXT("/Game/StarterContent/Audio/Fire01_Cue ; /Game/StarterContent/Audio/Fire01");
	R.SonExplosion = TEXT("/Game/StarterContent/Audio/Explosion_Cue ; /Game/StarterContent/Audio/Explosion01 ; /Game/StarterContent/Audio/Explosion02");
	R.SonDouleur = TEXT("Aucun");
	R.SonColere = TEXT("Aucun");

	TArray<FString> Lignes;
	if (!FFileHelper::LoadFileToStringArray(Lignes, *CheminReglages()))
	{
		UE_LOG(LogTemp, Warning, TEXT("[Reactions] %s introuvable : reglages par defaut."), *CheminReglages());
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
		const float N = FCString::Atof(*Valeur);

		if (Cle == TEXT("Actif"))                   R.bActif = ReactionsLireOui(Valeur);
		else if (Cle == TEXT("Passants"))           R.bPassants = ReactionsLireOui(Valeur);
		else if (Cle == TEXT("Ragdoll"))            R.bRagdoll = ReactionsLireOui(Valeur);
		else if (Cle == TEXT("TempsAuSol"))         R.TempsAuSol = FMath::Clamp(N, 0.3f, 30.f);
		else if (Cle == TEXT("TempsColere"))        R.TempsColere = FMath::Clamp(N, 0.f, 60.f);
		else if (Cle == TEXT("VitesseColere"))      R.VitesseColere = FMath::Clamp(N, 0.5f, 4.f);
		else if (Cle == TEXT("ForceChute"))         R.ForceChute = FMath::Clamp(N, 0.f, 3000.f);
		else if (Cle == TEXT("ClassesPassants"))    R.ClassesPassants = ReactionsListe(Valeur, TEXT(","));
		else if (Cle == TEXT("PhrasesDouleur"))     R.PhrasesDouleur = ReactionsListe(Valeur, TEXT("|"));
		else if (Cle == TEXT("PhrasesColere"))      R.PhrasesColere = ReactionsListe(Valeur, TEXT("|"));
		else if (Cle == TEXT("SonDouleur"))         R.SonDouleur = Valeur;
		else if (Cle == TEXT("SonColere"))          R.SonColere = Valeur;
		else if (Cle == TEXT("Vehicules"))          R.bVehicules = ReactionsLireOui(Valeur);
		else if (Cle == TEXT("CoupsFumee"))         R.CoupsFumee = FMath::Max(0.f, N);
		else if (Cle == TEXT("CoupsFeu"))           R.CoupsFeu = FMath::Max(0.f, N);
		else if (Cle == TEXT("CoupsExplosion"))     R.CoupsExplosion = FMath::Max(1.f, N);
		else if (Cle == TEXT("BrulureParSeconde"))  R.BrulureParSeconde = FMath::Max(0.f, N);
		else if (Cle == TEXT("DegatsReference"))    R.DegatsReference = FMath::Max(1.f, N);
		else if (Cle == TEXT("RayonExplosion"))     R.RayonExplosion = FMath::Clamp(N, 0.f, 50.f) * 100.f;
		else if (Cle == TEXT("DureeEpave"))         R.DureeEpave = FMath::Clamp(N, 3.f, 600.f);
		else if (Cle == TEXT("ClassesVehicules"))   R.ClassesVehicules = ReactionsListe(Valeur, TEXT(","));
		else if (Cle == TEXT("ClassesExclues"))     R.ClassesExclues = ReactionsListe(Valeur, TEXT(","));
		else if (Cle == TEXT("EffetFumee"))         R.EffetFumee = Valeur;
		else if (Cle == TEXT("EffetFeu"))           R.EffetFeu = Valeur;
		else if (Cle == TEXT("EffetExplosion"))     R.EffetExplosion = Valeur;
		else if (Cle == TEXT("EffetEtincelles"))    R.EffetEtincelles = Valeur;
		else if (Cle == TEXT("SonImpact"))          R.SonImpact = Valeur;
		else if (Cle == TEXT("SonFeu"))             R.SonFeu = Valeur;
		else if (Cle == TEXT("SonExplosion"))       R.SonExplosion = Valeur;
		else if (Cle == TEXT("VolumeSons"))         R.VolumeSons = FMath::Clamp(N, 0.f, 4.f);
		else if (Cle == TEXT("DistanceSons"))       R.DistanceSons = FMath::Clamp(N, 5.f, 500.f);
		else if (Cle == TEXT("PorteeTir"))          R.PorteeTir = FMath::Clamp(N, 5.f, 1000.f);
	}
	if (R.CoupsFeu > R.CoupsExplosion)
	{
		R.CoupsFeu = R.CoupsExplosion;
	}
	Reglages = R;
}

void AReactionsChelles::ChargerRessources()
{
	PSFumee = ReactionsCharger<UParticleSystem>(Reglages.EffetFumee);
	PSFeu = ReactionsCharger<UParticleSystem>(Reglages.EffetFeu);
	PSExplosion = ReactionsCharger<UParticleSystem>(Reglages.EffetExplosion);
	PSEtincelles = ReactionsCharger<UParticleSystem>(Reglages.EffetEtincelles);
	SImpact = ReactionsCharger<USoundBase>(Reglages.SonImpact);
	SFeu = ReactionsCharger<USoundBase>(Reglages.SonFeu);
	SExplosion = ReactionsCharger<USoundBase>(Reglages.SonExplosion);
	SDouleur = ReactionsCharger<USoundBase>(Reglages.SonDouleur);
	SColere = ReactionsCharger<USoundBase>(Reglages.SonColere);

	if (!Attenuation)
	{
		Attenuation = NewObject<USoundAttenuation>(this);
	}
	Attenuation->Attenuation.bAttenuate = true;
	Attenuation->Attenuation.bSpatialize = true;
	Attenuation->Attenuation.AttenuationShape = EAttenuationShape::Sphere;
	Attenuation->Attenuation.AttenuationShapeExtents = FVector(300.f);
	Attenuation->Attenuation.FalloffDistance = Reglages.DistanceSons * 100.f;

	UE_LOG(LogTemp, Log, TEXT("[Reactions] Effets : fumee %s, feu %s, explosion %s, etincelles %s | Sons : feu %s, explosion %s"),
		PSFumee ? TEXT("OK") : TEXT("absent"), PSFeu ? TEXT("OK") : TEXT("absent"), PSExplosion ? TEXT("OK") : TEXT("absent"),
		PSEtincelles ? TEXT("OK") : TEXT("absent"), SFeu ? TEXT("OK") : TEXT("absent"), SExplosion ? TEXT("OK") : TEXT("absent"));
}
