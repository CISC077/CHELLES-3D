# CHELLES 3D - Cherche SM_box dans Content, l'ecrit dans CaissesSurvie.txt
# et l'ajoute a la liste des dossiers toujours empaquetes (jeu complet / serveur VPS).
param([string]$Projet)

$ErrorActionPreference = 'Stop'
$Content = Join-Path $Projet 'Content'
$Txt = Join-Path $Projet 'Plugins\ChellesArmes\CaissesSurvie.txt'
$Ini = Join-Path $Projet 'Config\DefaultGame.ini'

Write-Host "Recherche de SM_box dans $Content (30 secondes environ)..."
$Trouves = @(Get-ChildItem -Path $Content -Recurse -Filter 'SM_box.uasset' -File -ErrorAction SilentlyContinue)
if ($Trouves.Count -eq 0) {
    Write-Host ''
    Write-Host 'SM_box INTROUVABLE dans Content : les caisses seront en bois avec une bande verte.'
    Write-Host "Vous pourrez mettre le chemin a la main dans $Txt (ligne Modele=)."
    exit 2
}
if ($Trouves.Count -gt 1) {
    Write-Host 'Plusieurs SM_box trouves, je prends le premier :'
    $Trouves | ForEach-Object { Write-Host "   $($_.FullName)" }
}
$Fichier = $Trouves[0].FullName
$Relatif = $Fichier.Substring($Content.Length).TrimStart('\').Replace('\', '/')
$Relatif = $Relatif.Substring(0, $Relatif.Length - '.uasset'.Length)
$Nom = Split-Path $Relatif -Leaf
$CheminUnreal = "/Game/$Relatif.$Nom"
$Dossier = '/Game/' + (Split-Path $Relatif -Parent).Replace('\', '/')
Write-Host "SM_box trouve : $CheminUnreal"

# 1) CaissesSurvie.txt : ligne Modele=
$Lignes = Get-Content -Path $Txt
$Lignes = $Lignes | ForEach-Object { if ($_ -match '^\s*Modele\s*=') { "Modele=$CheminUnreal" } else { $_ } }
Set-Content -Path $Txt -Value $Lignes -Encoding Ascii
Write-Host "Ecrit dans CaissesSurvie.txt : Modele=$CheminUnreal"

# 2) DefaultGame.ini : dossier de SM_box toujours empaquete (sinon absent du jeu complet / du VPS)
if ($Dossier -ne '/Game/' -and (Test-Path $Ini)) {
    $Texte = Get-Content -Path $Ini -Raw
    $Ligne = "+DirectoriesToAlwaysCook=(Path=""$Dossier"")"
    if ($Texte -notmatch [regex]::Escape($Ligne)) {
        Copy-Item $Ini "$Ini.avant_caisses_survie" -Force
        $Ajout = "`r`n[/Script/UnrealEd.ProjectPackagingSettings]`r`n$Ligne`r`n"
        Add-Content -Path $Ini -Value $Ajout -Encoding Ascii -NoNewline
        Write-Host "Ajoute a Config\DefaultGame.ini : $Ligne"
    } else {
        Write-Host 'Config\DefaultGame.ini : dossier deja empaquete.'
    }
}
exit 0
