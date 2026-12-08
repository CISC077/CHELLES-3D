// CHELLES 3D - VERSION 6 (03/12/2026) : connexion entre joueurs.
//  - INTERNET : un joueur heberge (son PC devient le serveur), les autres le rejoignent, 6 joueurs maximum.
//    La partie est annoncee sur la liste des parties du VPS (Tools\ServeurVPS\ListeParties) et la box
//    est ouverte toute seule (UPnP, port 7777 UDP) quand elle le permet.
//  - LAN : pareil entre les PC de la maison (recherche sur le reseau local).
//  - SEARCH : liste les parties LAN + Internet ; l'hote peut ACCEPTER ou REFUSER chaque nouveau joueur.
//  - Partie PRIVEE avec mot de passe.
//  - Le createur du jeu entre dans n'importe quelle partie avec son mot de passe maitre.
// Aucun mot de passe n'est ecrit en clair (ni dans le code, ni dans les .ini, ni sur le reseau) :
// seules des empreintes (SHA-1 repete 20 000 fois) sont gardees, et le joueur prouve qu'il connait
// le mot de passe en repondant a un defi (HMAC) envoye par l'hote.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Interfaces/IHttpRequest.h"
#include "ConnexionChelles.generated.h"

class APlayerController;
class AController;
class AGameModeBase;
class FSocket;
class SWidget;

/** Une partie annoncee sur la liste Internet (serveur de liste du VPS). */
struct FPartieInternet
{
	FString Nom;
	FString Adresse; // ip:port
	int32 Joueurs = 1;
	int32 Places = 6;
	bool bPrive = false;
	bool bAccord = true;
	bool bPvp = true;
	// 08/12/2026 V8.1 : serveur officiel du VPS + spectateurs
	bool bOfficiel = false;
	int32 Spectateurs = 0;
};

namespace ChellesConnexion
{
	/** 6 joueurs maximum par partie (l'hote compris). Le createur du jeu a une place en plus. */
	constexpr int32 JoueursMax = 6;
	/** 08/12/2026 V8.1 : spectateurs (REGARDER sans jouer), en plus des 6 joueurs. */
	constexpr int32 SpectateursMax = 6;

	/** 08/12/2026 V8.1 : le serveur dedie du VPS = SERVEUR OFFICIEL (Internet, public, sans accord). */
	CHELLESMENU_API void ReglerOfficiel();
	CHELLESMENU_API bool EstOfficiel();

	/** Empreinte d'un mot de passe (jamais le mot de passe lui-meme). Vide si le mot de passe est vide. */
	CHELLESMENU_API FString Empreinte(const FString& MotDePasse);
	/** Preuve envoyee a l'hote : HMAC(empreinte, defi). */
	CHELLESMENU_API FString Preuve(const FString& EmpreinteHex, const FString& Defi);

	/** Reglages de la prochaine partie hebergee (appeles par le menu juste avant d'heberger). */
	CHELLESMENU_API void ReglerHote(bool bInternet, bool bPrive, const FString& MotDePasse, bool bAccord);
	CHELLESMENU_API bool HoteInternet();
	CHELLESMENU_API bool HotePrive();
	CHELLESMENU_API bool HoteAccord();
	CHELLESMENU_API const FString& HoteEmpreinte();

	/** Mot de passe tape par le joueur avant de rejoindre (garde en empreinte seulement). */
	CHELLESMENU_API void ReglerMotDePasseClient(const FString& MotDePasse);
	CHELLESMENU_API const FString& ClientEmpreinte();

	/** Message a afficher dans le menu (refus, mot de passe faux...). PrendreMessage le vide. */
	CHELLESMENU_API FString PrendreMessage();
	CHELLESMENU_API void DeposerMessage(const FString& Texte);

	/** Adresse du serveur de liste ([ChellesConnexion] ServeurListe dans DefaultGame.ini). */
	CHELLESMENU_API FString ServeurListe();
	/** Version du jeu (ProjectVersion) : seules les parties de la meme version sont listees. */
	CHELLESMENU_API FString VersionJeu();
	/** Internet et liste en ligne : seulement dans le jeu complet ([ChellesDemo] Active=False). */
	CHELLESMENU_API bool InternetAutorise();
	/** Nom affiche du joueur de ce PC (personnage choisi, sinon nom du PC). */
	CHELLESMENU_API FString MonNom();

	/** Demande la liste Internet. Fin(bOk, Parties) est appele sur le fil du jeu. */
	CHELLESMENU_API void ChercherSurInternet(TFunction<void(bool, const TArray<FPartieInternet>&)> Fin);
}

/**
 * Un "gardien" par joueur qui arrive dans une partie hebergee (cree par l'hote, visible seulement par ce joueur).
 * L'hote envoie un defi ; le joueur repond avec la preuve de son mot de passe ;
 * l'hote laisse entrer, demande l'accord, ou renvoie le joueur avec un message.
 */
UCLASS(NotPlaceable, Transient)
class CHELLESMENU_API AGardienChelles : public AActor
{
	GENERATED_BODY()

public:
	AGardienChelles();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void Tick(float Delta) override;
	virtual void EndPlay(const EEndPlayReason::Type Raison) override;

