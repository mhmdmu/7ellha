# Quick commands for building, running and testing 7ellha on Windows.
# Run from "Developer PowerShell for VS 2022" through the dev.cmd wrapper:
#   scripts\dev build [-Console]
#   scripts\dev run   [-Console]
#   scripts\dev test  [-Console] [-Case <name>]
#   scripts\dev format | check-format | clean
# -Console builds the plain console UI in build-console\ instead of FTXUI in build\.
param(
  [Parameter(Position = 0)][string]$Command = "help",
  [switch]$Console,
  [string]$Case = ""
)
$ErrorActionPreference = "Stop"
Set-Location (Join-Path $PSScriptRoot "..")
$ui = if ($Console) { "OFF" } else { "ON" }
$dir = if ($Console) { "build-console" } else { "build" }

function Run($exe, [string[]]$a) {
  & $exe @a
  if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
}
function Build {
  Run cmake @("-S", ".", "-B", $dir, "-DHELLHA_USE_FTXUI=$ui")
  Run cmake @("--build", $dir, "--config", "Release", "--parallel")
}
function SourceFiles {
  Get-ChildItem -Recurse -File -Path src, tests, examples, include |
    Where-Object { $_.Extension -in ".cpp", ".hpp" } | ForEach-Object { $_.FullName }
}
function NeedClangFormat {
  if (-not (Get-Command clang-format -ErrorAction SilentlyContinue)) {
    Write-Error "clang-format not found. Install: pip install clang-format==18.1.8"
  }
  if ((clang-format --version) -notmatch "version 18\.") {
    Write-Warning "CI uses clang-format 18.1.8, you have: $(clang-format --version)"
  }
}

switch ($Command) {
  "build" { Build }
  "run" { Build; Run "$dir\hellha.exe" @() }
  "test" {
    Build
    if ($Case) { Run "$dir\hellha_service_tests.exe" @("--case", $Case) }
    else { Run ctest @("--test-dir", $dir, "-C", "Release", "--output-on-failure") }
  }
  "format" { NeedClangFormat; Run clang-format (@("-i") + @(SourceFiles)) }
  "check-format" { NeedClangFormat; Run clang-format (@("--dry-run", "--Werror") + @(SourceFiles)) }
  "clean" { Remove-Item -Recurse -Force -ErrorAction SilentlyContinue build, build-console }
  default { Get-Content $PSCommandPath -TotalCount 9 | Select-Object -Skip 1 | ForEach-Object { $_ -replace "^# ?", "" } }
}
