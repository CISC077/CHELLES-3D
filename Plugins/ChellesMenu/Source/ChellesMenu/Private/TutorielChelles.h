// CHELLES 3D - TUTORIEL (02/12/2026) : histoire, premiers pas, modes, touches...
// Le texte est lu dans Plugins/ChellesMenu/Tutoriel.txt (ou Content/ChellesMenu/Tutoriel.txt).
// Si aucun fichier n'est trouve (jeu exporte), le texte integre au plugin (TutorielTexte.inl) est utilise.
#pragma once

#include "CoreMinimal.h"

namespace ChellesTutoriel
{
	enum class ETypeLigne : uint8
	{
		Paragraphe, // texte simple
		Titre,      // "== Titre"
		Touche,     // "TOUCHE :: ce qu'elle fait"
		Puce        // "- texte"
	};

	struct FLigne
	{
		ETypeLigne Type = ETypeLigne::Paragraphe;
		FString Texte;   // texte (ou touche pour une ligne Touche)
		FString Detail;  // ce que fait la touche
	};

	struct FOnglet
	{
		FString Nom;
		FString SousTitre;
		TArray<FLigne> Lignes;
	};

	/** Les onglets du tutoriel (lus une fois, puis gardes en memoire). */
	const TArray<FOnglet>& Onglets();

	/** Relit le fichier Tutoriel.txt (commande console Chelles.Tutoriel Relire). */
	void Relire();

	/** D'ou vient le texte affiche : chemin du fichier, ou "texte integre". */
	FString Source();
}
