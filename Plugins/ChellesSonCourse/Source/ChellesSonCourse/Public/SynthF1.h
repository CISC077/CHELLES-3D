// CHELLES 3D - Moteur de course genere par le code (aucun fichier son, aucune marque).
// Ce fichier est du C++ standard (sans Unreal) : il fabrique le son echantillon par echantillon.
//  - FParamsF1   : valeurs partagees entre le jeu et le fil audio (atomiques)
//  - FPiloteF1   : cote jeu, transforme vitesse / accelerateur / glisse en regime moteur,
//                  boite 8 vitesses, demarreur, allumage, coupure, petarades, derapage
//  - FSynthF1    : cote audio, fabrique le son (moteur aigu qui monte dans les tours,
//                  demarreur, petarades a l'echappement, crissement des pneus)
#pragma once

#include <atomic>
#include <cmath>
#include <cstdint>

namespace ChellesF1
{
	static constexpr float DeuxPi = 6.28318530718f;

	inline float Borne(float X, float Mini, float Maxi) { return X < Mini ? Mini : (X > Maxi ? Maxi : X); }
	inline float Vers(float Actuel, float Cible, float Dt, float Rapidite)
	{
		return Actuel + (Cible - Actuel) * (1.f - std::exp(-Rapidite * Dt));
	}
	inline float VersConstant(float Actuel, float Cible, float Pas)
	{
		return Actuel < Cible ? (Actuel + Pas > Cible ? Cible : Actuel + Pas) : (Actuel - Pas < Cible ? Cible : Actuel - Pas);
	}

	/** Reglages (lus dans SonCourse.txt). */
	struct FReglagesF1
	{
		float Ralenti = 4200.f;      // tours/minute au ralenti
		float RegimeMax = 15000.f;   // tours/minute au rupteur
		float Cylindres = 10.f;      // 6 = plus grave (moteur hybride recent), 10 = cri aigu des annees 2000
		float VitesseMax = 200.f;    // km/h atteints en 8e
		int32_t Rapports = 8;
		float DureeDemarreur = 0.8f; // secondes de demarreur avant l'allumage
		float Petarades = 1.f;       // 0 = aucune, 1 = normal, 2 = beaucoup
		float Sifflement = 0.25f;    // sifflement du turbo / moteur electrique (0 a 1)
		float Rugosite = 0.25f;      // grain du moteur (0 = tres lisse)
		float Derapage = 1.f;        // force du crissement des pneus (0 = jamais)
		float SeuilGlisse = 2.5f;    // m/s de glisse sur le cote avant que les pneus crissent
	};

	/** Valeurs envoyees par le jeu au fil audio. */
	struct FParamsF1
	{
		std::atomic<float> Regime{ 0.f };
		std::atomic<float> RegimeMax{ 15000.f };
		std::atomic<float> Cylindres{ 10.f };
		std::atomic<float> Charge{ 0.f };      // accelerateur 0..1
		std::atomic<float> Derapage{ 0.f };    // crissement 0..1
		std::atomic<float> Demarreur{ -1.f };  // -1 = arrete, sinon avancement 0..1
		std::atomic<float> Allume{ 0.f };      // 1 = moteur en marche
		std::atomic<float> Sifflement{ 0.25f };
		std::atomic<float> Rugosite{ 0.25f };
		std::atomic<float> Petarades{ 1.f };
		std::atomic<int32_t> PopsDemandes{ 0 }; // petarades a jouer tout de suite
	};

	// =====================================================================================
	// Cote jeu : le "pilote" calcule le regime et les evenements
	// =====================================================================================
	struct FEntreesF1
	{
		bool bConduit = false;      // un joueur est au volant
		float Kmh = 0.f;            // vitesse avant (negatif = marche arriere)
		float Accelerateur = 0.f;   // 0..1
		float Frein = 0.f;          // 0..1
		float FreinAMain = 0.f;     // 0..1
		float GlisseLaterale = 0.f; // m/s sur le cote
		bool bAuSol = true;
	};

	enum class EEtatF1 : uint8_t { Eteint, Demarreur, Allumage, Marche, Arret };

	struct FPiloteF1
	{
		FReglagesF1 R;
		EEtatF1 Etat = EEtatF1::Eteint;
		float T = 0.f;              // temps dans l'etat
		int32_t Rapport = 1;
		float Regime = 0.f;
		float Charge = 0.f;
		float Coupure = 0.f;        // passage de vitesse en cours (s)
		float Rupteur = 0.f;
		float Glisse = 0.f;
		float DepartArrete = 0.f;   // temps a fond depuis l'arret (patinage au depart)
		float AccelPrecedent = 0.f;
		uint32_t Hasard = 0x9E3779B9u;

