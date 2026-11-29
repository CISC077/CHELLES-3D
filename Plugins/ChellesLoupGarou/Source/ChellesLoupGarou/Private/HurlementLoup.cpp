// CHELLES 3D - Loup-garou : hurlement fabrique par le code
#include "HurlementLoup.h"

namespace
{
	const int32 FrequenceLoup = 44100;
}

UHurlementLoup::UHurlementLoup(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	SetSampleRate(FrequenceLoup);
	NumChannels = 1;
	Duration = INDEFINITELY_LOOPING_DURATION;
	bLooping = false;
	SoundGroup = SOUNDGROUP_Default;
}

int32 UHurlementLoup::OnGeneratePCMAudio(TArray<uint8>& OutAudio, int32 NumSamples)
{
	OutAudio.Reset();
	OutAudio.AddZeroed(NumSamples * sizeof(int16));
	int16* Sortie = reinterpret_cast<int16*>(OutAudio.GetData());

	const float L = FMath::Max(0.5f, Longueur);
	const float DeuxPi = 2.f * PI;
	const bool bGrogne = Hauteur < 0.75f;
	for (int32 i = 0; i < NumSamples; ++i)
	{
		const float T = (float)Echantillon / (float)FrequenceLoup;
		++Echantillon;
		if (T >= L)
		{
			continue; // fini : silence
		}
		const float A = T / L; // 0 -> 1

		// Hauteur : monte vite, tient en tremblant, redescend a la fin
		float Note;
		if (A < 0.3f)
		{
			Note = FMath::Lerp(300.f, 540.f, FMath::Sin(A / 0.3f * HALF_PI));
		}
		else if (A < 0.75f)
		{
			Note = FMath::Lerp(540.f, 470.f, (A - 0.3f) / 0.45f);
		}
		else
		{
			Note = FMath::Lerp(470.f, 330.f, (A - 0.75f) / 0.25f);
		}
		Note *= Hauteur * (1.f + 0.022f * FMath::Sin(DeuxPi * 5.5f * T));

		Phase += DeuxPi * Note / (float)FrequenceLoup;
		if (Phase > DeuxPi)
		{
			Phase -= DeuxPi;
		}

		// Voix : fondamentale + harmoniques (un peu de souffle)
		Bruit = Bruit * 1664525u + 1013904223u;
		const float Souffle = ((float)(Bruit >> 9) / 8388608.f - 1.f);
		float Valeur = 0.62f * FMath::Sin(Phase) + 0.24f * FMath::Sin(2.f * Phase) + 0.1f * FMath::Sin(3.f * Phase)
			+ (bGrogne ? 0.22f : 0.05f) * Souffle;
		if (bGrogne)
		{
			// grognement : son ecrase et saccade
			Valeur = FMath::Clamp(Valeur * 1.7f, -1.f, 1.f) * (0.75f + 0.25f * FMath::Sin(DeuxPi * 23.f * T));
		}

		// Enveloppe : entree 0,25 s, sortie 0,8 s
		const float Entree = FMath::Clamp(T / 0.25f, 0.f, 1.f);
		const float Sortie01 = FMath::Clamp((L - T) / 0.8f, 0.f, 1.f);
		Valeur *= 0.5f * Entree * Sortie01;

		Sortie[i] = (int16)FMath::Clamp((int32)(Valeur * 32767.f), -32767, 32767);
	}
	return NumSamples;
}
