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
$remoteApp = '/mnt/UDISK/Apps/Hexhaven'
$staging = '/mnt/UDISK/Apps/.Hexhaven-' + [Guid]::NewGuid().ToString('N')
$sshOptions = @('-o', 'StrictHostKeyChecking=accept-new', '-o', "UserKnownHostsFile=$knownHosts")
if ($IdentityFile) {
  $sshOptions += @('-i', (Resolve-Path -LiteralPath $IdentityFile).Path, '-o', 'IdentitiesOnly=yes', '-o', 'BatchMode=yes')
}
ssh @sshOptions "root@$HostIp" "mkdir -p $remoteApp/assets $staging"
if ($LASTEXITCODE -ne 0) { throw 'Remote directory creation failed' }
scp @sshOptions -r (Join-Path $app '.') "root@${HostIp}:$staging/"
if ($LASTEXITCODE -ne 0) { throw 'Deployment failed' }
$install = @"
set -e
if [ -d $remoteApp/assets/packs ]; then
  mv $remoteApp/assets/packs $staging/previous-packs
fi
if ! mv $staging/assets/packs $remoteApp/assets/packs; then
  if [ -d $staging/previous-packs ]; then mv $staging/previous-packs $remoteApp/assets/packs; fi
  exit 1
fi
if [ -d $remoteApp/assets/music ]; then
  mv $remoteApp/assets/music $staging/previous-music
fi
if ! mv $staging/assets/music $remoteApp/assets/music; then
  if [ -d $staging/previous-music ]; then mv $staging/previous-music $remoteApp/assets/music; fi
  exit 1
fi
rm -rf $staging/previous-packs $staging/previous-music
mv -f $staging/hexhaven $remoteApp/hexhaven
cp -R $staging/. $remoteApp/
chmod +x $remoteApp/launch.sh $remoteApp/hexhaven
rm -rf $staging
"@
ssh @sshOptions "root@$HostIp" $install.Replace("`r", "")
if ($LASTEXITCODE -ne 0) { throw 'Remote installation failed' }
