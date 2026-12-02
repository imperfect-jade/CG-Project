param([Parameter(Mandatory = $true)][string]$HostIp)
$ErrorActionPreference = 'Stop'
$project = Split-Path -Parent $PSScriptRoot
$app = Join-Path $project 'device\Apps\Hexhaven'
if (-not (Test-Path -LiteralPath (Join-Path $app 'hexhaven'))) { throw 'Run build-device.ps1 first' }
ssh "root@$HostIp" 'mkdir -p /mnt/UDISK/Apps/Hexhaven'
if ($LASTEXITCODE -ne 0) { throw 'Remote directory creation failed' }
scp -r (Join-Path $app '.') "root@${HostIp}:/mnt/UDISK/Apps/Hexhaven/"
if ($LASTEXITCODE -ne 0) { throw 'Deployment failed' }
ssh "root@$HostIp" 'chmod +x /mnt/UDISK/Apps/Hexhaven/launch.sh /mnt/UDISK/Apps/Hexhaven/hexhaven'
if ($LASTEXITCODE -ne 0) { throw 'Remote executable permission update failed' }
