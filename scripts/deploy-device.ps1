param(
  [Parameter(Mandatory = $true)][string]$HostIp,
  [string]$IdentityFile
)
$ErrorActionPreference = 'Stop'
$project = Split-Path -Parent $PSScriptRoot
$app = Join-Path $project 'device\Apps\Hexhaven'
if (-not (Test-Path -LiteralPath (Join-Path $app 'hexhaven'))) { throw 'Run build-device.ps1 first' }
$local = Join-Path $project '.local'
New-Item -ItemType Directory -Force $local | Out-Null
$knownHosts = Join-Path $local 'device_known_hosts'
$sshOptions = @('-o', 'StrictHostKeyChecking=accept-new', '-o', "UserKnownHostsFile=$knownHosts")
if ($IdentityFile) {
  $sshOptions += @('-i', (Resolve-Path -LiteralPath $IdentityFile).Path, '-o', 'IdentitiesOnly=yes', '-o', 'BatchMode=yes')
}
ssh @sshOptions "root@$HostIp" 'mkdir -p /mnt/UDISK/Apps/Hexhaven'
if ($LASTEXITCODE -ne 0) { throw 'Remote directory creation failed' }
scp @sshOptions -r (Join-Path $app '.') "root@${HostIp}:/mnt/UDISK/Apps/Hexhaven/"
if ($LASTEXITCODE -ne 0) { throw 'Deployment failed' }
ssh @sshOptions "root@$HostIp" 'chmod +x /mnt/UDISK/Apps/Hexhaven/launch.sh /mnt/UDISK/Apps/Hexhaven/hexhaven'
if ($LASTEXITCODE -ne 0) { throw 'Remote executable permission update failed' }
