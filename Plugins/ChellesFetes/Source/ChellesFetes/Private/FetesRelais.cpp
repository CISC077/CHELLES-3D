// CHELLES 3D - Fetes : relais par joueur pour les bonus de vie de Noel (05/12/2026).
#include "FetesRelais.h"

#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "UObject/UnrealType.h"

float AFetesRelais::VieBuche = 40.f;
float AFetesRelais::VieChocolat = 25.f;

namespace
{
	// Memes noms de variables que ChellesHud / ChellesAccessoires
	FNumericProperty* ProprieteVie(UObject* Objet, std::initializer_list<const TCHAR*> Noms)
	{
		if (!Objet)
		{
			return nullptr;
		}
		for (const TCHAR* Nom : Noms)
		{
			if (FNumericProperty* P = FindFProperty<FNumericProperty>(Objet->GetClass(), FName(Nom)))
			{
				return P;
			}
		}
		return nullptr;
	}

	double LireNombre(UObject* Objet, FNumericProperty* P)
	{
		void* Adresse = P->ContainerPtrToValuePtr<void>(Objet);
		return P->IsFloatingPoint() ? P->GetFloatingPointPropertyValue(Adresse) : double(P->GetSignedIntPropertyValue(Adresse));
	}

	void EcrireNombre(UObject* Objet, FNumericProperty* P, double Valeur)
	{
		void* Adresse = P->ContainerPtrToValuePtr<void>(Objet);
		if (P->IsFloatingPoint())
		{
			P->SetFloatingPointPropertyValue(Adresse, Valeur);
		}
		else
		{
			P->SetIntPropertyValue(Adresse, int64(FMath::RoundToInt(float(Valeur))));
		}
	}

	/** Trouve l'objet qui porte la vie (le personnage ou un de ses composants). */
	UObject* PorteurDeVie(APawn* Pion, FNumericProperty*& Vie, FNumericProperty*& VieMax)
	{
		Vie = nullptr;
		VieMax = nullptr;
		if (!Pion)
		{
			return nullptr;
		}
		TArray<UObject*> Porteurs;
		Porteurs.Add(Pion);
		TInlineComponentArray<UActorComponent*> Composants(Pion);
		for (UActorComponent* C : Composants)
		{
			Porteurs.Add(C);
		}
		for (UObject* Porteur : Porteurs)
		{
			Vie = ProprieteVie(Porteur, { TEXT("HealthCurrent"), TEXT("Health"), TEXT("CurrentHealth"), TEXT("Vie") });
			if (Vie)
			{
				VieMax = ProprieteVie(Porteur, { TEXT("HealthMax"), TEXT("MaxHealth"), TEXT("VieMax") });
				return Porteur;
			}
		}
		return nullptr;
	}

	void LireReglagesServeur()
	{
		TArray<FString> Lignes;
		const FString Chemin = FPaths::Combine(FPaths::ProjectPluginsDir(), TEXT("ChellesFetes"), TEXT("Fetes.txt"));
		if (!FFileHelper::LoadFileToStringArray(Lignes, *Chemin))
		{
			return; // jeu complet / serveur : valeurs par defaut
		}
		for (FString Ligne : Lignes)
		{
			Ligne.TrimStartAndEndInline();
			FString Cle, V;
			if (Ligne.StartsWith(TEXT("#")) || !Ligne.Split(TEXT("="), &Cle, &V))
			{
				continue;
			}
			Cle.TrimStartAndEndInline();
			V.TrimStartAndEndInline();
			if (Cle == TEXT("VieBuche")) { AFetesRelais::VieBuche = FMath::Clamp(FCString::Atof(*V), 1.f, 1000.f); }
			else if (Cle == TEXT("VieChocolat")) { AFetesRelais::VieChocolat = FMath::Clamp(FCString::Atof(*V), 1.f, 1000.f); }
		}
	}
}

// ---------------------------------------------------------------- Relais

AFetesRelais::AFetesRelais()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;
	bOnlyRelevantToOwner = true;
	bAlwaysRelevant = false;
	SetReplicatingMovement(false);
	SetHidden(true);
	SetCanBeDamaged(false);
	NetUpdateFrequency = 1.f;
}

