# CHELLES 3D - telecharge les vrais arrets de bus de Chelles (OpenStreetMap) autour de la carte Rachid.
# Lance par INSTALLER_NAVETTE.bat. Resultat : Tools\Navette\arrets_osm.json
$ErrorActionPreference = 'Stop'
[Net.ServicePointManager]::SecurityProtocol = [Net.SecurityProtocolType]::Tls12
$zone = '48.872,2.580,48.887,2.603'
$q = '[out:json][timeout:60];(node["highway"="bus_stop"](' + $zone + ');node["public_transport"="platform"]["bus"="yes"](' + $zone + '););out;'
$sortie = Join-Path $PSScriptRoot 'arrets_osm.json'
$serveurs = @('https://overpass-api.de/api/interpreter',
              'https://overpass.kumi.systems/api/interpreter',
              'https://overpass.private.coffee/api/interpreter')
foreach ($u in $serveurs) {
    try {
        Invoke-WebRequest -Uri $u -Method Post -Body @{ data = $q } -OutFile "$sortie.tmp" -UseBasicParsing -TimeoutSec 90
        $j = Get-Content "$sortie.tmp" -Raw -Encoding UTF8 | ConvertFrom-Json
        if ($j.elements -and $j.elements.Count -gt 0) {
            Move-Item -Force "$sortie.tmp" $sortie
            Write-Host ("{0} arrets de bus trouves autour de la carte." -f $j.elements.Count)
            exit 0
        }
        Write-Host "Reponse vide de $u"
    } catch {
        Write-Host "Serveur $u indisponible : $($_.Exception.Message)"
    }
}
if (Test-Path "$sortie.tmp") { Remove-Item -Force "$sortie.tmp" }
if (Test-Path $sortie) {
    Write-Host 'Internet indisponible : on garde la liste deja telechargee.'
    exit 0
}
exit 1
