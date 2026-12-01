# CHELLES 3D - telecharge les vrais arrets de bus de Chelles (OpenStreetMap) autour de la carte Rachid.
# Lance par INSTALLER_NAVETTE.bat. Resultat : Tools\Navette\arrets_osm.json
# 01/12 : ajout d'une identification (User-Agent) : sans elle overpass-api.de repondait (406) Non acceptable.
#         Plusieurs serveurs essayes, puis l'API principale d'OpenStreetMap si Overpass ne repond pas.
$ErrorActionPreference = 'Stop'
try { [Net.ServicePointManager]::SecurityProtocol = [Net.SecurityProtocolType]::Tls12 -bor [Net.SecurityProtocolType]::Tls11 } catch {}
$Agent = 'CHELLES3D-Navette/1.1 (jeu Unreal du quartier de Chelles)'
$S = 48.872; $W = 2.580; $N = 48.887; $E = 2.603
$zone = "$S,$W,$N,$E"
$q = '[out:json][timeout:60];(node["highway"="bus_stop"](' + $zone + ');node["public_transport"="platform"]["bus"="yes"](' + $zone + '););out;'
$sortie = Join-Path $PSScriptRoot 'arrets_osm.json'
$tmp = "$sortie.tmp"
$culture = [Globalization.CultureInfo]::InvariantCulture

function Ecrire-Resultat($elements, $source) {
    $json = @{ source = $source; elements = @($elements) } | ConvertTo-Json -Depth 6
    [IO.File]::WriteAllText($sortie, $json, (New-Object Text.UTF8Encoding $false))
    Write-Host ("{0} arrets de bus trouves autour de la carte ({1})." -f @($elements).Count, $source)
}

# 1. Overpass (plusieurs serveurs, en GET puis en POST)
$serveurs = @('https://overpass-api.de/api/interpreter',
              'https://lz4.overpass-api.de/api/interpreter',
              'https://z.overpass-api.de/api/interpreter',
              'https://overpass.openstreetmap.ru/api/interpreter',
              'https://maps.mail.ru/osm/tools/overpass/api/interpreter',
              'https://overpass.kumi.systems/api/interpreter')
foreach ($u in $serveurs) {
    foreach ($methode in @('GET', 'POST')) {
        try {
            if ($methode -eq 'GET') {
                $url = $u + '?data=' + [Uri]::EscapeDataString($q)
                Invoke-WebRequest -Uri $url -UserAgent $Agent -Headers @{ Accept = 'application/json,*/*' } -OutFile $tmp -UseBasicParsing -TimeoutSec 60
            } else {
                Invoke-WebRequest -Uri $u -Method Post -Body @{ data = $q } -UserAgent $Agent -Headers @{ Accept = 'application/json,*/*' } -OutFile $tmp -UseBasicParsing -TimeoutSec 60
            }
            $j = [IO.File]::ReadAllText($tmp, [Text.Encoding]::UTF8) | ConvertFrom-Json
            if ($j.elements -and @($j.elements).Count -gt 0) {
                Move-Item -Force $tmp $sortie
                Write-Host ("{0} arrets de bus trouves autour de la carte ({1})." -f @($j.elements).Count, $u)
                exit 0
            }
            Write-Host "Reponse vide de $u"
            break
        } catch {
            Write-Host "Serveur $u ($methode) indisponible : $($_.Exception.Message)"
        }
    }
}

# 2. Secours : API principale d'OpenStreetMap, en 4 morceaux (elle donne tout le contenu de la zone, on garde les arrets)
Write-Host 'Essai avec l''API principale d''OpenStreetMap...'
$trouves = @{}
$ok = 0
$latM = ($S + $N) / 2; $lonM = ($W + $E) / 2
$morceaux = @(@($W, $S, $lonM, $latM), @($lonM, $S, $E, $latM), @($W, $latM, $lonM, $N), @($lonM, $latM, $E, $N))
foreach ($m in $morceaux) {
    $bbox = (($m | ForEach-Object { $_.ToString($culture) }) -join ',')
    try {
        Invoke-WebRequest -Uri "https://api.openstreetmap.org/api/0.6/map?bbox=$bbox" -UserAgent $Agent -OutFile $tmp -UseBasicParsing -TimeoutSec 120
        [xml]$x = [IO.File]::ReadAllText($tmp, [Text.Encoding]::UTF8)
        foreach ($n in $x.osm.node) {
            $tags = @{}
            foreach ($t in @($n.tag)) { if ($t) { $tags[$t.k] = $t.v } }
            if ($tags['highway'] -eq 'bus_stop' -or ($tags['public_transport'] -eq 'platform' -and $tags['bus'] -eq 'yes')) {
                $trouves[$n.id] = [ordered]@{ type = 'node'; id = [int64]$n.id
                    lat = [double]::Parse($n.lat, $culture); lon = [double]::Parse($n.lon, $culture); tags = $tags }
            }
        }
        $ok++
    } catch {
        Write-Host "Morceau $bbox indisponible : $($_.Exception.Message)"
    }
}
if (Test-Path $tmp) { Remove-Item -Force $tmp }
if ($ok -gt 0 -and $trouves.Count -gt 0) {
    Ecrire-Resultat $trouves.Values 'api.openstreetmap.org'
    exit 0
}

if (Test-Path $sortie) {
    Write-Host 'Internet indisponible : on garde la liste deja telechargee.'
    exit 0
}
exit 1
