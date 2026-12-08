// CHELLES 3D - Vitres cassables : lecture de Vitres.txt et chargement des sons / materiaux
#include "VitresChelles.h"

#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Particles/ParticleSystem.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundBase.h"

namespace
{
	bool VitresLireOui(const FString& Valeur)
	{
		return Valeur.Equals(TEXT("Oui"), ESearchCase::IgnoreCase) || Valeur.Equals(TEXT("1"))
			|| Valeur.Equals(TEXT("True"), ESearchCase::IgnoreCase) || Valeur.Equals(TEXT("Vrai"), ESearchCase::IgnoreCase);
	}

	TArray<FString> VitresListe(const FString& Valeur, const TCHAR* Separateur)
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

	/** "SoundWave'/Game/...'" (Copy Reference) ou /Game/... -> objet charge (nullptr si absent ou "Aucun") */
	template <typename T>
	T* VitresUn(FString Chemin)
	{
		Chemin.TrimStartAndEndInline();
		if (Chemin.IsEmpty() || Chemin.Equals(TEXT("Aucun"), ESearchCase::IgnoreCase) || Chemin.Equals(TEXT("Rien"), ESearchCase::IgnoreCase))
		{
			return nullptr;
		}
		int32 Guillemet = INDEX_NONE;
		if (Chemin.FindChar(TEXT('\''), Guillemet))
		{
			Chemin = Chemin.Mid(Guillemet + 1).LeftChop(Chemin.EndsWith(TEXT("'")) ? 1 : 0);
		}
		if (!Chemin.Contains(TEXT(".")))
		{
			Chemin += TEXT(".") + FPaths::GetBaseFilename(Chemin);
		}
		return LoadObject<T>(nullptr, *Chemin, nullptr, LOAD_NoWarn | LOAD_Quiet);
	}

	/** Le premier chemin valable parmi "chemin1 ; chemin2 ; ..." */
	template <typename T>
	T* VitresPremier(const FString& Chemins)
	{
		for (const FString& C : VitresListe(Chemins, TEXT(";")))
		{
			if (C.Equals(TEXT("Aucun"), ESearchCase::IgnoreCase))
			{
				return nullptr;
			}
			if (T* Objet = VitresUn<T>(C))
			{
				return Objet;
			}
		}
		return nullptr;
	}
}

FString AVitresChelles::CheminReglages() const
{
	return FPaths::Combine(FPaths::ProjectPluginsDir(), TEXT("ChellesVitres"), TEXT("Vitres.txt"));
}

