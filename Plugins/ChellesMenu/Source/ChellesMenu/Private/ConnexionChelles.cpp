// CHELLES 3D - VERSION 6 (03/12/2026) : connexion entre joueurs (voir ConnexionChelles.h).
#include "ConnexionChelles.h"

#include "Common/UdpSocketBuilder.h"
#include "Dom/JsonObject.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/NetConnection.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/GameSession.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "GameFramework/SpectatorPawn.h"
#include "InputCoreTypes.h"
#include "GenericPlatform/GenericPlatformHttp.h"
#include "HAL/PlatformProcess.h"
#include "HttpModule.h"
#include "Interfaces/IHttpResponse.h"
#include "IPAddress.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Guid.h"
#include "Misc/SecureHash.h"
#include "Net/UnrealNetwork.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"
#include "Policies/CondensedJsonPrintPolicy.h"
#include "SocketSubsystem.h"
#include "Sockets.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"

DEFINE_LOG_CATEGORY_STATIC(LogChellesConnexion, Log, All);

namespace
{
	// Empreinte du mot de passe du createur du jeu (le mot de passe lui-meme n'est ecrit nulle part).
	const TCHAR* const EmpreinteCreateur = TEXT("1D37669823DA696A528E91A53F9925ABFD11D0CF");
	const TCHAR* const Sel = TEXT("CHELLES3D|v6|");
	const TCHAR* const SectionConnexion = TEXT("ChellesConnexion");

	bool GHoteInternet = false;
	bool GHotePrive = false;
	bool GHoteAccord = true;
	bool GOfficiel = false;
	FString GHoteEmpreinte;
	FString GClientEmpreinte;
	FString GMessage;

	FString Utf8Hex(const uint8* Octets, int32 Nombre)
	{
		return BytesToHex(Octets, Nombre);
	}

	const FLinearColor CouleurCyan(0.0f, 0.95f, 1.0f);
	const FLinearColor CouleurRose(1.0f, 0.15f, 0.6f);

	TSharedRef<SWidget> CadreTexte(TAttribute<FText> Texte, const FLinearColor& Couleur, EVerticalAlignment Vertical)
	{
		// 06/12 : le cadre couvre tout l'ecran et reste pendant toute la partie (bandeau de l'hote) :
		// il ne doit jamais attraper la souris (sinon les cartes d'avantage, le menu I... ne recoivent plus les clics).
		return SNew(SBox)
			.Visibility(EVisibility::SelfHitTestInvisible)
			.HAlign(HAlign_Center)
			.VAlign(Vertical)
			.Padding(FMargin(0.f, 90.f))
			[
				SNew(SBorder)
				.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
				.BorderBackgroundColor(FLinearColor(0.f, 0.f, 0.03f, 0.82f))
				.Padding(FMargin(26.f, 14.f))
				.Visibility_Lambda([Texte]() { return Texte.Get().IsEmpty() ? EVisibility::Collapsed : EVisibility::HitTestInvisible; })
				[
					SNew(STextBlock)
					.Text(Texte)
					.Font(FCoreStyle::GetDefaultFontStyle(TEXT("Bold"), 20))
					.ColorAndOpacity(Couleur)
					.Justification(ETextJustify::Center)
					.AutoWrapText(true)
				]
			];
	}
}

// ================================================================ ChellesConnexion

FString ChellesConnexion::Empreinte(const FString& MotDePasse)
{
	const FString Propre = MotDePasse.TrimStartAndEnd();
	if (Propre.IsEmpty())
	{
		return FString();
	}
	const FString Source = FString(Sel) + Propre;
	FTCHARToUTF8 Utf8(*Source);
	uint8 H[FSHA1::DigestSize];
	uint8 Suivant[FSHA1::DigestSize];
	FSHA1::HashBuffer(Utf8.Get(), Utf8.Length(), H);
	for (int32 i = 0; i < 20000; ++i)
	{
		FSHA1::HashBuffer(H, FSHA1::DigestSize, Suivant);
		FMemory::Memcpy(H, Suivant, FSHA1::DigestSize);
	}
	return Utf8Hex(H, FSHA1::DigestSize);
}

FString ChellesConnexion::Preuve(const FString& EmpreinteHex, const FString& Defi)
{
	const FString Cle = EmpreinteHex.IsEmpty() ? FString(TEXT("SANS-MOT-DE-PASSE")) : EmpreinteHex;
	FTCHARToUTF8 CleUtf8(*Cle);
	FTCHARToUTF8 DefiUtf8(*Defi);
	uint8 H[FSHA1::DigestSize];
	FSHA1::HMACBuffer(CleUtf8.Get(), CleUtf8.Length(), DefiUtf8.Get(), DefiUtf8.Length(), H);
	return Utf8Hex(H, FSHA1::DigestSize);
}

void ChellesConnexion::ReglerHote(bool bInternet, bool bPrive, const FString& MotDePasse, bool bAccord)
{
	GHoteInternet = bInternet && InternetAutorise();
	GHoteEmpreinte = bPrive ? Empreinte(MotDePasse) : FString();
	GHotePrive = bPrive && !GHoteEmpreinte.IsEmpty();
	GHoteAccord = bAccord;
	UE_LOG(LogChellesConnexion, Display, TEXT("[Connexion] heberger : %s, %s, accord de l'hote %s"),
		GHoteInternet ? TEXT("INTERNET") : TEXT("LAN"), GHotePrive ? TEXT("privee") : TEXT("publique"), GHoteAccord ? TEXT("oui") : TEXT("non"));
}

// 08/12/2026 V8.1 : le serveur dedie du VPS s'annonce comme SERVEUR OFFICIEL, public, sans accord,
// meme si le jeu a ete fabrique avec [ChellesDemo] Active=True.
void ChellesConnexion::ReglerOfficiel()
{
	GOfficiel = true;
	GHoteInternet = true;
	GHotePrive = false;
	GHoteEmpreinte.Reset();
	GHoteAccord = false;
	UE_LOG(LogChellesConnexion, Display, TEXT("[Connexion] SERVEUR OFFICIEL : Internet, public, %d joueurs + %d spectateurs"),
		ChellesConnexion::JoueursMax, ChellesConnexion::SpectateursMax);
}

bool ChellesConnexion::EstOfficiel() { return GOfficiel; }

bool ChellesConnexion::HoteInternet() { return GHoteInternet; }
bool ChellesConnexion::HotePrive() { return GHotePrive; }
bool ChellesConnexion::HoteAccord() { return GHoteAccord; }
const FString& ChellesConnexion::HoteEmpreinte() { return GHoteEmpreinte; }

void ChellesConnexion::ReglerMotDePasseClient(const FString& MotDePasse)
{
	GClientEmpreinte = Empreinte(MotDePasse);
}

