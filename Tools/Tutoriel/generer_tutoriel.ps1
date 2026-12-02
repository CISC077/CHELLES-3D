# CHELLES 3D - recopie Tutoriel.txt dans le plugin (TutorielTexte.inl) pour le jeu exporte.
# Appele par INSTALLER_TUTORIEL.bat avant la compilation. Ne rien changer ici.
$ErrorActionPreference = "Stop"
$Projet = Split-Path (Split-Path $PSScriptRoot -Parent) -Parent
$Txt = Join-Path $Projet "Plugins\ChellesMenu\Tutoriel.txt"
$Inl = Join-Path $Projet "Plugins\ChellesMenu\Source\ChellesMenu\Private\TutorielTexte.inl"
if (-not (Test-Path $Txt)) { Write-Host "Tutoriel.txt introuvable : $Txt" -ForegroundColor Red; exit 1 }

$sortie = New-Object System.Collections.Generic.List[string]
$sortie.Add("// CHELLES 3D - texte du TUTORIEL integre au plugin (copie de Plugins/ChellesMenu/Tutoriel.txt).")
$sortie.Add("// Fichier fabrique automatiquement : modifier Tutoriel.txt, puis regenerer.")
$sortie.Add("// Les accents sont ecrits en \uXXXX pour que le compilateur les lise toujours bien.")
$sortie.Add("static const TCHAR* const GTutorielDefaut[] =")
$sortie.Add("{")
$n = 0
foreach ($ligne in (Get-Content -Path $Txt -Encoding UTF8)) {
  $l = $ligne.TrimEnd()
  if ($l.Trim() -eq "" -or $l.TrimStart().StartsWith("#")) { continue }
  $sb = New-Object System.Text.StringBuilder
  foreach ($c in $l.ToCharArray()) {
    $o = [int]$c
    if ($c -eq '\') { [void]$sb.Append('\\') }
    elseif ($c -eq '"') { [void]$sb.Append('\"') }
    elseif ($o -lt 128) { [void]$sb.Append($c) }
    else { [void]$sb.Append(('\u{0:X4}' -f $o)) }
  }
  $sortie.Add("`tTEXT(`"" + $sb.ToString() + "`"),")
  $n++
}
$sortie.Add("};")
[System.IO.File]::WriteAllText($Inl, (($sortie -join "`n") + "`n"), [System.Text.Encoding]::ASCII)
Write-Host "Tutoriel : $n lignes recopiees dans le plugin." -ForegroundColor Green
exit 0