		float Aleatoire()
		{
			Hasard ^= Hasard << 13; Hasard ^= Hasard >> 17; Hasard ^= Hasard << 5;
			return (Hasard & 0xFFFFFF) / 16777216.f;
		}

		float VitesseHaute(int32_t G) const
		{
			const float N = (float)(R.Rapports < 1 ? 1 : R.Rapports);
			return R.VitesseMax * std::pow((float)G / N, 0.75f);
		}

		bool EnMarche() const { return Etat == EEtatF1::Allumage || Etat == EEtatF1::Marche; }

		void Mettre(EEtatF1 Nouveau) { Etat = Nouveau; T = 0.f; }

		void Avancer(float Dt, const FEntreesF1& E, FParamsF1& P)
		{
			if (Dt <= 0.f) { return; }
			if (Dt > 0.1f) { Dt = 0.1f; }
			T += Dt;

			// Monter / descendre de la voiture
			if (E.bConduit && (Etat == EEtatF1::Eteint || Etat == EEtatF1::Arret))
			{
				Mettre(R.DureeDemarreur > 0.05f ? EEtatF1::Demarreur : EEtatF1::Allumage);
				if (Etat == EEtatF1::Allumage) { Allumer(P); }
			}
			else if (!E.bConduit && (Etat == EEtatF1::Demarreur || EnMarche()))
			{
				Mettre(EEtatF1::Arret);
			}

			float Cible = 0.f;
			float ChargeCible = 0.f;
			float Rapidite = 30000.f; // tours/minute par seconde

			const float Max = R.RegimeMax;
			const float Ralenti = R.Ralenti;
			const float Kmh = std::fabs(E.Kmh);
			const float Pied = Borne(E.Accelerateur, 0.f, 1.f);

			switch (Etat)
			{
			case EEtatF1::Eteint:
				Cible = 0.f;
				break;

			case EEtatF1::Demarreur:
				if (T >= R.DureeDemarreur)
				{
					Mettre(EEtatF1::Allumage);
					Allumer(P);
				}
				break;

			case EEtatF1::Allumage:
				// Coup de gaz a l'allumage : VROOOOM puis ralenti
				if (T < 0.28f) { Cible = Max * 0.78f; ChargeCible = 1.f; Rapidite = 45000.f; }
				else { Cible = Ralenti; ChargeCible = 0.f; Rapidite = 11000.f; }
				if (T > 1.3f) { Mettre(EEtatF1::Marche); }
				// on peut deja accelerer
				if (T > 0.5f && Pied > 0.1f) { Mettre(EEtatF1::Marche); }
				break;

			case EEtatF1::Marche:
			{
				ChargeCible = Pied;
				const int32_t N = R.Rapports < 1 ? 1 : R.Rapports;
				if (Rapport < 1) { Rapport = 1; }
				if (Rapport > N) { Rapport = N; }
				auto RegimeRapport = [&](int32_t G) { return Max * Kmh / VitesseHaute(G); };

				if (E.Kmh < -1.f)
				{
					// Marche arriere : petit regime qui monte avec la vitesse
					Rapport = 1;
					Cible = Borne(Ralenti + Kmh * 220.f + Pied * 1500.f, Ralenti, Max * 0.7f);
				}
				else
				{
					// Boite automatique de course : passe la vitesse juste avant le rupteur
					if (Coupure <= 0.f)
					{
						if (Pied > 0.15f && RegimeRapport(Rapport) > Max * 0.965f && Rapport < N)
						{
							++Rapport;
							Coupure = 0.055f;
						}
						else if (Rapport > 1 && RegimeRapport(Rapport) < Max * 0.52f)
						{
							--Rapport;
							Coupure = 0.035f;
							// retrogradage a la volee : petit coup de gaz et petarade
							if (Pied < 0.2f && Aleatoire() < 0.55f * R.Petarades)
							{
								P.PopsDemandes.fetch_add(1);
							}
						}
					}
					const float Roues = RegimeRapport(Rapport);
					if (Kmh < 4.f)
					{
						// A l'arret : on fait hurler le moteur
						Cible = Ralenti + Pied * (Max * 0.93f - Ralenti);
					}
					else if (Rapport == 1 && Kmh < VitesseHaute(1) * 0.6f)
					{
						// Embrayage qui patine au depart
						const float Patine = Ralenti + Pied * (Max * 0.72f - Ralenti);
						Cible = Roues > Patine ? Roues : Patine;
					}
					else
					{
						Cible = Roues > Ralenti ? Roues : Ralenti;
					}
					// Rupteur (8e a fond)
					if (Cible >= Max * 0.985f && Pied > 0.5f)
					{
						Rupteur += Dt * 16.f;
						Cible = Max - 380.f * (0.5f + 0.5f * std::sin(Rupteur * DeuxPi));
					}
					if (Cible > Max) { Cible = Max; }
				}

				// Lever de pied a haut regime : petarades
				if (AccelPrecedent > 0.6f && Pied < 0.1f && Regime > Max * 0.55f)
				{
					const int32_t Nb = (int32_t)(R.Petarades * (1.f + Aleatoire() * 3.f));
					if (Nb > 0) { P.PopsDemandes.fetch_add(Nb); }
				}

				if (Coupure > 0.f)
				{
					Coupure -= Dt;
					Rapidite = 110000.f;   // le regime chute d'un coup au passage de vitesse
					ChargeCible = 0.f;
				}
				else
				{
					Rapidite = Cible > Regime ? (14000.f + 30000.f * Pied) : 16000.f;
				}
				break;
			}

			case EEtatF1::Arret:
				// Le moteur s'eteint quand on descend
				Cible = 0.f;
				ChargeCible = 0.f;
				Rapidite = 7000.f;
				if (T > 2.5f) { Mettre(EEtatF1::Eteint); }
				break;
			}

			AccelPrecedent = Pied;
			Regime = VersConstant(Regime, Cible, Rapidite * Dt);
			Charge = Vers(Charge, ChargeCible, Dt, ChargeCible > Charge ? 25.f : 14.f);

			// ---- Crissement des pneus
			float S = 0.f;
			if (EnMarche() && E.bAuSol && R.Derapage > 0.f)
			{
				const float Seuil = R.SeuilGlisse < 0.3f ? 0.3f : R.SeuilGlisse;
				S = Borne((std::fabs(E.GlisseLaterale) - Seuil) / (Seuil * 2.f + 2.f), 0.f, 1.f);
				if (E.FreinAMain > 0.3f && Kmh > 12.f)
				{
					const float H = E.FreinAMain * Borne((Kmh - 12.f) / 40.f, 0.f, 1.f);
					S = S > H ? S : H;
				}
				if (E.Frein > 0.7f && Kmh > 45.f)
				{
					const float F = 0.65f * Borne((Kmh - 45.f) / 50.f, 0.f, 1.f);
					S = S > F ? S : F;
				}
				// patinage au depart arrete, a fond
				if (Etat == EEtatF1::Marche && Pied > 0.85f && E.Kmh >= -1.f && Kmh > 1.5f && Kmh < 30.f)
				{
					DepartArrete += Dt;
					if (DepartArrete < 1.3f)
					{
						const float D = 0.5f * (1.f - Kmh / 30.f) * (1.f - DepartArrete / 1.3f);
						S = S > D ? S : D;
					}
				}
				else if (Pied < 0.3f || Kmh < 1.f)
				{
					DepartArrete = 0.f;
				}
				S *= R.Derapage;
			}
			Glisse = Vers(Glisse, Borne(S, 0.f, 1.f), Dt, S > Glisse ? 18.f : 6.f);

			// ---- Envoi au fil audio
			P.Regime.store(Regime);
			P.RegimeMax.store(R.RegimeMax);
			P.Cylindres.store(R.Cylindres);
			P.Charge.store(Charge);
			P.Derapage.store(Glisse);
			P.Allume.store(EnMarche() ? 1.f : 0.f);
			P.Demarreur.store(Etat == EEtatF1::Demarreur ? Borne(T / (R.DureeDemarreur > 0.05f ? R.DureeDemarreur : 0.05f), 0.f, 1.f) : -1.f);
			P.Sifflement.store(R.Sifflement);
			P.Rugosite.store(R.Rugosite);
			P.Petarades.store(R.Petarades);
		}