const FString& ChellesConnexion::ClientEmpreinte() { return GClientEmpreinte; }

FString ChellesConnexion::PrendreMessage()
{
	FString Copie = GMessage;
	GMessage.Reset();
	return Copie;
}

void ChellesConnexion::DeposerMessage(const FString& Texte)
{
	GMessage = Texte;
}

FString ChellesConnexion::ServeurListe()
{
	FString Adresse;
	if (GConfig)
	{
		GConfig->GetString(SectionConnexion, TEXT("ServeurListe"), Adresse, GGameIni);
	}
	Adresse.TrimStartAndEndInline();
	if (Adresse.IsEmpty())
	{
		Adresse = TEXT("http://51.178.54.208/parties");
	}
	Adresse.RemoveFromEnd(TEXT("/"));
	return Adresse;
}

FString ChellesConnexion::VersionJeu()
{
	FString Version;
	if (GConfig)
	{
		GConfig->GetString(TEXT("/Script/EngineSettings.GeneralProjectSettings"), TEXT("ProjectVersion"), Version, GGameIni);
	}
	return Version.IsEmpty() ? FString(TEXT("?")) : Version;
}

bool ChellesConnexion::InternetAutorise()
{
	bool bDemo = false;
	if (GConfig)
	{
		GConfig->GetBool(TEXT("ChellesDemo"), TEXT("Active"), bDemo, GGameIni);
	}
	return !bDemo;
}

FString ChellesConnexion::MonNom()
{
	FString Nom;
	if (GConfig)
	{
		GConfig->GetString(TEXT("ChellesConnexion"), TEXT("Pseudo"), Nom, GGameUserSettingsIni);
		if (Nom.TrimStartAndEnd().IsEmpty())
		{
			GConfig->GetString(TEXT("ChellesPerso"), TEXT("Nom"), Nom, GGameUserSettingsIni);
		}
	}
	Nom.TrimStartAndEndInline();
	if (Nom.IsEmpty())
	{
		Nom = FPlatformProcess::ComputerName();
	}
	return Nom.Left(24);
}

void ChellesConnexion::ChercherSurInternet(TFunction<void(bool, const TArray<FPartieInternet>&)> Fin)
{
	TSharedRef<IHttpRequest, ESPMode::ThreadSafe> Requete = FHttpModule::Get().CreateRequest();
	Requete->SetURL(ServeurListe() + TEXT("/liste?version=") + FGenericPlatformHttp::UrlEncode(VersionJeu()));
	Requete->SetVerb(TEXT("GET"));
	Requete->SetTimeout(8.f);
	Requete->OnProcessRequestComplete().BindLambda([Fin](FHttpRequestPtr, FHttpResponsePtr Reponse, bool bOk)
	{
		TArray<FPartieInternet> Parties;
		if (!bOk || !Reponse.IsValid() || Reponse->GetResponseCode() != 200)
		{
			Fin(false, Parties);
			return;
		}
		TSharedPtr<FJsonObject> Racine;
		TSharedRef<TJsonReader<>> Lecteur = TJsonReaderFactory<>::Create(Reponse->GetContentAsString());
		if (!FJsonSerializer::Deserialize(Lecteur, Racine) || !Racine.IsValid())
		{
			Fin(false, Parties);
			return;
		}
		const TArray<TSharedPtr<FJsonValue>>* Liste = nullptr;
		if (Racine->TryGetArrayField(TEXT("parties"), Liste))
		{
			for (const TSharedPtr<FJsonValue>& Valeur : *Liste)
			{
				const TSharedPtr<FJsonObject> O = Valeur.IsValid() ? Valeur->AsObject() : nullptr;
				if (!O.IsValid())
				{
					continue;
				}
				FPartieInternet P;
				P.Nom = O->GetStringField(TEXT("nom"));
				const FString Ip = O->GetStringField(TEXT("ip"));
				const int32 PortPartie = static_cast<int32>(O->GetNumberField(TEXT("port")));
				if (Ip.IsEmpty() || PortPartie <= 0)
				{
					continue;
				}
				P.Adresse = FString::Printf(TEXT("%s:%d"), *Ip, PortPartie);
				P.Joueurs = static_cast<int32>(O->GetNumberField(TEXT("joueurs")));
				P.Places = static_cast<int32>(O->GetNumberField(TEXT("max")));
				P.bPrive = O->GetBoolField(TEXT("prive"));
				P.bAccord = O->GetBoolField(TEXT("accord"));
				P.bPvp = O->GetBoolField(TEXT("pvp"));
				// 08/12/2026 V8.1 (absents sur un vieux VPS : valeurs par defaut)
				bool bOfficiel = false;
				O->TryGetBoolField(TEXT("officiel"), bOfficiel);
				P.bOfficiel = bOfficiel;
				int32 NbSpectateurs = 0;
				O->TryGetNumberField(TEXT("spectateurs"), NbSpectateurs);
				P.Spectateurs = NbSpectateurs;
				Parties.Add(P);
			}
		}
		Fin(true, Parties);
	});
	Requete->ProcessRequest();
}

// ================================================================ AGardienChelles

AGardienChelles::AGardienChelles()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bTickEvenWhenPaused = true;
	PrimaryActorTick.TickInterval = 0.25f;
	bReplicates = true;
	bOnlyRelevantToOwner = true;
	bAlwaysRelevant = false;
	SetCanBeDamaged(false);
	SetHidden(true);
}

void AGardienChelles::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AGardienChelles, Etat);
	DOREPLIFETIME(AGardienChelles, Defi);
	DOREPLIFETIME(AGardienChelles, Texte);
	DOREPLIFETIME(AGardienChelles, bSpectateur);
}

APlayerController* AGardienChelles::Joueur() const
{
	return Cast<APlayerController>(GetOwner());
}

FString AGardienChelles::NomJoueur() const
{
	if (!NomAffiche.IsEmpty())
	{
		return NomAffiche;
	}
	const APlayerController* PC = Joueur();
	const APlayerState* PS = PC ? PC->PlayerState : nullptr;
	const FString Nom = PS ? PS->GetPlayerName() : FString();
	return Nom.IsEmpty() ? FString(TEXT("Un joueur")) : Nom;
}

void AGardienChelles::Demarrer(APlayerController* PC)
{
	SetOwner(PC);
	Debut = FPlatformTime::Seconds();
	Defi = FGuid::NewGuid().ToString(EGuidFormats::Digits);
	Etat = 0;
	// 08/12/2026 V8.1 : venu avec ?SpectatorOnly=1 (bouton REGARDER) -> le moteur l'a deja mis spectateur
	bSpectateur = PC && PC->PlayerState && PC->PlayerState->IsOnlyASpectator();
	Texte = TEXT("Connexion à la partie...");
	Cacher(true);
	ForceNetUpdate();
}

