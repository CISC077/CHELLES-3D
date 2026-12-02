# CHELLES 3D - ajoute /Game/StarterContent/Audio (sons d'explosion) aux dossiers toujours exportes.
# Copie de securite : Config\DefaultGame.ini.avant_tourelles_cites
param([string]$Projet)
$ini = Join-Path $Projet "Config\DefaultGame.ini"
if (-not (Test-Path $ini)) { Write-Host "DefaultGame.ini introuvable, etape passee."; exit 0 }
$lignes = [System.Collections.Generic.List[string]](Get-Content -LiteralPath $ini)
$voulu = '+DirectoriesToAlwaysCook=(Path="/Game/StarterContent/Audio")'
if ($lignes -contains $voulu) { Write-Host "Deja fait."; exit 0 }
$sauvegarde = "$ini.avant_tourelles_cites"
if (-not (Test-Path $sauvegarde)) { Copy-Item -LiteralPath $ini -Destination $sauvegarde }
$dernier = -1
for ($i = 0; $i -lt $lignes.Count; $i++) { if ($lignes[$i] -like '+DirectoriesToAlwaysCook=*') { $dernier = $i } }
if ($dernier -lt 0) {
    $section = -1
    for ($i = 0; $i -lt $lignes.Count; $i++) { if ($lignes[$i] -eq '[/Script/UnrealEd.ProjectPackagingSettings]') { $section = $i } }
    if ($section -lt 0) { $lignes.Add(''); $lignes.Add('[/Script/UnrealEd.ProjectPackagingSettings]'); $lignes.Add($voulu) }
    else { $lignes.Insert($section + 1, $voulu) }
} else {
    $lignes.Insert($dernier + 1, $voulu)
}
Set-Content -LiteralPath $ini -Value $lignes -Encoding UTF8
Write-Host "Ajoute : $voulu"