		void Allumer(FParamsF1& P)
		{
			Regime = 1800.f;
			Rapport = 1;
			Coupure = 0.f;
			if (R.Petarades > 0.f)
			{
				P.PopsDemandes.fetch_add(2);
			}
		}

		/** Vrai quand le moteur est completement eteint et silencieux. */
		bool Silencieux() const { return Etat == EEtatF1::Eteint; }
	};

	// =====================================================================================
	// Cote audio : fabrique le son
	// =====================================================================================

	/** Filtre passe-bande simple (biquad). */
	struct FPasseBande
	{
		float B0 = 0, B2 = 0, A1 = 0, A2 = 0, X1 = 0, X2 = 0, Y1 = 0, Y2 = 0;
		void Regler(float Frequence, float Q, float Taux)
		{
			const float W = DeuxPi * Borne(Frequence, 20.f, Taux * 0.45f) / Taux;
			const float Alpha = std::sin(W) / (2.f * Q);
			const float A0 = 1.f + Alpha;
			B0 = Alpha / A0; B2 = -Alpha / A0;
			A1 = -2.f * std::cos(W) / A0; A2 = (1.f - Alpha) / A0;
		}
		float Traiter(float X)
		{
			const float Y = B0 * X + B2 * X2 - A1 * Y1 - A2 * Y2;
			X2 = X1; X1 = X; Y2 = Y1; Y1 = Y;
			return Y;
		}
	};