bool AGardienChelles::ServeurReponse_Validate(const FString& PreuveClient, const FString& Nom)
{
	return PreuveClient.Len() <= 64 && Nom.Len() <= 64;
}

void AGardienChelles::ServeurReponse_Implementation(const FString& PreuveClient, const FString& Nom)
{
	if (bRepondu || Etat != 0)
	{
		return;
	}
	bRepondu = true;
	NomAffiche = Nom.TrimStartAndEnd().Left(24);
	AHoteChelles* Hote = AHoteChelles::Trouver(GetWorld());
	if (!Hote)
	{
		Accepter(FString());
		return;
	}
	bool bMaitre = false;
	const bool bBonMotDePasse = Hote->VerifierPreuve(Defi, PreuveClient, bMaitre);
	if (bMaitre && !bSpectateur)
	{
		bCreateur = true;
		Accepter(TEXT("Bienvenue au créateur du jeu !"));
		Hote->Info(TEXT("Le CRÉATEUR DU JEU a rejoint ta partie."), 10.f);
		return;
	}
	// 08/12/2026 V8.1 : REGARDER sans jouer. Pas de place prise, pas d'accord ; mot de passe si la partie est privee.
	if (bSpectateur)
	{
		if (ChellesConnexion::HotePrive() && !bBonMotDePasse)
		{
			Refuser(TEXT("Serveur priv\u00E9 : mot de passe incorrect."));
			return;
		}
		if (!bMaitre && Hote->Spectateurs(this) >= ChellesConnexion::SpectateursMax)
		{
			Refuser(FString::Printf(TEXT("Trop de spectateurs : %d maximum."), ChellesConnexion::SpectateursMax));
			return;
		}
		Accepter(TEXT("MODE SPECTATEUR : souris pour regarder, Z Q S D pour te d\u00E9placer, Espace / C pour monter / descendre.\n\u00C9chap puis SERVEURS pour jouer, ou QUITTER."));
		Hote->Info(FString::Printf(TEXT("%s regarde la partie (spectateur)."), *NomJoueur()));
		return;
	}
	if (Hote->PlacesPrises(this) >= ChellesConnexion::JoueursMax)
	{
		Refuser(FString::Printf(TEXT("Partie pleine : %d joueurs maximum."), ChellesConnexion::JoueursMax));
		return;
	}
	if (ChellesConnexion::HotePrive() && !bBonMotDePasse)
	{
		Refuser(TEXT("Partie privée : mot de passe incorrect."));
		Hote->Info(FString::Printf(TEXT("%s a tapé un mauvais mot de passe."), *NomJoueur()));
		return;
	}
	if (ChellesConnexion::HoteAccord())
	{
		Etat = 1;
		DebutAttente = FPlatformTime::Seconds();
		Texte = TEXT("Demande envoyée : l'hôte doit accepter ton arrivée...");
		ForceNetUpdate();
		return;
	}
	Accepter(FString());
	Hote->Info(FString::Printf(TEXT("%s a rejoint ta partie."), *NomJoueur()));
}

void AGardienChelles::Accepter(const FString& Pourquoi)
{
	if (Etat == 2 || Etat == 3)
	{
		return;
	}
	Etat = 2;
	Texte = Pourquoi.IsEmpty() ? FString(TEXT("Bienvenue dans la partie !")) : Pourquoi;
	Cacher(false);
	ForceNetUpdate();
	UE_LOG(LogChellesConnexion, Display, TEXT("[Connexion] %s accepte%s"), *NomJoueur(), bCreateur ? TEXT(" (createur)") : TEXT(""));
}

void AGardienChelles::Refuser(const FString& Pourquoi)
{
	if (Etat == 3)
	{
		return;
	}
	Etat = 3;
	Texte = Pourquoi;
	FinRefus = FPlatformTime::Seconds() + 1.5;
	ForceNetUpdate();
	UE_LOG(LogChellesConnexion, Display, TEXT("[Connexion] %s refuse : %s"), *NomJoueur(), *Pourquoi);
}

void AGardienChelles::Cacher(bool bOui)
{
	APlayerController* PC = Joueur();
	if (!PC || bSpectateur)
	{
		return; // un spectateur n'a pas de corps et doit pouvoir regarder autour de lui
	}
	if (APawn* Corps = PC->GetPawn())
	{
		if (Corps->IsHidden() != bOui)
		{
			Corps->SetActorHiddenInGame(bOui);
		}
	}
	if (bCache != bOui)
	{
		bCache = bOui;
		PC->ClientIgnoreMoveInput(bOui);
		PC->ClientIgnoreLookInput(bOui);
	}
}

void AGardienChelles::GarderSpectateur()
{
	APlayerController* PC = Joueur();
	if (!PC || !PC->PlayerState)
	{
		return;
	}
	APawn* Corps = PC->GetPawn();
	if (Corps && !Corps->IsA<ASpectatorPawn>())
	{
		PC->UnPossess();
		Corps->Destroy();
	}
	if (!PC->PlayerState->IsOnlyASpectator() || PC->GetStateName() != NAME_Spectating)
	{
		PC->StartSpectatingOnly();
		PC->ClientGotoState(NAME_Spectating);
	}
}

void AGardienChelles::VolerSpectateur()
{
	APlayerController* PC = Joueur();
	if (!PC || !PC->IsLocalController())
	{
		return;
	}
	ASpectatorPawn* Oeil = PC->GetSpectatorPawn();
	if (!Oeil)
	{
		return;
	}
	// Le moteur bouge deja le spectateur avec W A S D, Espace et C ; on ajoute le clavier AZERTY.
	// Q descend chez le moteur : on compense pour que Q aille seulement a gauche.
	const FRotator Vue = PC->GetControlRotation();
	if (PC->IsInputKeyDown(EKeys::Z))
	{
		Oeil->AddMovementInput(FRotationMatrix(Vue).GetScaledAxis(EAxis::X), 1.f);
	}
	if (PC->IsInputKeyDown(EKeys::Q))
	{
		Oeil->AddMovementInput(FRotationMatrix(Vue).GetScaledAxis(EAxis::Y), -1.f);
		Oeil->AddMovementInput(FVector::UpVector, 1.f);
	}
}