bool AFetesRelais::ServeurBonus_Validate(EBonusFete Type)
{
	return Type == EBonusFete::Buche || Type == EBonusFete::Chocolat;
}

void AFetesRelais::ServeurBonus_Implementation(EBonusFete Type)
{
	UWorld* Monde = GetWorld();
	if (!Monde)
	{
		return;
	}
	// anti-triche simple : pas plus d'un bonus toutes les 2 secondes
	const float Maintenant = Monde->GetTimeSeconds();
	if (Maintenant < ProchainBonusServeur)
	{
		ClientBonus(Type, 0.f);
		return;
	}
	ProchainBonusServeur = Maintenant + 2.f;
	APlayerController* PC = Cast<APlayerController>(GetOwner());
	const float Rendu = Soigner(PC ? PC->GetPawn() : nullptr, Type == EBonusFete::Buche ? VieBuche : VieChocolat);
	ClientBonus(Type, Rendu);
}

void AFetesRelais::ClientBonus_Implementation(EBonusFete Type, float VieRendue)
{
	DernierType = Type;
	DerniereVieRendue = VieRendue;
}

float AFetesRelais::Soigner(APawn* Pion, float Quantite)
{
	FNumericProperty* Vie = nullptr;
	FNumericProperty* VieMax = nullptr;
	UObject* Porteur = PorteurDeVie(Pion, Vie, VieMax);
	if (!Porteur || !Vie)
	{
		UE_LOG(LogTemp, Warning, TEXT("[Fetes] %s : pas de variable de vie trouvee (Health, HealthCurrent...)"), *GetNameSafe(Pion));
		return 0.f;
	}
	const double Actuelle = LireNombre(Porteur, Vie);
	const double Max = VieMax ? LireNombre(Porteur, VieMax) : 100.0;
	if (Actuelle <= 0.0 || Actuelle >= Max)
	{
		return 0.f; // a terre, ou vie deja pleine
	}
	const double Nouvelle = FMath::Min(Max, Actuelle + double(Quantite));
	EcrireNombre(Porteur, Vie, Nouvelle);
	UE_LOG(LogTemp, Log, TEXT("[Fetes] %s : vie %.0f -> %.0f"), *GetNameSafe(Pion), Actuelle, Nouvelle);
	return float(Nouvelle - Actuelle);
}

bool AFetesRelais::LireVie(APawn* Pion, float& OutVie, float& OutVieMax)
{
	FNumericProperty* Vie = nullptr;
	FNumericProperty* VieMax = nullptr;
	UObject* Porteur = PorteurDeVie(Pion, Vie, VieMax);
	if (!Porteur || !Vie)
	{
		return false;
	}
	OutVie = float(LireNombre(Porteur, Vie));
	OutVieMax = VieMax ? float(LireNombre(Porteur, VieMax)) : 100.f;
	return true;
}

// ---------------------------------------------------------------- Serveur

AFetesServeur::AFetesServeur()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 1.f;
	bReplicates = false;
	SetHidden(true);
}

void AFetesServeur::BeginPlay()
{
	Super::BeginPlay();
	LireReglagesServeur();
}

void AFetesServeur::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	UWorld* Monde = GetWorld();
	if (!Monde)
	{
		return;
	}
	for (FConstPlayerControllerIterator It = Monde->GetPlayerControllerIterator(); It; ++It)
	{
		APlayerController* PC = It->Get();
		if (!PC)
		{
			continue;
		}
		TWeakObjectPtr<AFetesRelais>* Deja = Relais.Find(PC);
		if (Deja && Deja->IsValid())
		{
			continue;
		}
		FActorSpawnParameters Params;
		Params.Owner = PC;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		if (AFetesRelais* Nouveau = Monde->SpawnActor<AFetesRelais>(AFetesRelais::StaticClass(), FTransform::Identity, Params))
		{
			Relais.Add(PC, Nouveau);
		}
	}
	// les joueurs partis : on oublie leur relais (le monde le detruit avec le PlayerController)
	for (auto It = Relais.CreateIterator(); It; ++It)
	{
		if (!It.Key().IsValid())
		{
			if (It.Value().IsValid())
			{
				It.Value()->Destroy();
			}
			It.RemoveCurrent();
		}
	}
}
