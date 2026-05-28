$ErrorActionPreference = "Stop"
[Console]::OutputEncoding = [System.Text.Encoding]::UTF8

New-Item -ItemType Directory -Force -Path "dist" | Out-Null
$exeName = "LectureLens.exe"
$exePath = Join-Path "dist" $exeName

$common = @(
    "-Wall",
    "-Wextra",
    "-Werror",
    "-std=c11",
    "-DUNICODE",
    "-D_UNICODE",
    "-Isrc"
)

Write-Host "Building core tests..."
& gcc @common `
    "tests\test_core.c" `
    "src\app_config.c" `
    "src\magnifier_math.c" `
    "src\window_hit_test.c" `
    -o "dist\test_core.exe" `
    -luser32 `
    -lgdi32
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

Write-Host "Running core tests..."
& ".\dist\test_core.exe"
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

Write-Host "Building portable magnifier..."
& gcc @common `
    "src\main.c" `
    "src\app_config.c" `
    "src\magnifier_math.c" `
    "src\renderer.c" `
    "src\input_map.c" `
    "src\window_hit_test.c" `
    -o $exePath `
    -mwindows `
    -municode `
    -luser32 `
    -lgdi32
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

Copy-Item -LiteralPath "config.ini" -Destination "dist\config.ini" -Force
Write-Host "Done: $exePath"