void AGardienChelles::Tick(float Delta)
{
	Super::Tick(Delta);
	if (!HasAuthority())
	{
		if (bSpectateur && Etat == 2)
		{
			VolerSpectateur();
		}
		return;
	}
	if (bSpectateur && Etat != 3)
	{
		GarderSpectateur();
	}
	{
		const double Maintenant = FPlatformTime::Seconds();
		if (Etat == 0 || Etat == 1)
		{
			Cacher(true); // le corps peut apparaitre apres l'arrivee
		}
		if (Etat == 0 && Maintenant > Debut + 25.0)
		{
			Refuser(TEXT("Pas de réponse de ton jeu (version différente ?)."));
		}
		else if (Etat == 1 && Maintenant > DebutAttente + 60.0)
		{
			Refuser(TEXT("L'hôte n'a pas répondu à ta demande."));
		}
		else if (Etat == 3 && Maintenant > FinRefus)
		{
			FinRefus = Maintenant + 5.0;
			// Fermer la connexion previent tout de suite le joueur (sinon il attend la fin du delai reseau)
			APlayerController* PC = Joueur();
			UNetConnection* Connexion = PC ? PC->GetNetConnection() : nullptr;
			if (Connexion)
			{
				Connexion->Close();
			}
			else if (PC)
			{
				UWorld* Monde = GetWorld();
				AGameModeBase* Mode = Monde ? Monde->GetAuthGameMode() : nullptr;
				if (Mode && Mode->GameSession)
				{
					Mode->GameSession->KickPlayer(PC, FText::FromString(Texte));
				}
			}
		}
	}
}

void AGardienChelles::EndPlay(const EEndPlayReason::Type Raison)
{
	RetirerEcranClient();
	Super::EndPlay(Raison);
}

void AGardienChelles::OnRep_Defi()
{
	if (!Defi.IsEmpty())
	{
		ServeurReponse(ChellesConnexion::Preuve(ChellesConnexion::ClientEmpreinte(), Defi), ChellesConnexion::MonNom());
	}
	MontrerEcranClient();
}

void AGardienChelles::OnRep_Etat()
{
	// Spectateur : le deplacement au clavier doit etre lisse (chaque image, pas tous les 0,25 s)
	SetActorTickInterval((bSpectateur && Etat == 2) ? 0.f : 0.25f);
	MontrerEcranClient();
	UE_LOG(LogChellesConnexion, Display, TEXT("[Connexion] etat %d : %s"), Etat, *Texte);
	if (Etat == 3)
	{
		// Le message sera affiche par le menu quand le jeu reviendra a l'ecran de depart.
		ChellesConnexion::DeposerMessage(Texte);
	}
}

void AGardienChelles::MontrerEcranClient()
{
	UWorld* Monde = GetWorld();
	UGameViewportClient* Vue = Monde ? Monde->GetGameViewport() : nullptr;
	if (Ecran.IsValid() || !Vue || HasAuthority())
	{
		return;
	}
	TWeakObjectPtr<AGardienChelles> Moi(this);
	const double Creation = FPlatformTime::Seconds();
	Ecran = CadreTexte(TAttribute<FText>::Create([Moi, Creation]()
	{
		if (!Moi.IsValid())
		{
			return FText::GetEmpty();
		}
		// Le message "Bienvenue" reste 6 secondes, les autres tant qu'ils sont valables
		if (Moi->Etat == 2 && FPlatformTime::Seconds() > Creation + 6.0 && FPlatformTime::Seconds() > Moi->DebutAttente + 6.0)
		{
			return FText::GetEmpty();
		}
		return FText::FromString(Moi->Texte);
	}), CouleurCyan, VAlign_Top);
	Vue->AddViewportWidgetContent(Ecran.ToSharedRef(), 1500);
	if (Etat == 2)
	{
		DebutAttente = FPlatformTime::Seconds();
	}
}

void AGardienChelles::RetirerEcranClient()
{
	if (!Ecran.IsValid())
	{
		return;
	}
	UWorld* Monde = GetWorld();
	if (UGameViewportClient* Vue = Monde ? Monde->GetGameViewport() : nullptr)
	{
		Vue->RemoveViewportWidgetContent(Ecran.ToSharedRef());
	}
	Ecran.Reset();
}

// ================================================================ AHoteChelles

AHoteChelles::AHoteChelles()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bTickEvenWhenPaused = true;
	bReplicates = false;
	SetCanBeDamaged(false);
}

AHoteChelles* AHoteChelles::Trouver(UWorld* Monde)
{
	if (!Monde)
	{
		return nullptr;
	}
	for (TActorIterator<AHoteChelles> It(Monde); It; ++It)
	{
		return *It;
	}
	return nullptr;
}

void AHoteChelles::BeginPlay()
{
	Super::BeginPlay();
	HConnexion = FGameModeEvents::OnGameModePostLoginEvent().AddUObject(this, &AHoteChelles::SurConnexion);
	HDepart = FGameModeEvents::OnGameModeLogoutEvent().AddUObject(this, &AHoteChelles::SurDepart);
}

void AHoteChelles::Activer()
{
	if (bActif)
	{
		return;
	}
	bActif = true;
	UWorld* Monde = GetWorld();
	// 08/12/2026 V8.1 : serveur dedie (VPS) = SERVEUR OFFICIEL, toujours sur la liste Internet
	bDedie = Monde && Monde->GetNetMode() == NM_DedicatedServer;
	if (bDedie)
	{
		ChellesConnexion::ReglerOfficiel();
		Cle = FGuid::NewGuid().ToString(EGuidFormats::Digits);
		ProchaineAnnonce = 0.0;
		UE_LOG(LogChellesConnexion, Display, TEXT("[Connexion] serveur officiel actif, port %d"), Port());
		return;
	}
	if (UGameViewportClient* Vue = Monde ? Monde->GetGameViewport() : nullptr)
	{
		TWeakObjectPtr<AHoteChelles> Moi(this);
		Bandeau = CadreTexte(TAttribute<FText>::Create([Moi]() { return Moi.IsValid() ? Moi->TexteBandeau() : FText::GetEmpty(); }), CouleurRose, VAlign_Top);
		Vue->AddViewportWidgetContent(Bandeau.ToSharedRef(), 1400);
	}
	const int32 LePort = Port();
	if (ChellesConnexion::HoteInternet())
	{
		Cle = FGuid::NewGuid().ToString(EGuidFormats::Digits);
		ProchaineAnnonce = 0.0;
		DemarrerUPnP();
		Info(FString::Printf(TEXT("Partie INTERNET créée (%s, port %d). Tes amis la trouvent avec SEARCH."),
			ChellesConnexion::HotePrive() ? TEXT("privée") : TEXT("publique"), LePort), 12.f);
	}
	else
	{
		Info(FString::Printf(TEXT("Partie LAN créée (%s) : les PC de la maison la trouvent avec SEARCH."),
			ChellesConnexion::HotePrive() ? TEXT("privée") : TEXT("publique")), 10.f);
	}
	UE_LOG(LogChellesConnexion, Display, TEXT("[Connexion] hote actif, port %d"), LePort);
}

