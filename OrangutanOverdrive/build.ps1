$ErrorActionPreference = 'Stop'
$ProjectRoot = Split-Path -Parent $MyInvocation.MyCommand.Path
docker build --platform linux/amd64 -t orangutan-overdrive-builder $ProjectRoot
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
docker run --rm --platform linux/amd64 -v "${ProjectRoot}:/src" -w /src orangutan-overdrive-builder make package
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
Write-Host "Built dist/OrangutanOverdrive-NextUI.zip"
