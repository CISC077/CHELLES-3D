# CHELLES 3D - 07/12/2026 : (meme ajout que le scooter de livraison) le plugin ChellesVolVoiture sait lire un dossier de pieces
# fixes sans squelette (scooter, trottinette). Ne fait rien si le scooter l a deja ajoute.
# Lance par INSTALLER_TROTTINETTE.bat. Code retour 0 = OK (ou deja fait), 1 = rien change.
param([string]$Fichier)
$chemin = (Resolve-Path $Fichier).Path
$texte = [IO.File]::ReadAllText($chemin)
if ($texte.Contains('pieces fixes (sans squelette)')) { Write-Host 'Code du scooter deja en place.'; exit 0 }
$fin = "`n"; if ($texte.Contains("`r`n")) { $fin = "`r`n" }
$t = "`t"
$ancien = @(
  "${t}if (!Corps)",
  "${t}{",
  "${t}${t}UE_LOG(LogHoroChelles, Warning, TEXT(""[Vol] Decor %s : aucun corps (SkeletalMesh) dans le dossier.""), *Chemin);",
  "${t}${t}return false;",
  "${t}}") -join $fin
$nouveau = @(
  "${t}if (!Corps)",
  "${t}{",
  "${t}${t}// 07/12/2026 : scooter de livraison (Tools\ScooterLivraison) : un dossier de pieces fixes sans squelette,",
  "${t}${t}// toutes dessinees avec la meme origine (deja a leur place) ; les roues portent ""Roue_Avant"" / ""Roue_Arriere"".",
  "${t}${t}if (Statiques.Num() > 0)",
  "${t}${t}{",
  "${t}${t}${t}for (UStaticMesh* S : Statiques)",
  "${t}${t}${t}{",
  "${t}${t}${t}${t}FPieceDecor P;",
  "${t}${t}${t}${t}P.Mesh = S;",
  "${t}${t}${t}${t}P.Nom = S->GetName();",
  "${t}${t}${t}${t}Pieces.Add(P);",
  "${t}${t}${t}}",
  "${t}${t}${t}UE_LOG(LogHoroChelles, Log, TEXT(""[Vol] Decor %s : %d pieces fixes (sans squelette).""), *Chemin, Pieces.Num());",
  "${t}${t}${t}return true;",
  "${t}${t}}",
  "${t}${t}UE_LOG(LogHoroChelles, Warning, TEXT(""[Vol] Decor %s : aucun corps (SkeletalMesh) dans le dossier.""), *Chemin);",
  "${t}${t}return false;",
  "${t}}") -join $fin
$n = ([regex]::Matches($texte, [regex]::Escape($ancien))).Count
if ($n -ne 1) { Write-Host "ERREUR : le code de HoroChelles.cpp a change, je ne sais pas ou ajouter le scooter. Rien n'est modifie."; exit 1 }
$texte = $texte.Replace($ancien, $nouveau)
[IO.File]::WriteAllText($chemin, $texte, (New-Object Text.UTF8Encoding($false)))
Write-Host 'Code du scooter ajoute dans HoroChelles.cpp.'
exit 0