void AHoteChelles::EndPlay(const EEndPlayReason::Type Raison)
{
	FGameModeEvents::OnGameModePostLoginEvent().Remove(HConnexion);
	FGameModeEvents::OnGameModeLogoutEvent().Remove(HDepart);
	if (bActif && ChellesConnexion::HoteInternet())
	{
		Retirer();
		FermerPortBox();
	}
	FermerPriseUPnP();
	if (Bandeau.IsValid())
	{
		UWorld* Monde = GetWorld();
		if (UGameViewportClient* Vue = Monde ? Monde->GetGameViewport() : nullptr)
		{
			Vue->RemoveViewportWidgetContent(Bandeau.ToSharedRef());
		}
		Bandeau.Reset();
	}
	Super::EndPlay(Raison);
}

int32 AHoteChelles::Port() const
{
	const UWorld* Monde = GetWorld();
	return (Monde && Monde->URL.Port > 0) ? Monde->URL.Port : 7777;
}

void AHoteChelles::SurConnexion(AGameModeBase* Mode, APlayerController* Nouveau)
{
	UWorld* Monde = GetWorld();
	if (!Monde || !Nouveau || Nouveau->GetWorld() != Monde || Nouveau->IsLocalController())
	{
		return;
	}
	FActorSpawnParameters Params;
	Params.Owner = Nouveau;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AGardienChelles* Gardien = Monde->SpawnActor<AGardienChelles>(AGardienChelles::StaticClass(), FTransform::Identity, Params);
	if (Gardien)
	{
		Gardien->Demarrer(Nouveau);
		Gardiens.Add(Gardien);
	}
}

void AHoteChelles::SurDepart(AGameModeBase* Mode, AController* Parti)
{
	for (int32 i = Gardiens.Num() - 1; i >= 0; --i)
	{
		AGardienChelles* G = Gardiens[i].Get();
		if (!G || G->GetOwner() == Parti)
		{
			if (G)
			{
				if (G->Etat == 2)
				{
					Info(FString::Printf(TEXT("%s a quitté la partie."), *G->NomJoueur()));
				}
				G->Destroy();
			}
			Gardiens.RemoveAt(i);
		}
	}
}

TArray<AGardienChelles*> AHoteChelles::Demandes() const
{
	TArray<AGardienChelles*> Liste;
	for (const TWeakObjectPtr<AGardienChelles>& G : Gardiens)
	{
		if (G.IsValid() && G->Etat == 1)
		{
			Liste.Add(G.Get());
		}
	}
	Liste.Sort([](const AGardienChelles& A, const AGardienChelles& B) { return A.DebutAttente < B.DebutAttente; });
	return Liste;
}

void AHoteChelles::Repondre(AGardienChelles* Gardien, bool bOui)
{
	if (!Gardien || Gardien->Etat != 1)
	{
		return;
	}
	if (bOui)
	{
		if (PlacesPrises(Gardien) >= ChellesConnexion::JoueursMax)
		{
			Gardien->Refuser(TEXT("Partie pleine."));
			return;
		}
		Gardien->Accepter(FString());
		Info(FString::Printf(TEXT("%s a rejoint ta partie."), *Gardien->NomJoueur()));
	}
	else
	{
		Gardien->Refuser(TEXT("L'hôte a refusé ta demande."));
		Info(FString::Printf(TEXT("Demande de %s refusée."), *Gardien->NomJoueur()));
	}
}

bool AHoteChelles::VerifierPreuve(const FString& LeDefi, const FString& PreuveClient, bool& bCreateur) const
{
	bCreateur = PreuveClient.Equals(ChellesConnexion::Preuve(EmpreinteCreateur, LeDefi), ESearchCase::IgnoreCase);
	if (bCreateur)
	{
		return true;
	}
	return ChellesConnexion::HotePrive()
		&& PreuveClient.Equals(ChellesConnexion::Preuve(ChellesConnexion::HoteEmpreinte(), LeDefi), ESearchCase::IgnoreCase);
}

int32 AHoteChelles::PlacesPrises(const AGardienChelles* Exclu) const
{
	int32 N = bDedie ? 0 : 1; // l'hote (un serveur dedie n'a pas de joueur a lui)
	for (const TWeakObjectPtr<AGardienChelles>& G : Gardiens)
	{
		if (G.IsValid() && G.Get() != Exclu && G->OccupeUnePlace())
		{
			++N;
		}
	}
	return N;
}

int32 AHoteChelles::Spectateurs(const AGardienChelles* Exclu) const
{
	int32 N = 0;
	for (const TWeakObjectPtr<AGardienChelles>& G : Gardiens)
	{
		if (G.IsValid() && G.Get() != Exclu && G->EstSpectateurPresent())
		{
			++N;
		}
	}
	return N;
}

void AHoteChelles::Info(const FString& Texte, float Secondes)
{
	TexteInfo = Texte;
	FinInfo = FPlatformTime::Seconds() + Secondes;
}

FText AHoteChelles::TexteBandeau() const
{
	const TArray<AGardienChelles*> Liste = Demandes();
	if (Liste.Num() > 0)
	{
		const AGardienChelles* G = Liste[0];
		const int32 Reste = FMath::Max(0, FMath::CeilToInt(60.0 - (FPlatformTime::Seconds() - G->DebutAttente)));
		FString T = FString::Printf(TEXT("DEMANDE : %s veut rejoindre ta partie\n[CTRL + O] ACCEPTER      [CTRL + N] REFUSER      (%d s)"), *G->NomJoueur(), Reste);
		if (Liste.Num() > 1)
		{
			T += FString::Printf(TEXT("\n%d autre(s) demande(s) en attente"), Liste.Num() - 1);
		}
		return FText::FromString(T);
	}
	if (FPlatformTime::Seconds() < FinInfo)
	{
		return FText::FromString(TexteInfo);
	}
	return FText::GetEmpty();
}

void AHoteChelles::Touches()
{
	UWorld* Monde = GetWorld();
	APlayerController* Moi = (Monde && GEngine) ? GEngine->GetFirstLocalPlayerController(Monde) : nullptr;
	if (!Moi)
	{
		return;
	}
	const bool bCtrl = Moi->IsInputKeyDown(EKeys::LeftControl) || Moi->IsInputKeyDown(EKeys::RightControl);
	if (!bCtrl)
	{
		return;
	}
	const bool bOui = Moi->WasInputKeyJustPressed(EKeys::O);
	const bool bNon = Moi->WasInputKeyJustPressed(EKeys::N);
	if (bOui || bNon)
	{
		const TArray<AGardienChelles*> Liste = Demandes();
		if (Liste.Num() > 0)
		{
			Repondre(Liste[0], bOui);
		}
	}
}