	struct FSynthF1
	{
		static constexpr int32_t TailleTable = 4096;
		static constexpr int32_t HarmoniquesMax = 28;
		static constexpr int32_t Bloc = 32;

		float Taux = 44100.f;
		float Table[TailleTable + 1];
		float Amplitudes[HarmoniquesMax + 1];
		int32_t NbHarmoniques = 1;

		// etat (lisse)
		float RegimeL = 0.f, ChargeL = 0.f, GlisseL = 0.f, AllumeL = 0.f, DemarreurL = 0.f, Avancement = 0.f;
		double Phase = 0.0, PhaseVilebrequin = 0.0;
		float PhaseDem = 0.f, PhaseCompression = 0.f, PhaseTon = 0.f, PhaseVibrato = 0.f, PhaseSiffle = 0.f;
		float BruitBas = 0.f, BruitPop = 0.f, BruitRoule = 0.f, MarcheAleatoire = 0.f;
		float PopEnv = 0.f, PopCoup = 0.f, PopPhase = 0.f, PopAttente = 0.f, PopProchain = 0.f;
		int32_t PopsEnAttente = 0;
		float RegimePrecedent = 0.f;
		float AntiContinu = 0.f, SortiePrec = 0.f;
		FPasseBande Pneu1, Pneu2;
		uint32_t Hasard = 22222u;
		int32_t Compteur = 0;

		// cibles lues au debut de chaque bloc
		float RegimeC = 0.f, ChargeC = 0.f, GlisseC = 0.f, AllumeC = 0.f, DemarreurC = -1.f;
		float Max = 15000.f, Cyl = 10.f, Siffle = 0.25f, Rugueux = 0.25f, Petarades = 1.f;

		explicit FSynthF1(float InTaux = 44100.f)
		{
			Taux = InTaux;
			for (int32_t i = 0; i <= TailleTable; ++i)
			{
				Table[i] = std::sin(DeuxPi * (float)i / (float)TailleTable);
			}
			for (int32_t h = 0; h <= HarmoniquesMax; ++h) { Amplitudes[h] = 0.f; }
		}

		inline float Sinus(double P) const
		{
			const double F = P - std::floor(P);
			const float X = (float)(F * TailleTable);
			const int32_t I = (int32_t)X;
			const float Frac = X - (float)I;
			return Table[I] + (Table[I + 1] - Table[I]) * Frac;
		}
		inline float Bruit()
		{
			Hasard ^= Hasard << 13; Hasard ^= Hasard >> 17; Hasard ^= Hasard << 5;
			return ((Hasard & 0xFFFFFF) / 8388608.f) - 1.f;
		}

		void LireParams(FParamsF1& P)
		{
			RegimeC = P.Regime.load();
			ChargeC = P.Charge.load();
			GlisseC = P.Derapage.load();
			AllumeC = P.Allume.load();
			DemarreurC = P.Demarreur.load();
			Max = P.RegimeMax.load(); if (Max < 3000.f) { Max = 3000.f; }
			Cyl = Borne(P.Cylindres.load(), 2.f, 16.f);
			Siffle = Borne(P.Sifflement.load(), 0.f, 1.f);
			Rugueux = Borne(P.Rugosite.load(), 0.f, 1.f);
			Petarades = Borne(P.Petarades.load(), 0.f, 3.f);
			const int32_t Pops = P.PopsDemandes.exchange(0);
			if (Pops > 0 && Petarades > 0.f) { PopsEnAttente += Pops; if (PopsEnAttente > 8) { PopsEnAttente = 8; } }
		}

