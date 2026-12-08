// CHELLES 3D - Menu de demarrage (JOUER / OPTIONS / QUITTER, Solo, Multi-Player LAN)
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "OnlineSubsystem.h"
#include "OnlineSessionSettings.h"
#include "Interfaces/OnlineSessionInterface.h"
#include "MenuChelles.generated.h"

class SMenuChelles;
class SChatChelles;
class APlayerController;
class UAudioComponent;
class USoundBase;

/** Sons du menu. */
enum class ESonMenu : uint8
{
	Survol,
	Clic,
	Reglage,
	Retour,
	Sortie
};

/** Une partie trouvee sur le reseau local. */
struct FPartieTrouvee
{
	int32 Index = INDEX_NONE; // position dans la recherche
	FString Hote;
	int32 Joueurs = 0;
	int32 Places = 0;
	int32 Ping = 0;
	bool bPvp = true;
	// 03/12/2026 VERSION 6
	bool bInternet = false;   // trouvee sur la liste Internet (sinon reseau local)
	FString Adresse;          // ip:port (Internet)
	bool bPrive = false;      // mot de passe demande
	bool bAccord = false;     // l'hote accepte chaque joueur
	// 08/12/2026 V8.1
	bool bOfficiel = false;   // SERVEUR OFFICIEL du VPS
	int32 Spectateurs = 0;    // joueurs qui REGARDENT
	bool EstPlein() const { return Places > 0 && Joueurs >= Places; }
};

/**
 * Pose automatiquement au lancement du jeu (voir ChellesMenuModule).
 * Affiche le menu une seule fois par session de jeu, met le jeu en pause derriere,
 * et gere le multijoueur sur le reseau local (OnlineSubsystem Null).
 */
UCLASS()
class CHELLESMENU_API AMenuChelles : public AActor
{
	GENERATED_BODY()

public:
	AMenuChelles();

	/** Decocher (sur un menu pose dans le niveau) pour ne pas afficher le menu au demarrage. */
	UPROPERTY(EditAnywhere, Category = "Chelles Menu")
	bool bAfficherAuDemarrage = true;

	/** Nombre de joueurs maximum d'une partie LAN. */
	UPROPERTY(EditAnywhere, Category = "Chelles Menu")
	int32 JoueursMax = 8;

	/** Playlist du menu, jouee a la suite pendant que le menu est ouvert. */
	UPROPERTY(EditAnywhere, Category = "Chelles Menu|Sons")
	TArray<TSoftObjectPtr<USoundBase>> MusiquesMenu;

	/** Sons du menu : pris dans le pack Vehicle Game deja present dans le projet (modifiables). */
	UPROPERTY(EditAnywhere, Category = "Chelles Menu|Sons")
	TSoftObjectPtr<USoundBase> SonSurvol = TSoftObjectPtr<USoundBase>(FSoftObjectPath(TEXT("/Game/Sounds/InterfaceAudio/Stereo/MenuCursor_UpDown_Stereo_Cue.MenuCursor_UpDown_Stereo_Cue")));
	UPROPERTY(EditAnywhere, Category = "Chelles Menu|Sons")
	TSoftObjectPtr<USoundBase> SonClic = TSoftObjectPtr<USoundBase>(FSoftObjectPath(TEXT("/Game/Sounds/InterfaceAudio/Stereo/MenuAccept_Stereo_Cue.MenuAccept_Stereo_Cue")));
	UPROPERTY(EditAnywhere, Category = "Chelles Menu|Sons")
	TSoftObjectPtr<USoundBase> SonReglage = TSoftObjectPtr<USoundBase>(FSoftObjectPath(TEXT("/Game/Sounds/InterfaceAudio/Stereo/MenuCursor_Sides_Stereo_Cue.MenuCursor_Sides_Stereo_Cue")));
	UPROPERTY(EditAnywhere, Category = "Chelles Menu|Sons")
	TSoftObjectPtr<USoundBase> SonRetour = TSoftObjectPtr<USoundBase>(FSoftObjectPath(TEXT("/Game/Sounds/InterfaceAudio/Stereo/MenuBack_Stereo_Cue.MenuBack_Stereo_Cue")));
	UPROPERTY(EditAnywhere, Category = "Chelles Menu|Sons")
	TSoftObjectPtr<USoundBase> SonSortie = TSoftObjectPtr<USoundBase>(FSoftObjectPath(TEXT("/Game/Sounds/InterfaceAudio/Stereo/MenuExitStereo_Cue.MenuExitStereo_Cue")));

