# CHELLES 3D - 07/12/2026 (corrige 08/12) : trottinette. Branche TrottinetteChelles (joueur visible debout, camera en diagonale,
# vitesse max) dans VolVoitureChelles.cpp, sans rien changer pour les autres vehicules.
# 08/12 : chaque ajout tient sur la meme ligne que le code existant (plus de commentaire // qui avalait la ligne suivante).
# Lance par INSTALLER_TROTTINETTE.bat. Code retour 0 = OK (ou deja fait), 1 = rien change.
param([string]$Fichier)
$chemin = (Resolve-Path $Fichier).Path
$texte = [IO.File]::ReadAllText($chemin)
if ($texte.Contains('TrottinetteChelles::')) { Write-Host 'Code de la trottinette deja en place.'; exit 0 }
$nl = [string][char]13 + [string][char]10
$remplacements = @(
  @('#include "RelaisVolVoiture.h"',
    '#include "RelaisVolVoiture.h"' + $nl + '#include "TrottinetteChelles.h"'),
  @('// Pietons caches des joueurs en voiture',
    'TrottinetteChelles::Gerer(GetWorld()); /* 07/12 trottinette */ // Pietons caches des joueurs en voiture'),
  @('Pion->SetActorHiddenInGame(bCacher);',
    'if (!bCacher) { TrottinetteChelles::Lacher(Pion); } Pion->SetActorHiddenInGame(bCacher);'),
  @('const float Yaw = V->GetActorRotation().Yaw;',
    'TrottinetteChelles::Lacher(Pieton); const float Yaw = V->GetActorRotation().Yaw;'),
  @('if (CameraDuPack(Pion))',
    'if (CameraDuPack(Pion) && !TrottinetteChelles::Est(Pion))'),
  @('Bras->SetRelativeLocation(FVector(0.f, 0.f, HauteurCamera));',
    'const bool bTrottinette = TrottinetteChelles::Est(Voiture); Bras->SetRelativeLocation(FVector(0.f, 0.f, bTrottinette ? TrottinetteChelles::HauteurCamera() : HauteurCamera));'),
  @('Bras->TargetArmLength = DistanceCamera;',
    'Bras->TargetArmLength = bTrottinette ? TrottinetteChelles::DistanceCamera() : DistanceCamera;'),
  @('PC->SetControlRotation(FRotator(-12.f, Voiture->GetActorRotation().Yaw, 0.f));',
    'PC->SetControlRotation(FRotator(bTrottinette ? TrottinetteChelles::AngleCamera() : -12.f, Voiture->GetActorRotation().Yaw, 0.f));'),
  @('const FRotator Derriere(-12.f, Pion->GetActorRotation().Yaw, 0.f);',
    'const FRotator Derriere(TrottinetteChelles::Est(Pion) ? TrottinetteChelles::AngleCamera() : -12.f, Pion->GetActorRotation().Yaw, 0.f);'),
  @('JoueurLocal(Dt);',
    'JoueurLocal(Dt); TrottinetteChelles::LimiterVitesse(GetWorld());')
)
foreach ($r in $remplacements) {
  $n = ([regex]::Matches($texte, [regex]::Escape($r[0]))).Count
  if ($n -ne 1) { Write-Host ("ERREUR : je ne trouve pas (ou plusieurs fois) : " + $r[0] + " . Rien n'est modifie."); exit 1 }
}
foreach ($r in $remplacements) { $texte = $texte.Replace($r[0], $r[1]) }
[IO.File]::WriteAllText($chemin, $texte, (New-Object Text.UTF8Encoding($false)))
Write-Host 'Code de la trottinette ajoute dans VolVoitureChelles.cpp.'
exit 0
