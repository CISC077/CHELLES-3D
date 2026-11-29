// CHELLES 3D - Loup-garou : hurlement fabrique par le code (aucun fichier son a importer)
#pragma once

#include "CoreMinimal.h"
#include "Sound/SoundWaveProcedural.h"
#include "HurlementLoup.generated.h"

/** Hurlement de loup : le son monte, tremble, puis redescend et s'eteint. */
UCLASS()
class UHurlementLoup : public USoundWaveProcedural
{
	GENERATED_BODY()

public:
	UHurlementLoup(const FObjectInitializer& ObjectInitializer);

	virtual int32 OnGeneratePCMAudio(TArray<uint8>& OutAudio, int32 NumSamples) override;

	/** 1 = hurlement normal, 0.5 = grognement grave. */
	float Hauteur = 1.f;
	/** Duree en secondes. */
	float Longueur = 3.f;

private:
	float Phase = 0.f;
	int64 Echantillon = 0;
	uint32 Bruit = 77500u;
};
