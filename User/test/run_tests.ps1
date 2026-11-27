# PC unit test runner: configure + build + run all tests through CMake/CTest.
# Usage: powershell -ExecutionPolicy Bypass -File User\test\run_tests.ps1
# (Kept pure ASCII so Windows PowerShell 5.1 can parse it without encoding issues.)
$ErrorActionPreference = "Stop"

$here  = Split-Path -Parent $MyInvocation.MyCommand.Path   # ...\User\test
$proj  = Split-Path -Parent (Split-Path -Parent $here)     # project root
$build = Join-Path $proj "build\test"

if (-not (Get-Command cmake -ErrorAction SilentlyContinue)) {
    Write-Host "[ERROR] cmake not found. Install CMake (w64devkit includes it) and add it to PATH." -ForegroundColor Red
    exit 2
}
if (-not (Get-Command gcc -ErrorAction SilentlyContinue)) {
    Write-Host "[ERROR] gcc not found. Install MinGW-w64 / w64devkit and add it to PATH." -ForegroundColor Red
    exit 2
}

# Native tools write warnings/errors to stderr; PowerShell 5.1 wraps those as
# ErrorRecord. Keep Continue and judge by $LASTEXITCODE, so diagnostics print normally.
$ErrorActionPreference = "Continue"

# Prefer Ninja (bundled with w64devkit); fall back to MinGW Makefiles.
$generator = "MinGW Makefiles"
if (Get-Command ninja -ErrorAction SilentlyContinue) { $generator = "Ninja" }

Write-Host "Configuring ($generator) ..." -ForegroundColor Cyan
& cmake -S $here -B $build -G $generator
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

Write-Host "Building ..." -ForegroundColor Cyan
& cmake --build $build
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

Write-Host "Running tests ..." -ForegroundColor Cyan
& ctest --test-dir $build --output-on-failure
exit $LASTEXITCODE