void AVitresChelles::ChargerReglages()
{
	FReglagesVitres R; // valeurs par defaut
	R.MotsVitre = { TEXT("Glass"), TEXT("Verre"), TEXT("Vitre"), TEXT("Vitrage"), TEXT("Windshield"), TEXT("Windscreen"), TEXT("ParBrise"), TEXT("Pare_Brise") };
	R.MotsExclus = { TEXT("Frame"), TEXT("Cadre"), TEXT("Chassis"), TEXT("Water"), TEXT("Ocean"), TEXT("Vague"), TEXT("Fog"),
		TEXT("Brouillard"), TEXT("Snow"), TEXT("Neige"), TEXT("Cloud"), TEXT("Nuage"), TEXT("Fire"), TEXT("Flame"), TEXT("Flamme"),
		TEXT("Smoke"), TEXT("Fumee"), TEXT("Holo"), TEXT("Shield"), TEXT("Bouclier"), TEXT("Ghost"), TEXT("Fantome"), TEXT("Particle"),
		TEXT("Decal"), TEXT("Light"), TEXT("Lumiere"), TEXT("Glow"), TEXT("Neon"), TEXT("Laser"), TEXT("Beam"), TEXT("Energy"),
		TEXT("Magic"), TEXT("Portal"), TEXT("Cheveu"), TEXT("Pluie"), TEXT("Flaque"), TEXT("Puddle"), TEXT("Bubble"), TEXT("Bulle"),
		TEXT("Facade"), TEXT("Photo"), TEXT("Sprite"), TEXT("Paper"), TEXT("Logo"), TEXT("Affiche"), TEXT("Plasma"), TEXT("Electric"),
		TEXT("Lightning"), TEXT("Foudre"), TEXT("GodRay"), TEXT("RoadLine"), TEXT("Marking"), TEXT("Marquage"), TEXT("Shadow"),
		TEXT("Ombre"), TEXT("Grass"), TEXT("Herbe"), TEXT("Leaf"), TEXT("Leaves"), TEXT("Feuille"), TEXT("Foliage"), TEXT("Flower"),
		TEXT("Fleur"), TEXT("Mist"), TEXT("Dust"), TEXT("Poussiere"), TEXT("Trail"), TEXT("Moon"), TEXT("Lune") };
	R.ClassesVehicules = { TEXT("WheeledVehicle"), TEXT("VehiculeCirculation"), TEXT("VoitureTouchee"), TEXT("Vehicle"), TEXT("Voiture"),
		TEXT("_Car"), TEXT("Car_"), TEXT("Bus"), TEXT("Police"), TEXT("Quad"), TEXT("Navette"), TEXT("Bugatti") };
	R.ClassesExclues = { TEXT("Horse"), TEXT("Cheval"), TEXT("Motoneige"), TEXT("Snowmobile"), TEXT("Jetski"), TEXT("Trottinette") };
	R.ProjectilesExplosifs = { TEXT("Rocket"), TEXT("Roquette"), TEXT("Grenade"), TEXT("Bazooka"), TEXT("Missile"), TEXT("Explos") };
	R.SonsBrise = TEXT("/Game/Chelles/Vitres/S_Vitre_Brisee_1 ; /Game/Chelles/Vitres/S_Vitre_Brisee_2 ; /Game/Chelles/Vitres/S_Vitre_Brisee_3");
	R.SonFissure = TEXT("/Game/Chelles/Vitres/S_Vitre_Fissure");
	R.MateriauBrise = TEXT("/Game/Chelles/Vitres/M_Vitre_Cassee");
	R.MateriauFissure = TEXT("/Game/Chelles/Vitres/M_Vitre_Fissure");
	R.EffetBrise = TEXT("Aucun");

	TArray<FString> Lignes;
	if (!FFileHelper::LoadFileToStringArray(Lignes, *CheminReglages()))
	{
		UE_LOG(LogTemp, Warning, TEXT("[Vitres] %s introuvable : reglages par defaut."), *CheminReglages());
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

		if (Cle == TEXT("Actif"))                       R.bActif = VitresLireOui(Valeur);
		else if (Cle == TEXT("MotsVitre"))              R.MotsVitre = VitresListe(Valeur, TEXT(","));
		else if (Cle == TEXT("MotsExclus"))             R.MotsExclus = VitresListe(Valeur, TEXT(","));
		else if (Cle == TEXT("VerreTransparent"))       R.bTranslucides = VitresLireOui(Valeur);
		else if (Cle == TEXT("TailleVitreMax"))         R.TailleVitreMax = FMath::Clamp(N, 0.5f, 30.f);
		else if (Cle == TEXT("CoupsGrandeVitre"))       R.CoupsGrandeVitre = FMath::Clamp((int32)N, 1, 50);
		else if (Cle == TEXT("Vehicules"))              R.bVehicules = VitresLireOui(Valeur);
		else if (Cle == TEXT("CoupsVehicule"))          R.CoupsVehicule = FMath::Clamp((int32)N, 1, 50);
		else if (Cle == TEXT("ClassesVehicules"))       R.ClassesVehicules = VitresListe(Valeur, TEXT(","));
		else if (Cle == TEXT("ClassesExclues"))         R.ClassesExclues = VitresListe(Valeur, TEXT(","));
		else if (Cle == TEXT("Eclats"))                 R.bEclats = VitresLireOui(Valeur);
		else if (Cle == TEXT("NombreEclats"))           R.NombreEclats = FMath::Clamp((int32)N, 0, 60);
		else if (Cle == TEXT("DureeEclats"))            R.DureeEclats = FMath::Clamp(N, 0.5f, 60.f);
		else if (Cle == TEXT("MaxEclats"))              R.MaxEclats = FMath::Clamp((int32)N, 0, 600);
		else if (Cle == TEXT("Fissures"))               R.bFissures = VitresLireOui(Valeur);
		else if (Cle == TEXT("TailleFissure"))          R.TailleFissure = FMath::Clamp(N, 5.f, 300.f);
		else if (Cle == TEXT("MaxFissures"))            R.MaxFissures = FMath::Clamp((int32)N, 0, 1000);
		else if (Cle == TEXT("ReparationMinutes"))      R.ReparationMinutes = FMath::Clamp(N, 0.f, 600.f);
		else if (Cle == TEXT("DistanceReparation"))     R.DistanceReparation = FMath::Clamp(N, 0.f, 1000.f);
		else if (Cle == TEXT("RayonExplosion"))         R.RayonExplosion = FMath::Clamp(N, 0.f, 50.f);
		else if (Cle == TEXT("ProjectilesExplosifs"))   R.ProjectilesExplosifs = VitresListe(Valeur, TEXT(","));
		else if (Cle == TEXT("PorteeTir"))              R.PorteeTir = FMath::Clamp(N, 5.f, 1000.f);
		else if (Cle == TEXT("SonsBrise"))              R.SonsBrise = Valeur;
		else if (Cle == TEXT("SonFissure"))             R.SonFissure = Valeur;
		else if (Cle == TEXT("VolumeSons"))             R.VolumeSons = FMath::Clamp(N, 0.f, 4.f);
		else if (Cle == TEXT("DistanceSons"))           R.DistanceSons = FMath::Clamp(N, 5.f, 500.f);
		else if (Cle == TEXT("MateriauCasse"))          R.MateriauBrise = Valeur;
		else if (Cle == TEXT("MateriauFissure"))        R.MateriauFissure = Valeur;
		else if (Cle == TEXT("EffetCasse"))             R.EffetBrise = Valeur;
	}
	Reglages = R;
}

