$ErrorActionPreference = 'Stop'
$project = Split-Path -Parent $PSScriptRoot
$env:DOCKER_CONFIG = Join-Path $project '.docker-config'
New-Item -ItemType Directory -Force $env:DOCKER_CONFIG | Out-Null
docker build -f (Join-Path $PSScriptRoot 'Dockerfile.cross') -t hexhaven-cross:bullseye $project
if ($LASTEXITCODE -ne 0) { throw 'Docker image build failed' }
docker run --rm -v "${project}:/work" -w /work hexhaven-cross:bullseye cmake -S . -B build/device '-DCMAKE_TOOLCHAIN_FILE=cmake/toolchain-aarch64.cmake' '-DBUILD_TESTING=OFF' '-DCMAKE_BUILD_TYPE=Release'
if ($LASTEXITCODE -ne 0) { throw 'ARM configure failed' }
docker run --rm -v "${project}:/work" -w /work hexhaven-cross:bullseye cmake --build build/device --parallel 4
if ($LASTEXITCODE -ne 0) { throw 'ARM build failed' }
docker run --rm -v "${project}:/work" -w /work hexhaven-cross:bullseye file build/device/hexhaven
if ($LASTEXITCODE -ne 0) { throw 'ARM binary inspection failed' }
$app = Join-Path $project 'device\Apps\Hexhaven'
Copy-Item -LiteralPath (Join-Path $project 'build\device\hexhaven') -Destination (Join-Path $app 'hexhaven') -Force
$assetTarget = Join-Path $app 'assets'
foreach ($folder in @('packs','music')) {
  $target = Join-Path $assetTarget $folder
  if (Test-Path -LiteralPath $target) {
    $expected = [IO.Path]::GetFullPath((Join-Path $project "device/Apps/Hexhaven/assets/$folder"))
    if ((Resolve-Path -LiteralPath $target).Path -ne $expected) { throw 'Unexpected package path' }
    Remove-Item -LiteralPath $target -Recurse -Force
  }
}
New-Item -ItemType Directory -Force $assetTarget | Out-Null
Copy-Item -Path (Join-Path $project 'assets\*') -Destination $assetTarget -Recurse -Force
Compress-Archive -Path (Join-Path $project 'device\Apps') -DestinationPath (Join-Path $project 'build\hexhaven-stock.zip') -Force
