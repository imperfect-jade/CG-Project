$ErrorActionPreference = 'Stop'
$project = Split-Path -Parent $PSScriptRoot
$thirdParty = Join-Path $project 'third_party'
$archive = Join-Path $thirdParty 'SDL2-devel-2.30.8-mingw.zip'
$package = Join-Path $thirdParty 'SDL2-2.30.8\x86_64-w64-mingw32'
if (-not (Test-Path -LiteralPath $package)) {
  if (-not (Test-Path -LiteralPath $archive)) {
    curl.exe -fL --retry 3 --max-time 180 -o $archive 'https://www.libsdl.org/release/SDL2-devel-2.30.8-mingw.zip'
    if ($LASTEXITCODE -ne 0) { throw 'SDL2 download failed' }
  }
  Expand-Archive -LiteralPath $archive -DestinationPath $thirdParty -Force
}
$build = Join-Path $project 'build\windows'
cmake -S $project -B $build -G 'MinGW Makefiles'
if ($LASTEXITCODE -ne 0) { throw 'CMake configure failed' }
cmake --build $build --parallel 4
if ($LASTEXITCODE -ne 0) { throw 'Windows build failed' }
$compilerDir = Split-Path -Parent (Get-Command g++.exe -ErrorAction Stop).Source
foreach ($runtime in @('libstdc++-6.dll', 'libgcc_s_seh-1.dll', 'libwinpthread-1.dll')) {
  Copy-Item -LiteralPath (Join-Path $compilerDir $runtime) -Destination (Join-Path $build $runtime) -Force
}
Write-Host "Ready: $(Join-Path $build 'hexhaven.exe')"