void AVitresChelles::ChargerRessources()
{
	MatBrise = VitresPremier<UMaterialInterface>(Reglages.MateriauBrise);
	MatFissure = VitresPremier<UMaterialInterface>(Reglages.MateriauFissure);
	PSBrise = VitresPremier<UParticleSystem>(Reglages.EffetBrise);
	SFissure = VitresPremier<USoundBase>(Reglages.SonFissure);
	SBrise.Reset();
	for (const FString& C : VitresListe(Reglages.SonsBrise, TEXT(";")))
	{
		if (USoundBase* S = VitresUn<USoundBase>(C))
		{
			SBrise.Add(S);
		}
	}
	MeshCube = VitresPremier<UStaticMesh>(TEXT("/Game/Chelles/Vitres/SM_Vitre_Eclat ; /Engine/BasicShapes/Cube"));
	MeshPlan = VitresPremier<UStaticMesh>(TEXT("/Game/Chelles/Vitres/SM_Vitre_Plan ; /Engine/BasicShapes/Plane"));

	if (!Attenuation)
	{
		Attenuation = NewObject<USoundAttenuation>(this);
	}
	Attenuation->Attenuation.bAttenuate = true;
	Attenuation->Attenuation.bSpatialize = true;
	Attenuation->Attenuation.AttenuationShape = EAttenuationShape::Sphere;
	Attenuation->Attenuation.AttenuationShapeExtents = FVector(200.f);
	Attenuation->Attenuation.FalloffDistance = Reglages.DistanceSons * 100.f;

	UE_LOG(LogTemp, Log, TEXT("[Vitres] Ressources : vitre cassee %s, fissure %s, %d son(s) de casse, eclats %s, plan %s"),
		MatBrise ? TEXT("OK") : TEXT("absent"), MatFissure ? TEXT("OK") : TEXT("absent"), SBrise.Num(),
		MeshCube ? TEXT("OK") : TEXT("absent"), MeshPlan ? TEXT("OK") : TEXT("absent"));
}
