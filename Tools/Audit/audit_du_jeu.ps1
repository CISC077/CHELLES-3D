# CHELLES 3D - AUDIT DU JEU (02/12/2026)
# Ne modifie RIEN : lit les plugins et ecrit le rapport AUDIT_DU_JEU.txt a cote de ce fichier.
$ErrorActionPreference = "Continue"
$Projet  = Split-Path (Split-Path $PSScriptRoot -Parent) -Parent
$Plugins = Join-Path $Projet "Plugins"
$Rapport = Join-Path $PSScriptRoot "AUDIT_DU_JEU.txt"
$L = New-Object System.Collections.Generic.List[string]
function Ligne($t) { $L.Add($t); Write-Host $t }

Ligne "=== AUDIT DU JEU CHELLES 3D - $(Get-Date -Format 'dd/MM/yyyy HH:mm') ==="
Ligne "Projet : $Projet"
Ligne ""

# ------------------------------------------------------------ 1. Plugins compiles ou pas
Ligne "--- 1. PLUGINS : COMPILES OU A COMPILER ---"
$aCompiler = @(); $jamais = @(); $erreurs = @(); $ok = 0; $buildIds = @{}
foreach ($p in Get-ChildItem $Plugins -Directory | Sort-Object Name) {
  $src = Join-Path $p.FullName "Source"
  if (-not (Test-Path $src)) { continue }
  $sources = Get-ChildItem $src -Recurse -File -Include *.cpp,*.h,*.cs,*.inl -ErrorAction SilentlyContinue | Where-Object { $_.Name -notmatch '\.avant|\.orig' }
  $dernier = ($sources | Sort-Object LastWriteTime -Descending | Select-Object -First 1)
  $dll = Get-ChildItem (Join-Path $p.FullName "Binaries\Win64") -Filter "UE4Editor-*.dll" -File -ErrorAction SilentlyContinue | Sort-Object LastWriteTime -Descending | Select-Object -First 1
  $mod = Join-Path $p.FullName "Binaries\Win64\UE4Editor.modules"
  if (Test-Path $mod) {
    $m = Select-String -Path $mod -Pattern '"BuildId"\s*:\s*"([^"]+)"' | Select-Object -First 1
    if ($m) { $id = $m.Matches[0].Groups[1].Value; if (-not $buildIds.ContainsKey($id)) { $buildIds[$id] = @() }; $buildIds[$id] += $p.Name }
  }
  $journal = Join-Path $p.FullName "Journal_compilation.txt"
  $err = $null
  if (Test-Path $journal) { $err = Select-String -Path $journal -Pattern ': error|: fatal error' | Select-Object -First 1 }
  if (-not $dll) {
    $jamais += $p.Name; Ligne ("  [JAMAIS COMPILE] {0}" -f $p.Name)
  } elseif ($dernier -and $dernier.LastWriteTime -gt $dll.LastWriteTime.AddMinutes(1)) {
    $aCompiler += $p.Name
    Ligne ("  [A COMPILER]     {0}  (code du {1:dd/MM HH:mm}, compile le {2:dd/MM HH:mm}, fichier {3})" -f $p.Name, $dernier.LastWriteTime, $dll.LastWriteTime, $dernier.Name)
    if ($err -and (Get-Item $journal).LastWriteTime -gt $dll.LastWriteTime) { $erreurs += $p.Name; Ligne ("                   derniere erreur : {0}" -f $err.Line.Trim()) }
  } else { $ok++ }
}
Ligne ("  => {0} plugins a jour, {1} a compiler, {2} jamais compiles" -f $ok, $aCompiler.Count, $jamais.Count)
if ($buildIds.Keys.Count -gt 1) {
  Ligne "  ATTENTION : plusieurs BuildId dans les UE4Editor.modules (Unreal peut refuser de charger des plugins) :"
  foreach ($k in $buildIds.Keys) { Ligne ("     {0} : {1} plugin(s) ex. {2}" -f $k, $buildIds[$k].Count, (($buildIds[$k] | Select-Object -First 3) -join ', ')) }
  Ligne "     Correctif connu : Tools\Demo\reparer_modules.ps1 (appele par CREER_LA_DEMO_4_5.bat)."
}
Ligne ""

