$ErrorActionPreference = "Stop"
Add-Type -AssemblyName System.Windows.Forms

$answer = [System.Windows.Forms.MessageBox]::Show(
  "Install Chile for the current Windows user?",
  "Chile Setup",
  [System.Windows.Forms.MessageBoxButtons]::YesNo,
  [System.Windows.Forms.MessageBoxIcon]::Question
)
if ($answer -ne [System.Windows.Forms.DialogResult]::Yes) {
  exit 0
}

$installDirectory = Join-Path $env:LOCALAPPDATA "Programs\Chile"
$releaseDirectory = Join-Path $installDirectory "Release"
$archivePath = Join-Path $PSScriptRoot "Chile-windows-x64.zip"
$uninstallerSource = Join-Path $PSScriptRoot "Uninstall-Chile.ps1"
$temporaryDirectory = Join-Path $env:TEMP ("Chile-install-" + [guid]::NewGuid().ToString("N"))

try {
  if (Get-Process -Name "Chile" -ErrorAction SilentlyContinue) {
    throw "Close Chile before installing or updating it."
  }

  New-Item -ItemType Directory -Path $temporaryDirectory -Force | Out-Null
  Expand-Archive -LiteralPath $archivePath -DestinationPath $temporaryDirectory
  $packageDirectory = Join-Path $temporaryDirectory "Chile-windows-x64"
  if (-not (Test-Path -LiteralPath (Join-Path $packageDirectory "Release\Chile.exe"))) {
    throw "The Chile package is incomplete."
  }

  New-Item -ItemType Directory -Path $installDirectory -Force | Out-Null
  Get-ChildItem -LiteralPath $packageDirectory -Force |
    Copy-Item -Destination $installDirectory -Recurse -Force
  Copy-Item -LiteralPath $uninstallerSource -Destination (Join-Path $installDirectory "Uninstall-Chile.ps1") -Force

  $startMenuDirectory = Join-Path $env:APPDATA "Microsoft\Windows\Start Menu\Programs\Chile"
  New-Item -ItemType Directory -Path $startMenuDirectory -Force | Out-Null
  $shell = New-Object -ComObject WScript.Shell
  $startMenuShortcut = $shell.CreateShortcut(
    (Join-Path $startMenuDirectory "Chile.lnk")
  )
  $startMenuShortcut.TargetPath = Join-Path $releaseDirectory "Chile.exe"
  $startMenuShortcut.WorkingDirectory = $releaseDirectory
  $startMenuShortcut.IconLocation = Join-Path $releaseDirectory "Chile.exe"
  $startMenuShortcut.Save()

  $desktopAnswer = [System.Windows.Forms.MessageBox]::Show(
    "Create a desktop shortcut?",
    "Chile Setup",
    [System.Windows.Forms.MessageBoxButtons]::YesNo,
    [System.Windows.Forms.MessageBoxIcon]::Question
  )
  if ($desktopAnswer -eq [System.Windows.Forms.DialogResult]::Yes) {
    $desktopShortcut = $shell.CreateShortcut(
      (Join-Path ([Environment]::GetFolderPath("Desktop")) "Chile.lnk")
    )
    $desktopShortcut.TargetPath = Join-Path $releaseDirectory "Chile.exe"
    $desktopShortcut.WorkingDirectory = $releaseDirectory
    $desktopShortcut.IconLocation = Join-Path $releaseDirectory "Chile.exe"
    $desktopShortcut.Save()
  }

  $uninstallKey = "HKCU:\Software\Microsoft\Windows\CurrentVersion\Uninstall\Chile"
  New-Item -Path $uninstallKey -Force | Out-Null
  $uninstallCommand = "`"$PSHOME\powershell.exe`" -NoProfile -ExecutionPolicy Bypass -STA -File `"$installDirectory\Uninstall-Chile.ps1`""
  New-ItemProperty -Path $uninstallKey -Name "DisplayName" -Value "Chile" -PropertyType String -Force | Out-Null
  New-ItemProperty -Path $uninstallKey -Name "DisplayVersion" -Value "0.2.1" -PropertyType String -Force | Out-Null
  New-ItemProperty -Path $uninstallKey -Name "Publisher" -Value "Chile" -PropertyType String -Force | Out-Null
  New-ItemProperty -Path $uninstallKey -Name "InstallLocation" -Value $installDirectory -PropertyType String -Force | Out-Null
  New-ItemProperty -Path $uninstallKey -Name "DisplayIcon" -Value (Join-Path $releaseDirectory "Chile.exe") -PropertyType String -Force | Out-Null
  New-ItemProperty -Path $uninstallKey -Name "UninstallString" -Value $uninstallCommand -PropertyType String -Force | Out-Null
  New-ItemProperty -Path $uninstallKey -Name "NoModify" -Value 1 -PropertyType DWord -Force | Out-Null
  New-ItemProperty -Path $uninstallKey -Name "NoRepair" -Value 1 -PropertyType DWord -Force | Out-Null

  $launchAnswer = [System.Windows.Forms.MessageBox]::Show(
    "Chile was installed. Launch it now?",
    "Chile Setup",
    [System.Windows.Forms.MessageBoxButtons]::YesNo,
    [System.Windows.Forms.MessageBoxIcon]::Information
  )
  if ($launchAnswer -eq [System.Windows.Forms.DialogResult]::Yes) {
    Start-Process -FilePath (Join-Path $releaseDirectory "Chile.exe") -WorkingDirectory $releaseDirectory
  }
}
catch {
  [System.Windows.Forms.MessageBox]::Show(
    $_.Exception.Message,
    "Chile Setup Error",
    [System.Windows.Forms.MessageBoxButtons]::OK,
    [System.Windows.Forms.MessageBoxIcon]::Error
  ) | Out-Null
  exit 1
}
finally {
  if (Test-Path -LiteralPath $temporaryDirectory) {
    Remove-Item -LiteralPath $temporaryDirectory -Recurse -Force
  }
}