		/** Spectre du moteur : harmoniques de la frequence d'allumage, deux "resonances" d'echappement. */
		void CalculerSpectre()
		{
			const float F0 = RegimeL / 60.f * Cyl * 0.5f;
			if (F0 < 5.f) { NbHarmoniques = 0; return; }
			const float Nyquist = Taux * 0.45f;
			const float Coupe = 2200.f + 7000.f * ChargeL;           // plus de brillance quand on accelere
			const float Res1 = 1500.f + 1100.f * ChargeL + 0.06f * RegimeL;
			const float Res2 = 4200.f + 0.12f * RegimeL;
			float Somme = 0.f;
			NbHarmoniques = 0;
			for (int32_t h = 1; h <= HarmoniquesMax; ++h)
			{
				const float F = F0 * h;
				if (F > Nyquist) { break; }
				const float D1 = (F - Res1) / 1100.f, D2 = (F - Res2) / 1800.f;
				float A = std::pow((float)h, -0.8f)
					* (1.f + 1.8f * std::exp(-D1 * D1) + 0.9f * std::exp(-D2 * D2))
					/ (1.f + (F / Coupe) * (F / Coupe));
				Amplitudes[h] = A;
				Somme += A * A;
				NbHarmoniques = h;
			}
			const float Norme = Somme > 0.f ? 1.f / std::sqrt(Somme) : 0.f;
			for (int32_t h = 1; h <= NbHarmoniques; ++h) { Amplitudes[h] *= Norme * 0.9f; }
		}

