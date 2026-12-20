param(
  [string]$PackagePath = (Join-Path (Split-Path -Parent $PSScriptRoot) "Chile-windows-x64.zip"),
  [string]$OutputPath = (Join-Path (Split-Path -Parent $PSScriptRoot) "ChileSetup.exe")
)

$ErrorActionPreference = "Stop"
$root = Split-Path -Parent $PSScriptRoot
$iexpress = Join-Path $env:WINDIR "System32\iexpress.exe"

if (-not (Test-Path -LiteralPath $PackagePath)) {
  throw "Portable package not found: $PackagePath"
}
if (-not (Test-Path -LiteralPath $iexpress)) {
  throw "IExpress not found: $iexpress"
}
if (Test-Path -LiteralPath $OutputPath) {
  throw "Installer output already exists: $OutputPath"
}

$stage = Join-Path $env:TEMP ("Chile-installer-" + [guid]::NewGuid().ToString("N"))
$payload = Join-Path $stage "payload"
$directivePath = Join-Path $stage "ChileSetup.sed"
New-Item -ItemType Directory -Path $payload -Force | Out-Null

try {
  Copy-Item -LiteralPath $PackagePath -Destination (Join-Path $payload "Chile-windows-x64.zip")
  Copy-Item -LiteralPath (Join-Path $PSScriptRoot "Install-Chile.ps1") -Destination $payload
  Copy-Item -LiteralPath (Join-Path $PSScriptRoot "Uninstall-Chile.ps1") -Destination $payload

  $directive = @"
[Version]
Class=IEXPRESS
SEDVersion=3
[Options]
PackagePurpose=InstallApp
ShowInstallProgramWindow=0
HideExtractAnimation=1
UseLongFileName=1
InsideCompressed=1
CAB_FixedSize=0
CAB_ResvCodeSigning=0
RebootMode=N
InstallPrompt=
DisplayLicense=
FinishMessage=
TargetName="$OutputPath"
FriendlyName=Chile Browser
AppLaunched=powershell.exe -NoProfile -ExecutionPolicy Bypass -STA -WindowStyle Hidden -File Install-Chile.ps1
PostInstallCmd=<None>
AdminQuietInstCmd=
UserQuietInstCmd=
SourceFiles=SourceFiles
[Strings]
FILE0="Chile-windows-x64.zip"
FILE1="Install-Chile.ps1"
FILE2="Uninstall-Chile.ps1"
[SourceFiles]
SourceFiles0=$payload
[SourceFiles0]
%FILE0%=
%FILE1%=
%FILE2%=
"@
  [IO.File]::WriteAllText($directivePath, $directive, [Text.Encoding]::ASCII)

  & $iexpress /N /Q /M $directivePath
  if ($LASTEXITCODE -ne 0) {
    throw "IExpress failed with exit code $LASTEXITCODE."
  }
  if (-not (Test-Path -LiteralPath $OutputPath)) {
    throw "IExpress did not create the installer: $OutputPath"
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