void AHoteChelles::Tick(float Delta)
{
	Super::Tick(Delta);
	UWorld* Monde = GetWorld();
	if (!Monde)
	{
		return;
	}
	if (!bActif)
	{
		if (Monde->GetNetMode() == NM_ListenServer || Monde->GetNetMode() == NM_DedicatedServer)
		{
			Activer();
		}
		return;
	}
	Touches();

	// Test automatique : -ChellesReponseAuto=Oui|Non repond seul aux demandes apres 5 secondes
	FString ReponseAuto;
	if (FParse::Value(FCommandLine::Get(), TEXT("ChellesReponseAuto="), ReponseAuto))
	{
		const TArray<AGardienChelles*> Liste = Demandes();
		if (Liste.Num() > 0 && FPlatformTime::Seconds() > Liste[0]->DebutAttente + 5.0)
		{
			Repondre(Liste[0], ReponseAuto.Equals(TEXT("Oui"), ESearchCase::IgnoreCase));
		}
	}

	if (ChellesConnexion::HoteInternet())
	{
		const double Maintenant = FPlatformTime::Seconds();
		if (Maintenant >= ProchaineAnnonce)
		{
			ProchaineAnnonce = Maintenant + 30.0;
			Annoncer();
		}
		if (EtatBox == EUPnP::Recherche)
		{
			LireReponsesUPnP();
		}
	}
}

// ---------------------------------------------------------------- Liste Internet

void AHoteChelles::Annoncer()
{
	TSharedRef<FJsonObject> O = MakeShared<FJsonObject>();
	O->SetStringField(TEXT("nom"), bDedie ? FString(TEXT("SERVEUR OFFICIEL")) : ChellesConnexion::MonNom());
	O->SetNumberField(TEXT("port"), Port());
	O->SetNumberField(TEXT("joueurs"), PlacesPrises(nullptr));
	O->SetNumberField(TEXT("spectateurs"), Spectateurs(nullptr));
	O->SetBoolField(TEXT("officiel"), bDedie);
	O->SetNumberField(TEXT("max"), ChellesConnexion::JoueursMax);
	O->SetBoolField(TEXT("prive"), ChellesConnexion::HotePrive());
	O->SetBoolField(TEXT("accord"), ChellesConnexion::HoteAccord());
	bool bPvp = true;
	if (GConfig)
	{
		GConfig->GetBool(TEXT("ChellesMenu"), TEXT("Pvp"), bPvp, GGameUserSettingsIni);
	}
	O->SetBoolField(TEXT("pvp"), bPvp);
	O->SetStringField(TEXT("version"), ChellesConnexion::VersionJeu());
	O->SetStringField(TEXT("cle"), Cle);
	FString Corps;
	TSharedRef<TJsonWriter<TCHAR, TCondensedJsonPrintPolicy<TCHAR>>> Ecrivain = TJsonWriterFactory<TCHAR, TCondensedJsonPrintPolicy<TCHAR>>::Create(&Corps);
	FJsonSerializer::Serialize(O, Ecrivain);

	TSharedRef<IHttpRequest, ESPMode::ThreadSafe> Requete = FHttpModule::Get().CreateRequest();
	Requete->SetURL(ChellesConnexion::ServeurListe() + TEXT("/annoncer"));
	Requete->SetVerb(TEXT("POST"));
	Requete->SetHeader(TEXT("Content-Type"), TEXT("application/json"));
	Requete->SetContentAsString(Corps);
	Requete->SetTimeout(10.f);
	TWeakObjectPtr<AHoteChelles> Moi(this);
	Requete->OnProcessRequestComplete().BindLambda([Moi](FHttpRequestPtr, FHttpResponsePtr Reponse, bool bOk)
	{
		if (!Moi.IsValid())
		{
			return;
		}
		if (!bOk || !Reponse.IsValid() || Reponse->GetResponseCode() != 200)
		{
			UE_LOG(LogChellesConnexion, Warning, TEXT("[Connexion] liste Internet injoignable (%d)"), Reponse.IsValid() ? Reponse->GetResponseCode() : 0);
			if (Moi->IpPublique.IsEmpty())
			{
				Moi->Info(TEXT("Liste des parties Internet injoignable : tes amis peuvent te rejoindre avec ADRESSE IP."), 10.f);
				Moi->IpPublique = TEXT("?");
			}
			return;
		}
		TSharedPtr<FJsonObject> Racine;
		TSharedRef<TJsonReader<>> Lecteur = TJsonReaderFactory<>::Create(Reponse->GetContentAsString());
		if (FJsonSerializer::Deserialize(Lecteur, Racine) && Racine.IsValid())
		{
			const FString Ip = Racine->GetStringField(TEXT("ip"));
			if (!Ip.IsEmpty() && Ip != Moi->IpPublique)
			{
				Moi->IpPublique = Ip;
				UE_LOG(LogChellesConnexion, Display, TEXT("[Connexion] partie annoncee, adresse Internet %s:%d"), *Ip, Moi->Port());
			}
		}
	});
	Requete->ProcessRequest();
}

void AHoteChelles::Retirer()
{
	if (Cle.IsEmpty())
	{
		return;
	}
	TSharedRef<IHttpRequest, ESPMode::ThreadSafe> Requete = FHttpModule::Get().CreateRequest();
	Requete->SetURL(ChellesConnexion::ServeurListe() + TEXT("/retirer"));
	Requete->SetVerb(TEXT("POST"));
	Requete->SetHeader(TEXT("Content-Type"), TEXT("application/json"));
	Requete->SetContentAsString(FString::Printf(TEXT("{\"cle\":\"%s\"}"), *Cle));
	Requete->SetTimeout(5.f);
	Requete->ProcessRequest();
}

// ---------------------------------------------------------------- Box (UPnP)

void AHoteChelles::DemarrerUPnP()
{
	bool bDesactive = false;
	if (GConfig)
	{
		GConfig->GetBool(SectionConnexion, TEXT("SansUPnP"), bDesactive, GGameIni);
	}
	if (bDesactive)
	{
		return;
	}
	ISocketSubsystem* Prises = ISocketSubsystem::Get(PLATFORM_SOCKETSUBSYSTEM);
	if (!Prises)
	{
		return;
	}
	PriseUPnP = FUdpSocketBuilder(TEXT("ChellesUPnP")).AsNonBlocking().AsReusable().BoundToPort(0).Build();
	if (!PriseUPnP)
	{
		EtatBox = EUPnP::Echec;
		return;
	}
	TSharedRef<FInternetAddr> Multi = Prises->CreateInternetAddr();
	bool bValide = false;
	Multi->SetIp(TEXT("239.255.255.250"), bValide);
	Multi->SetPort(1900);
	const TCHAR* Types[] = {
		TEXT("urn:schemas-upnp-org:device:InternetGatewayDevice:1"),
		TEXT("urn:schemas-upnp-org:service:WANIPConnection:1"),
		TEXT("urn:schemas-upnp-org:device:InternetGatewayDevice:2"),
	};
	for (const TCHAR* Type : Types)
	{
		const FString Message = FString::Printf(TEXT("M-SEARCH * HTTP/1.1\r\nHOST: 239.255.255.250:1900\r\nMAN: \"ssdp:discover\"\r\nMX: 2\r\nST: %s\r\n\r\n"), Type);
		FTCHARToUTF8 Utf8(*Message);
		int32 Envoye = 0;
		PriseUPnP->SendTo(reinterpret_cast<const uint8*>(Utf8.Get()), Utf8.Length(), Envoye, *Multi);
	}
	EtatBox = EUPnP::Recherche;
	FinRechercheUPnP = FPlatformTime::Seconds() + 4.0;
}

