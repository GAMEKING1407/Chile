param(
  [string]$PackagePath = (Join-Path (Split-Path -Parent $PSScriptRoot) "Chile-windows-x64.zip"),
  [string]$OutputPath = (Join-Path (Split-Path -Parent $PSScriptRoot) "ChileSetup.exe"),
  [string]$CompilerPath
)

$ErrorActionPreference = "Stop"

if (-not $CompilerPath) {
  $compilerCandidates = @(
    (Join-Path ${env:ProgramFiles(x86)} "Inno Setup 7\ISCC.exe"),
    (Join-Path $env:ProgramFiles "Inno Setup 7\ISCC.exe"),
    (Join-Path ${env:ProgramFiles(x86)} "Inno Setup 6\ISCC.exe"),
    (Join-Path $env:ProgramFiles "Inno Setup 6\ISCC.exe")
  )
  $CompilerPath = $compilerCandidates |
    Where-Object { Test-Path -LiteralPath $_ } |
    Select-Object -First 1
}

if (-not (Test-Path -LiteralPath $PackagePath)) {
  throw "Portable package not found: $PackagePath"
}
if (-not $CompilerPath -or -not (Test-Path -LiteralPath $CompilerPath)) {
  throw "Inno Setup compiler not found. Install Inno Setup 7 or pass -CompilerPath."
}
if (Test-Path -LiteralPath $OutputPath) {
  throw "Installer output already exists: $OutputPath"
}

$stage = Join-Path $env:TEMP ("Chile-installer-" + [guid]::NewGuid().ToString("N"))
$payload = Join-Path $stage "payload"
$outputDirectory = Split-Path -Parent $OutputPath
$sourceDirectory = Join-Path $payload "Chile-windows-x64"
$scriptPath = Join-Path $PSScriptRoot "ChileSetup.iss"

try {
  New-Item -ItemType Directory -Path $payload -Force | Out-Null
  Add-Type -AssemblyName System.IO.Compression.FileSystem
  [IO.Compression.ZipFile]::ExtractToDirectory((Resolve-Path -LiteralPath $PackagePath).Path, $payload)

  if (-not (Test-Path -LiteralPath (Join-Path $sourceDirectory "Release\Chile.exe"))) {
    throw "The portable package is incomplete."
  }
  if (-not (Test-Path -LiteralPath $scriptPath)) {
    throw "Inno Setup script not found: $scriptPath"
  }

  New-Item -ItemType Directory -Path $outputDirectory -Force | Out-Null
  $arguments = "/DSourceDir=`"$sourceDirectory`" /DOutputDir=`"$outputDirectory`" `"$scriptPath`""
  $process = Start-Process -FilePath $CompilerPath -ArgumentList $arguments -WorkingDirectory $stage -Wait -PassThru -NoNewWindow
  if ($process.ExitCode -ne 0) {
    throw "Inno Setup compilation failed with exit code $($process.ExitCode)."
  }
  if (-not (Test-Path -LiteralPath $OutputPath)) {
    throw "Inno Setup did not create the installer: $OutputPath"
  }

  Get-Item -LiteralPath $OutputPath | ForEach-Object {
    "Created {0} ({1:N1} MB)" -f $_.FullName, ($_.Length / 1MB)
  }
}
finally {
  if (Test-Path -LiteralPath $stage) {
    Remove-Item -LiteralPath $stage -Recurse -Force
  }
}
