// CHELLES 3D - TUTORIEL (02/12/2026) : lecture du texte des onglets.
#include "TutorielChelles.h"

#include "HAL/FileManager.h"
#include "HAL/IConsoleManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

#include "TutorielTexte.inl"

namespace ChellesTutoriel
{
	static TArray<FOnglet> GOngletsTuto;
	static FString GSourceTuto;
	static bool bTutoLu = false;

	static void AnalyserLigne(const FString& Brute, TArray<FOnglet>& Sortie)
	{
		FString L = Brute;
		L.TrimStartAndEndInline();
		if (L.IsEmpty() || L.StartsWith(TEXT("#")))
		{
			return;
		}

		// [NOM|// sous-titre] = nouvel onglet
		if (L.StartsWith(TEXT("[")) && L.EndsWith(TEXT("]")))
		{
			FOnglet Nouveau;
			const FString Dedans = L.Mid(1, L.Len() - 2);
			FString Nom, Sous;
			if (Dedans.Split(TEXT("|"), &Nom, &Sous))
			{
				Nouveau.Nom = Nom.TrimStartAndEnd();
				Nouveau.SousTitre = Sous.TrimStartAndEnd();
			}
			else
			{
				Nouveau.Nom = Dedans.TrimStartAndEnd();
			}
			Sortie.Add(MoveTemp(Nouveau));
			return;
		}

		// Texte avant le premier onglet : onglet INFOS
		if (Sortie.Num() == 0)
		{
			FOnglet Infos;
			Infos.Nom = TEXT("INFOS");
			Sortie.Add(MoveTemp(Infos));
		}

		FLigne LigneTuto;
		FString Gauche, Droite;
		if (L.StartsWith(TEXT("==")))
		{
			LigneTuto.Type = ETypeLigne::Titre;
			LigneTuto.Texte = L.Mid(2).TrimStartAndEnd();
		}
		else if (L.Split(TEXT("::"), &Gauche, &Droite))
		{
			LigneTuto.Type = ETypeLigne::Touche;
			LigneTuto.Texte = Gauche.TrimStartAndEnd();
			LigneTuto.Detail = Droite.TrimStartAndEnd();
		}
		else if (L.StartsWith(TEXT("- ")))
		{
			LigneTuto.Type = ETypeLigne::Puce;
			LigneTuto.Texte = L.Mid(2).TrimStartAndEnd();
		}
		else
		{
			LigneTuto.Texte = L;
		}
		Sortie.Last().Lignes.Add(MoveTemp(LigneTuto));
	}

	void Relire()
	{
		bTutoLu = true;
		GOngletsTuto.Reset();
		GSourceTuto.Reset();

		// 1) Fichier modifiable au Bloc-notes (dans le projet, ou copie dans Content pour le jeu exporte)
		const FString Chemins[] =
		{
			FPaths::ProjectPluginsDir() / TEXT("ChellesMenu/Tutoriel.txt"),
			FPaths::ProjectContentDir() / TEXT("ChellesMenu/Tutoriel.txt")
		};
		for (const FString& Chemin : Chemins)
		{
			FString Contenu;
			if (IFileManager::Get().FileExists(*Chemin) && FFileHelper::LoadFileToString(Contenu, *Chemin))
			{
				TArray<FString> Lignes;
				Contenu.ParseIntoArrayLines(Lignes, false);
				for (const FString& L : Lignes)
				{
					AnalyserLigne(L, GOngletsTuto);
				}
				if (GOngletsTuto.Num() > 0)
				{
					GSourceTuto = FPaths::ConvertRelativePathToFull(Chemin);
					break;
				}
			}
		}

		// 2) Sinon le texte integre au plugin
		if (GOngletsTuto.Num() == 0)
		{
			for (const TCHAR* L : GTutorielDefaut)
			{
				AnalyserLigne(L, GOngletsTuto);
			}
			GSourceTuto = TEXT("texte intégré au plugin");
		}
		UE_LOG(LogTemp, Log, TEXT("[Tutoriel] %d onglets lus (%s)"), GOngletsTuto.Num(), *GSourceTuto);
	}

	const TArray<FOnglet>& Onglets()
	{
		if (!bTutoLu)
		{
			Relire();
		}
		return GOngletsTuto;
	}

	FString Source()
	{
		Onglets();
		return GSourceTuto;
	}

	// Console : "Chelles.Tutoriel Relire" relit le fichier sans relancer le jeu, "Chelles.Tutoriel Info" dit d'ou vient le texte
	static FAutoConsoleCommand GCommandeTutoriel(
		TEXT("Chelles.Tutoriel"),
		TEXT("Chelles.Tutoriel Relire | Info : relit Tutoriel.txt ou affiche sa source."),
		FConsoleCommandWithArgsDelegate::CreateLambda([](const TArray<FString>& Args)
		{
			if (Args.Num() > 0 && Args[0].Equals(TEXT("Relire"), ESearchCase::IgnoreCase))
			{
				Relire();
			}
			UE_LOG(LogTemp, Display, TEXT("[Tutoriel] %d onglets, source : %s"), Onglets().Num(), *Source());
		}));
}