	/** Playlist de la partie (apres SOLO ou en multi), jouee a la suite. Page Haut / Page Bas = volume, N = couper, Fin = piste suivante. */
	UPROPERTY(EditAnywhere, Category = "Chelles Menu|Sons")
	TArray<TSoftObjectPtr<USoundBase>> MusiquesJeu;

	/** La seule carte du jeu, en solo comme en multijoueur. */
	UPROPERTY(EditAnywhere, Category = "Chelles Menu")
	FString CarteDuJeu = TEXT("/Game/Maps/Rachid");

	void JouerSon(ESonMenu Quel);
	void MajVolumeMusique();
	/** Relance la musique si elle s'est terminee (appele par le menu). */
	void EntretenirMusique();
	/** Coupe / remet la musique (menu et partie). Logo haut-parleur du menu et touche N. */
	void BasculerMusique();

	// Appeles par les boutons du menu
	void Solo();
	/** Bouton SANDBOX : partie solo + mode bac a sable (plugin ChellesSandBox). */
	void SandBox();
	/** 02/12/2026 bouton CONSTRUCTION : true = mode construction (partie solo lancee si besoin), false = l'arreter. Plugin ChellesConstruction. */
	void Construction(bool bActiver);
	/** 24/11/2026 : passe sur le personnage / vehicule choisi dans le lobby ([ChellesLobby] ModeDepart). */
	void LancerModeLobby();
	void Quitter();
	void HebergerLAN();
	/** 03/12/2026 VERSION 6 : heberger sur Internet (annonce sur la liste du VPS) ou en LAN. Reglages : ChellesConnexion::ReglerHote. */
	void Heberger(bool bInternet);
	void Rechercher();
	/** 08/12/2026 V8.1 : bSpectateur = REGARDER sans jouer (URL ?SpectatorOnly=1). */
	void RejoindrePartie(int32 IndexDansListe, bool bSpectateur = false);
	void RejoindreIP(const FString& Adresse, bool bSpectateur = false);
	/** 08/12/2026 V8.1 : la ligne du SERVEUR OFFICIEL dans la derniere recherche (nullptr si absent). */
	const FPartieTrouvee* PartieOfficielle() const;

	bool RechercheEnCours() const { return bRechercheEnCours; }
	bool RechercheFaite() const { return bRechercheFaite; }
	const TArray<FPartieTrouvee>& Parties() const { return PartiesTrouvees; }
	FText Etat() const { return MessageEtat; }
	/** 03/12/2026 : message en bas des ecrans du multijoueur (appele par le menu). */
	void MessagePublic(const FString& Texte) { Message(Texte); }
	FString AdresseLocale() const;
	APlayerController* GetPC() const;
	/** Donne la souris et le clavier au menu (et plus au jeu). */
	void ModeInterface();