void AHoteChelles::LireReponsesUPnP()
{
	if (!PriseUPnP)
	{
		return;
	}
	ISocketSubsystem* Prises = ISocketSubsystem::Get(PLATFORM_SOCKETSUBSYSTEM);
	TSharedRef<FInternetAddr> Source = Prises->CreateInternetAddr();
	uint8 Tampon[2049];
	int32 Lu = 0;
	while (PriseUPnP->RecvFrom(Tampon, 2048, Lu, *Source) && Lu > 0)
	{
		Tampon[Lu] = 0;
		const FString Reponse = UTF8_TO_TCHAR(reinterpret_cast<const ANSICHAR*>(Tampon));
		TArray<FString> Lignes;
		Reponse.ParseIntoArrayLines(Lignes);
		for (const FString& Ligne : Lignes)
		{
			if (Ligne.StartsWith(TEXT("LOCATION:"), ESearchCase::IgnoreCase))
			{
				const FString Emplacement = Ligne.Mid(9).TrimStartAndEnd();
				if (Emplacement.StartsWith(TEXT("http")))
				{
					FermerPriseUPnP();
					EtatBox = EUPnP::Description;
					LireDescription(Emplacement);
					return;
				}
			}
		}
	}
	if (FPlatformTime::Seconds() > FinRechercheUPnP)
	{
		FermerPriseUPnP();
		EtatBox = EUPnP::Echec;
		Info(TEXT("Ta box n'a pas ouvert le port toute seule (UPnP) : si tes amis n'arrivent pas à entrer, ouvre le port 7777 (UDP) vers ce PC dans ta box."), 14.f);
		UE_LOG(LogChellesConnexion, Display, TEXT("[Connexion] UPnP : aucune box trouvee"));
	}
}

void AHoteChelles::FermerPriseUPnP()
{
	if (PriseUPnP)
	{
		PriseUPnP->Close();
		if (ISocketSubsystem* Prises = ISocketSubsystem::Get(PLATFORM_SOCKETSUBSYSTEM))
		{
			Prises->DestroySocket(PriseUPnP);
		}
		PriseUPnP = nullptr;
	}
}

namespace
{
	/** Texte entre <Balise> et </Balise> a partir de Debut (vide si absent). */
	FString Entre(const FString& Xml, const TCHAR* Balise, int32 Debut, int32* Fin = nullptr)
	{
		const FString Ouvre = FString::Printf(TEXT("<%s>"), Balise);
		const FString Ferme = FString::Printf(TEXT("</%s>"), Balise);
		const int32 A = Xml.Find(Ouvre, ESearchCase::IgnoreCase, ESearchDir::FromStart, Debut);
		if (A == INDEX_NONE)
		{
			return FString();
		}
		const int32 B = Xml.Find(Ferme, ESearchCase::IgnoreCase, ESearchDir::FromStart, A);
		if (B == INDEX_NONE)
		{
			return FString();
		}
		if (Fin)
		{
			*Fin = B;
		}
		return Xml.Mid(A + Ouvre.Len(), B - A - Ouvre.Len()).TrimStartAndEnd();
	}

	/** "http://192.168.1.1:5000/desc.xml" -> "http://192.168.1.1:5000" ; Hote = "192.168.1.1" */
	FString Base(const FString& Url, FString& Hote)
	{
		const int32 Schema = Url.Find(TEXT("://"));
		const int32 Debut = Schema == INDEX_NONE ? 0 : Schema + 3;
		int32 Barre = Url.Find(TEXT("/"), ESearchCase::CaseSensitive, ESearchDir::FromStart, Debut);
		if (Barre == INDEX_NONE)
		{
			Barre = Url.Len();
		}
		FString HotePort = Url.Mid(Debut, Barre - Debut);
		HotePort.Split(TEXT(":"), &Hote, nullptr);
		if (Hote.IsEmpty())
		{
			Hote = HotePort;
		}
		return Url.Left(Barre);
	}

	FString IpLocaleVers(const FString& Passerelle)
	{
		ISocketSubsystem* Prises = ISocketSubsystem::Get(PLATFORM_SOCKETSUBSYSTEM);
		if (!Prises)
		{
			return FString();
		}
		FString Prefixe = Passerelle;
		int32 Point = INDEX_NONE;
		if (Prefixe.FindLastChar(TEXT('.'), Point))
		{
			Prefixe = Prefixe.Left(Point + 1);
		}
		TArray<TSharedPtr<FInternetAddr>> Adresses;
		if (Prises->GetLocalAdapterAddresses(Adresses))
		{
			for (const TSharedPtr<FInternetAddr>& A : Adresses)
			{
				const FString Ip = A.IsValid() ? A->ToString(false) : FString();
				if (!Prefixe.IsEmpty() && Ip.StartsWith(Prefixe))
				{
					return Ip;
				}
			}
		}
		bool bTout = false;
		TSharedRef<FInternetAddr> Local = Prises->GetLocalHostAddr(*GLog, bTout);
		return Local->IsValid() ? Local->ToString(false) : FString();
	}

	FString Soap(const FString& Service, const FString& Action, const FString& Arguments)
	{
		return FString::Printf(TEXT("<?xml version=\"1.0\"?>\r\n<s:Envelope xmlns:s=\"http://schemas.xmlsoap.org/soap/envelope/\" s:encodingStyle=\"http://schemas.xmlsoap.org/soap/encoding/\">")
			TEXT("<s:Body><u:%s xmlns:u=\"%s\">%s</u:%s></s:Body></s:Envelope>\r\n"), *Action, *Service, *Arguments, *Action);
	}
}