	/** 0 = defi envoye, 1 = attend l'accord de l'hote, 2 = accepte, 3 = refuse */
	UPROPERTY(ReplicatedUsing = OnRep_Etat)
	uint8 Etat = 0;

	UPROPERTY(ReplicatedUsing = OnRep_Defi)
	FString Defi;

	UPROPERTY(Replicated)
	FString Texte;

	/** 08/12/2026 V8.1 : joueur venu REGARDER (SpectatorOnly=1) : pas de corps, ne prend pas de place. */
	UPROPERTY(ReplicatedUsing = OnRep_Etat)
	bool bSpectateur = false;

	UFUNCTION()
	void OnRep_Defi();

	UFUNCTION()
	void OnRep_Etat();

	UFUNCTION(Server, Reliable, WithValidation)
	void ServeurReponse(const FString& PreuveClient, const FString& Nom);

	// ---- cote hote
	void Demarrer(APlayerController* PC);
	void Accepter(const FString& Pourquoi);
	void Refuser(const FString& Pourquoi);
	APlayerController* Joueur() const;
	FString NomJoueur() const;
	bool EstCreateur() const { return bCreateur; }
	/** Compte dans les 6 places (en attente ou accepte, et pas le createur). */
	bool OccupeUnePlace() const { return !bCreateur && !bSpectateur && (Etat == 1 || Etat == 2); }
	/** Spectateur entre (ou en train d'entrer). */
	bool EstSpectateurPresent() const { return bSpectateur && (Etat == 0 || Etat == 2); }
	double DebutAttente = 0.0;

private:
	double Debut = 0.0;
	double FinRefus = 0.0;
	bool bCreateur = false;
	bool bRepondu = false;
	bool bCache = false;
	FString NomAffiche;
	void Cacher(bool bOui);
	/** Serveur : un spectateur ne doit jamais avoir de corps (un autre plugin peut lui en redonner un). */
	void GarderSpectateur();
	/** Client : deplacement du spectateur au clavier AZERTY (Z avance, Q gauche). */
	void VolerSpectateur();

	// ---- cote joueur qui arrive
	TSharedPtr<SWidget> Ecran;
	void MontrerEcranClient();
	void RetirerEcranClient();
};

/**
 * Pose sur le PC qui heberge (serveur d'ecoute). Cree les gardiens, affiche les demandes
 * (CTRL+O accepter, CTRL+N refuser), annonce la partie Internet et ouvre la box (UPnP).
 */
UCLASS(NotPlaceable, Transient)
class CHELLESMENU_API AHoteChelles : public AActor
{
	GENERATED_BODY()

public:
	AHoteChelles();

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Raison) override;
	virtual void Tick(float Delta) override;

	static AHoteChelles* Trouver(UWorld* Monde);

	/** Demandes en attente (la plus ancienne d'abord). */
	TArray<AGardienChelles*> Demandes() const;
	void Repondre(AGardienChelles* Gardien, bool bOui);
	/** Verifie la preuve d'un joueur. bCreateur = mot de passe maitre. */
	bool VerifierPreuve(const FString& LeDefi, const FString& PreuveClient, bool& bCreateur) const;
	/** Joueurs qui occupent une place (hote compris), sans compter Exclu. */
	int32 PlacesPrises(const AGardienChelles* Exclu) const;
	/** 08/12/2026 V8.1 : spectateurs presents. */
	int32 Spectateurs(const AGardienChelles* Exclu) const;
	/** Serveur dedie du VPS (aucun joueur sur la machine elle-meme). */
	bool EstServeurDedie() const { return bDedie; }
	void Info(const FString& Texte, float Secondes = 8.f);

private:
	bool bActif = false;
	bool bDedie = false;
	void Activer();
	void SurConnexion(AGameModeBase* Mode, APlayerController* Nouveau);
	void SurDepart(AGameModeBase* Mode, AController* Parti);
	FDelegateHandle HConnexion;
	FDelegateHandle HDepart;
	TArray<TWeakObjectPtr<AGardienChelles>> Gardiens;

	// Bandeau en haut de l'ecran de l'hote
	TSharedPtr<SWidget> Bandeau;
	FText TexteBandeau() const;
	FString TexteInfo;
	double FinInfo = 0.0;
	void Touches();

	// Liste Internet
	FString Cle;
	double ProchaineAnnonce = 0.0;
	FString IpPublique;
	void Annoncer();
	void Retirer();
	int32 Port() const;

	// Ouverture automatique de la box (UPnP)
	enum class EUPnP : uint8 { Rien, Recherche, Description, Ouverture, Ouvert, Echec };
	EUPnP EtatBox = EUPnP::Rien;
	FSocket* PriseUPnP = nullptr;
	double FinRechercheUPnP = 0.0;
	FString UrlControle;
	FString TypeService;
	FString IpLocale;
	void DemarrerUPnP();
	void LireReponsesUPnP();
	void LireDescription(const FString& Emplacement);
	void OuvrirPortBox();
	void FermerPortBox();
	void FermerPriseUPnP();
};