# ------------------------------------------------------------ 2. Touches en double
Ligne "--- 2. TOUCHES UTILISEES DEUX FOIS ---"
$touches = @{}
function Ajoute($k, $qui) { $k = $k.Trim().ToUpper(); if (-not $k) { return }; if (-not $touches.ContainsKey($k)) { $touches[$k] = New-Object System.Collections.Generic.List[string] }; if (-not $touches[$k].Contains($qui)) { $touches[$k].Add($qui) } }
foreach ($f in Get-ChildItem $Plugins -Recurse -File -Filter *.txt -ErrorAction SilentlyContinue | Where-Object { $_.FullName -notmatch '\\(Binaries|Intermediate|Source)\\' -and $_.Name -notmatch 'Journal|avant' }) {
  foreach ($m in Select-String -Path $f.FullName -Pattern '^\s*([A-Za-z.]*Touche[A-Za-z]*)\s*=\s*([^\s;#]+)') {
    Ajoute $m.Matches[0].Groups[2].Value ("{0} ({1})" -f $m.Matches[0].Groups[1].Value, $f.Directory.Name)
  }
}
# Touches gravees dans le code (OPTIONS > RACCOURCIS et menu)
$code = @{ "P"="Pouvoir"; "Y"="Changer de pouvoir"; "I"="Menu ARMEMENTS"; "TAB"="Roue des armes"; "E"="Utiliser"; "F"="Voler vehicule / vol"; "O"="Tir special"; "X"="Flash"; "THREE"="Arme lourde"; "FOUR"="Frappe aerienne"; "B"="Chat global"; "H"="Klaxon"; "M"="Motoneige"; "F12"="Mode photo"; "N"="Couper la musique (menu)"; "PAGEUP"="Volume + (menu)"; "PAGEDOWN"="Volume - (menu)"; "F1"="Appartement"; "DELETE"="Lacher le JetPack"; "F11"="Plein ecran" }
foreach ($k in $code.Keys) { Ajoute $k ($code[$k] + " (code)") }
Ajoute "END" "Musique suivante (ChellesMenu, code)"
$doublons = 0
foreach ($k in ($touches.Keys | Sort-Object)) {
  if ($touches[$k].Count -gt 1) { $doublons++; Ligne ("  {0,-10} : {1}" -f $k, ($touches[$k] -join "  |  ")) }
}
if (-not $doublons) { Ligne "  Aucune touche en double trouvee dans les fichiers de reglages." }
Ligne ""

# ------------------------------------------------------------ 3. Fichiers importants
Ligne "--- 3. FICHIERS IMPORTANTS ---"
foreach ($f in "Config\DefaultInput.ini","Config\DefaultGame.ini","Config\DefaultEngine.ini","Content\Maps\Rachid.umap","Plugins\ChellesMenu\Tutoriel.txt") {
  $c = Join-Path $Projet $f
  if (Test-Path $c) { Ligne ("  OK        {0}  ({1:dd/MM HH:mm})" -f $f, (Get-Item $c).LastWriteTime) } else { Ligne ("  MANQUANT  {0}" -f $f) }
}
Ligne ""
Ligne "--- QUE FAIRE ---"
Ligne "  Unreal ferme, lancer le Compiler_le_plugin.bat de chaque plugin [A COMPILER],"
Ligne "  ou envoyer ce rapport a Claude pour un .bat qui compile tout d'un coup."
$L | Set-Content -Path $Rapport -Encoding UTF8
Write-Host ""
Write-Host "Rapport : $Rapport" -ForegroundColor Green