	/** Vrai quand le menu a ete ouvert en jeu par Echap (menu PAUSE, avec le bouton REPRENDRE). */
	bool EnPause() const { return bEnPause; }
	/** Echap en jeu : ouvre ce menu a la place de l'ancien menu gris et blanc W_Pause de FPS_Game. */
	void OuvrirPause();
	/** Bouton REPRENDRE / Echap dans le menu PAUSE : ferme le menu et reprend la partie. */
	void Reprendre();
	/** En jeu : ouvre le menu (pause) directement sur HABILLAGE (lobby). Console : Chelles.Habillage */
	void OuvrirHabillage();
	/** 25/11/2026 (Agent 5 Testeur) : passe le menu de depart en SOLO des qu'il est pret. Console : Chelles.Menu Solo */
	void SoloDesQuePret();

protected:
	virtual void BeginPlay() override;
	virtual void Tick(float Delta) override;
	virtual void EndPlay(const EEndPlayReason::Type Raison) override;

private:
	void Attendre();
	void Ouvrir();
	void Fermer(bool bReprendreLeJeu);
	IOnlineSessionPtr Sessions() const;
	FString CheminCarte() const;
	void ApresNettoyage(TFunction<void()> Suite);
	void Creer();
	void Joindre();
	void Connecter(const FString& Adresse);
	/** 08/12/2026 V8.1 : la prochaine connexion se fait en spectateur. */
	bool bSpectateurDemande = false;
	void FinDestruction(FName Nom, bool bOk);
	void FinCreation(FName Nom, bool bOk);
	void FinRecherche(bool bOk);
	void FinJonction(FName Nom, EOnJoinSessionCompleteResult::Type Resultat);
	void Message(const FString& Texte);
	void Rafraichir();
	void RetirerDelegues();
	void LancerMusiqueJeu();
	/** Charge le son choisi, sinon un son de secours deja present dans le projet. */
	static USoundBase* Charger(TSoftObjectPtr<USoundBase>& SonCharge, const TCHAR* Secours);
	void MusiquePlus();
	void MusiqueMoins();
	void MusiqueCouper();
	void MusiqueSuivante();
	/** Charge la piste Index de la playlist (saute celles qui manquent). */
	USoundBase* PisteDeLaPlaylist(int32& Index);
	/** Charge la piste Index d'une liste (saute celles qui manquent), sinon le son de secours. */
	static USoundBase* PisteDe(TArray<TSoftObjectPtr<USoundBase>>& Liste, int32& Index, const TCHAR* Secours);
	int32 PisteMenu = 0;
	void AnnoncerMusique();
	int32 Piste = 0;
	/** Solo : l'endroit ou le joueur marche est memorise pour les departs du multijoueur. */
	void MemoriserDepart();
	bool bDepartMemorise = false;
	double DebutSolo = -1.0;

	UPROPERTY(Transient)
	UAudioComponent* Musique = nullptr;

	UPROPERTY(Transient)
	UAudioComponent* MusiquePartie = nullptr;

	double DernierSurvol = 0.0;
	bool bQuitteEnCours = false;

	/** Menu ouvert en jeu (Echap) et non au demarrage. */
	bool bEnPause = false;
	/** Touches de la musique deja branchees (evite de les brancher deux fois apres une pause). */
	bool bTouchesJeu = false;
	/** Surveille (meme jeu en pause) l'ouverture du menu gris et blanc W_Pause de FPS_Game. */
	bool SurveillerPause(float Delta);
	FDelegateHandle HSurveillancePause;

	TSharedPtr<SMenuChelles> Widget;
	TSharedPtr<SChatChelles> PanneauChat;
	TSharedPtr<SWidget> IconeJeu;
	void CreerChat();
	void OuvrirChat();
	void RetirerChat();
	TSharedPtr<FOnlineSessionSearch> Recherche;
	FOnlineSessionSearchResult PartieChoisie;
	TArray<FPartieTrouvee> PartiesTrouvees;
	TArray<FPartieTrouvee> PartiesLAN;
	TArray<FPartieTrouvee> PartiesInternet;
	bool bRechercheLAN = false;
	bool bRechercheInternet = false;
	bool bInternetInjoignable = false;
	bool bHebergerInternet = false;
	void Assembler();
	FText MessageEtat;
	bool bRechercheEnCours = false;
	bool bRechercheFaite = false;
	bool bOuvert = false;
	bool bSeulementRemettreLeJeu = false;
	bool bOuvrirLeMenu = false;
	/** Test automatique (-ChellesTest) ou Chelles.Menu Solo : SOLO au lieu d'afficher le menu de depart. */
	bool bSoloAuto = false;
	FTimerHandle Minuterie;
	TFunction<void()> SuiteApresDestruction;
	FDelegateHandle HCreation;
	FDelegateHandle HRecherche;
	FDelegateHandle HJonction;
	FDelegateHandle HDestruction;
};