void AHoteChelles::LireDescription(const FString& Emplacement)
{
	TSharedRef<IHttpRequest, ESPMode::ThreadSafe> Requete = FHttpModule::Get().CreateRequest();
	Requete->SetURL(Emplacement);
	Requete->SetVerb(TEXT("GET"));
	Requete->SetTimeout(5.f);
	TWeakObjectPtr<AHoteChelles> Moi(this);
	Requete->OnProcessRequestComplete().BindLambda([Moi, Emplacement](FHttpRequestPtr, FHttpResponsePtr Reponse, bool bOk)
	{
		if (!Moi.IsValid())
		{
			return;
		}
		if (!bOk || !Reponse.IsValid())
		{
			Moi->EtatBox = EUPnP::Echec;
			return;
		}
		const FString Xml = Reponse->GetContentAsString();
		FString Hote;
		FString Racine = Base(Emplacement, Hote);
		const FString UrlBase = Entre(Xml, TEXT("URLBase"), 0);
		if (!UrlBase.IsEmpty())
		{
			FString Ignore;
			Racine = Base(UrlBase, Ignore);
		}
		int32 Position = 0;
		while (true)
		{
			int32 Fin = INDEX_NONE;
			const FString Type = Entre(Xml, TEXT("serviceType"), Position, &Fin);
			if (Type.IsEmpty() || Fin == INDEX_NONE)
			{
				break;
			}
			Position = Fin;
			if (Type.Contains(TEXT("WANIPConnection")) || Type.Contains(TEXT("WANPPPConnection")))
			{
				const FString Controle = Entre(Xml, TEXT("controlURL"), Position);
				if (!Controle.IsEmpty())
				{
					Moi->TypeService = Type;
					Moi->UrlControle = Controle.StartsWith(TEXT("http")) ? Controle : Racine + (Controle.StartsWith(TEXT("/")) ? TEXT("") : TEXT("/")) + Controle;
					Moi->IpLocale = IpLocaleVers(Hote);
					Moi->OuvrirPortBox();
					return;
				}
			}
		}
		Moi->EtatBox = EUPnP::Echec;
		UE_LOG(LogChellesConnexion, Display, TEXT("[Connexion] UPnP : service WANIPConnection introuvable"));
	});
	Requete->ProcessRequest();
}

void AHoteChelles::OuvrirPortBox()
{
	if (UrlControle.IsEmpty() || IpLocale.IsEmpty())
	{
		EtatBox = EUPnP::Echec;
		return;
	}
	EtatBox = EUPnP::Ouverture;
	const int32 P = Port();
	const FString Arguments = FString::Printf(TEXT("<NewRemoteHost></NewRemoteHost><NewExternalPort>%d</NewExternalPort><NewProtocol>UDP</NewProtocol>")
		TEXT("<NewInternalPort>%d</NewInternalPort><NewInternalClient>%s</NewInternalClient><NewEnabled>1</NewEnabled>")
		TEXT("<NewPortMappingDescription>CHELLES 3D</NewPortMappingDescription><NewLeaseDuration>0</NewLeaseDuration>"), P, P, *IpLocale);
	TSharedRef<IHttpRequest, ESPMode::ThreadSafe> Requete = FHttpModule::Get().CreateRequest();
	Requete->SetURL(UrlControle);
	Requete->SetVerb(TEXT("POST"));
	Requete->SetHeader(TEXT("Content-Type"), TEXT("text/xml; charset=\"utf-8\""));
	Requete->SetHeader(TEXT("SOAPAction"), FString::Printf(TEXT("\"%s#AddPortMapping\""), *TypeService));
	Requete->SetContentAsString(Soap(TypeService, TEXT("AddPortMapping"), Arguments));
	Requete->SetTimeout(6.f);
	TWeakObjectPtr<AHoteChelles> Moi(this);
	Requete->OnProcessRequestComplete().BindLambda([Moi, P](FHttpRequestPtr, FHttpResponsePtr Reponse, bool bOk)
	{
		if (!Moi.IsValid())
		{
			return;
		}
		const int32 Code = Reponse.IsValid() ? Reponse->GetResponseCode() : 0;
		// 718 = ConflictInMappingEntry : le port est deja redirige dans la box (ouvert a la main, ou par une partie precedente)
		if (Reponse.IsValid() && Reponse->GetContentAsString().Contains(TEXT("<errorCode>718</errorCode>")))
		{
			Moi->EtatBox = EUPnP::Echec; // pas a nous : on ne le referme pas en partant
			Moi->Info(FString::Printf(TEXT("Box : le port %d (UDP) est déjà ouvert dans ta box (il doit aller vers ce PC : %s)."), P, *Moi->IpLocale), 10.f);
			UE_LOG(LogChellesConnexion, Display, TEXT("[Connexion] UPnP : port %d deja redirige dans la box (718)"), P);
			return;
		}
		if (bOk && Code == 200)
		{
			Moi->EtatBox = EUPnP::Ouvert;
			Moi->Info(FString::Printf(TEXT("Box : port %d (UDP) ouvert automatiquement vers ce PC (%s)."), P, *Moi->IpLocale), 8.f);
			UE_LOG(LogChellesConnexion, Display, TEXT("[Connexion] UPnP : port %d ouvert vers %s"), P, *Moi->IpLocale);
		}
		else
		{
			Moi->EtatBox = EUPnP::Echec;
			Moi->Info(TEXT("Ta box a refusé d'ouvrir le port toute seule : si tes amis n'arrivent pas à entrer, ouvre le port 7777 (UDP) vers ce PC dans ta box."), 14.f);
			UE_LOG(LogChellesConnexion, Display, TEXT("[Connexion] UPnP : la box refuse (%d) %s"), Code, Reponse.IsValid() ? *Reponse->GetContentAsString().Left(400) : TEXT(""));
		}
	});
	Requete->ProcessRequest();
}

void AHoteChelles::FermerPortBox()
{
	if (EtatBox != EUPnP::Ouvert || UrlControle.IsEmpty())
	{
		return;
	}
	const FString Arguments = FString::Printf(TEXT("<NewRemoteHost></NewRemoteHost><NewExternalPort>%d</NewExternalPort><NewProtocol>UDP</NewProtocol>"), Port());
	TSharedRef<IHttpRequest, ESPMode::ThreadSafe> Requete = FHttpModule::Get().CreateRequest();
	Requete->SetURL(UrlControle);
	Requete->SetVerb(TEXT("POST"));
	Requete->SetHeader(TEXT("Content-Type"), TEXT("text/xml; charset=\"utf-8\""));
	Requete->SetHeader(TEXT("SOAPAction"), FString::Printf(TEXT("\"%s#DeletePortMapping\""), *TypeService));
	Requete->SetContentAsString(Soap(TypeService, TEXT("DeletePortMapping"), Arguments));
	Requete->SetTimeout(3.f);
	Requete->ProcessRequest();
	EtatBox = EUPnP::Rien;
}