		void Generer(FParamsF1& P, float* Sortie, int32_t Nb)
		{
			const float Dt = 1.f / Taux;
			for (int32_t i = 0; i < Nb; ++i)
			{
				if (Compteur <= 0)
				{
					Compteur = Bloc;
					LireParams(P);
					const float DtB = Bloc * Dt;
					ChargeL = Vers(ChargeL, ChargeC, DtB, 40.f);
					GlisseL = Vers(GlisseL, GlisseC, DtB, 30.f);
					AllumeL = Vers(AllumeL, AllumeC, DtB, AllumeC > AllumeL ? 30.f : 2.5f);
					DemarreurL = Vers(DemarreurL, DemarreurC >= 0.f ? 1.f : 0.f, DtB, DemarreurC >= 0.f ? 40.f : 25.f);
					if (DemarreurC >= 0.f) { Avancement = DemarreurC; }
					MarcheAleatoire = Borne(MarcheAleatoire + Bruit() * 0.08f, -1.f, 1.f) * 0.995f;
					const float Ff = 900.f + 450.f * GlisseL + 60.f * MarcheAleatoire;
					Pneu1.Regler(Ff, 9.f, Taux);
					Pneu2.Regler(Ff * 2.13f, 12.f, Taux);
					CalculerSpectre();

					// Petarades automatiques en decelerant a haut regime
					const bool bDecel = ChargeL < 0.12f && RegimeL > Max * 0.45f && RegimeL < RegimePrecedent - 2.f;
					RegimePrecedent = RegimeL;
					if (bDecel && AllumeC > 0.5f && Petarades > 0.f && Bruit() * 0.5f + 0.5f < 4.5f * Petarades * DtB)
					{
						++PopsEnAttente;
					}
				}
				--Compteur;

				// regime lisse a l'echantillon (pas de "marches")
				RegimeL += (RegimeC - RegimeL) * 0.0035f;

				float Y = 0.f;

				// ---------------- Moteur
				if (AllumeL > 0.002f || RegimeL > 50.f)
				{
					const float F0 = RegimeL / 60.f * Cyl * 0.5f;
					Phase += F0 * Dt;
					if (Phase > 1.0e6) { Phase -= std::floor(Phase); }
					PhaseVilebrequin += (RegimeL / 60.f) * Dt;
					if (PhaseVilebrequin > 1.0e6) { PhaseVilebrequin -= std::floor(PhaseVilebrequin); }

					float S = 0.f;
					for (int32_t h = 1; h <= NbHarmoniques; ++h)
					{
						S += Amplitudes[h] * Sinus(Phase * h + 0.13 * h * h);
					}
					// Grain : chaque cylindre n'est pas tout a fait pareil
					const float Grain = 1.f + Rugueux * (0.55f * Sinus(PhaseVilebrequin) + 0.3f * Sinus(PhaseVilebrequin * 2.0 + 0.21)
						+ 0.2f * Sinus(PhaseVilebrequin * 3.0 + 0.57));
					S *= Grain;

					// Souffle de combustion cale sur les explosions
					const double Fr = Phase - std::floor(Phase);
					BruitBas += (Bruit() - BruitBas) * 0.35f;
					S += BruitBas * std::exp(-7.f * (float)Fr) * (0.18f + 0.4f * ChargeL);

					// Saturation : plus dure quand on est a fond
					const float Pousse = 1.1f + 2.4f * ChargeL;
					S = std::tanh(S * Pousse) / std::tanh(Pousse);

					// Sifflement du turbo / moteur electrique
					if (Siffle > 0.f)
					{
						PhaseSiffle += (220.f + RegimeL * 0.42f) * Dt;
						PhaseSiffle -= std::floor(PhaseSiffle);
						S += Siffle * 0.07f * (0.3f + 0.7f * ChargeL) * (RegimeL / Max) * Sinus(PhaseSiffle);
					}

					const float Niveau = (0.38f + 0.62f * ChargeL) * (0.55f + 0.45f * Borne(RegimeL / Max, 0.f, 1.f));
					Y += S * Niveau * Borne(AllumeL > RegimeL / 1500.f ? AllumeL : RegimeL / 1500.f, 0.f, 1.f) * 0.75f;
				}

				// ---------------- Petarades a l'echappement
				if (PopsEnAttente > 0 && PopEnv < 0.05f)
				{
					PopAttente -= Dt;
					if (PopAttente <= 0.f)
					{
						--PopsEnAttente;
						PopEnv = 0.7f + 0.3f * (Bruit() * 0.5f + 0.5f);
						PopCoup = 1.f;
						PopPhase = 0.f;
						PopAttente = 0.04f + 0.09f * (Bruit() * 0.5f + 0.5f);
					}
				}
				if (PopEnv > 0.001f || PopCoup > 0.001f)
				{
					BruitPop += (Bruit() - BruitPop) * 0.28f;
					PopPhase += 75.f * Dt;
					const float Pop = BruitPop * PopEnv * 1.6f + Sinus(PopPhase) * PopCoup * 0.55f;
					Y += Pop * 0.7f;
					PopEnv *= 0.9965f;   // ~6 ms
					PopCoup *= 0.9985f;  // ~15 ms
				}

				// ---------------- Demarreur electrique (rrr-rrr-rrr)
				if (DemarreurL > 0.002f)
				{
					PhaseDem += (95.f + 150.f * Avancement) * Dt;
					PhaseDem -= std::floor(PhaseDem);
					PhaseCompression += (6.f + 9.f * Avancement) * Dt;
					PhaseCompression -= std::floor(PhaseCompression);
					const float Dem = Sinus(PhaseDem) + 0.6f * Sinus(PhaseDem * 2.0 + 0.3) + 0.35f * Sinus(PhaseDem * 3.0 + 0.7)
						+ 0.25f * Sinus(PhaseDem * 7.3);
					const float Battement = 0.45f + 0.55f * (0.5f + 0.5f * Sinus(PhaseCompression));
					Y += (Dem * 0.22f + Bruit() * 0.03f) * Battement * DemarreurL;
				}

				// ---------------- Crissement des pneus
				if (GlisseL > 0.003f)
				{
					PhaseVibrato += 5.3f * Dt;
					PhaseVibrato -= std::floor(PhaseVibrato);
					const float FTon = (960.f + 380.f * GlisseL) * (1.f + 0.035f * Sinus(PhaseVibrato) + 0.03f * MarcheAleatoire);
					PhaseTon += FTon * Dt;
					PhaseTon -= std::floor(PhaseTon);
					const float B = Bruit();
					const float Bande = Pneu1.Traiter(B) * 2.2f + Pneu2.Traiter(B) * 1.3f;
					const float Ton = Sinus(PhaseTon) + 0.4f * Sinus(PhaseTon * 2.0 + 0.4) + 0.15f * Sinus(PhaseTon * 3.0);
					BruitRoule += (B - BruitRoule) * 0.04f;
					const float Fort = GlisseL * GlisseL;
					Y += GlisseL * (Bande * 0.35f + BruitRoule * 0.9f) + Fort * Ton * 0.22f;
				}

				// ---------------- Sortie : retire le continu, limite en douceur
				AntiContinu = Y - SortiePrec + 0.9995f * AntiContinu;
				SortiePrec = Y;
				Sortie[i] = std::tanh(AntiContinu * 0.95f);
			}
		}
	};
}
