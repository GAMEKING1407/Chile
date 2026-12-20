$ErrorActionPreference = "Stop"
Add-Type -AssemblyName System.Windows.Forms

$answer = [System.Windows.Forms.MessageBox]::Show(
  "Uninstall Chile for this Windows user?",
  "Uninstall Chile",
  [System.Windows.Forms.MessageBoxButtons]::YesNo,
  [System.Windows.Forms.MessageBoxIcon]::Question
)
if ($answer -ne [System.Windows.Forms.DialogResult]::Yes) {
  exit 0
}

$installDirectory = $PSScriptRoot
$startMenuDirectory = Join-Path $env:APPDATA "Microsoft\Windows\Start Menu\Programs\Chile"
$desktopShortcut = Join-Path ([Environment]::GetFolderPath("Desktop")) "Chile.lnk"
$uninstallKey = "HKCU:\Software\Microsoft\Windows\CurrentVersion\Uninstall\Chile"

if (Test-Path -LiteralPath $startMenuDirectory) {
  Remove-Item -LiteralPath $startMenuDirectory -Recurse -Force
}
if (Test-Path -LiteralPath $desktopShortcut) {
  Remove-Item -LiteralPath $desktopShortcut -Force
}
if (Test-Path -LiteralPath $uninstallKey) {
  Remove-Item -LiteralPath $uninstallKey -Recurse -Force
}

$quotedInstallDirectory = "'" + $installDirectory.Replace("'", "''") + "'"
$cleanupCommand = "Start-Sleep -Seconds 3; Remove-Item -LiteralPath $quotedInstallDirectory -Recurse -Force"
$encodedCommand = [Convert]::ToBase64String([Text.Encoding]::Unicode.GetBytes($cleanupCommand))
Set-Location $env:TEMP
Start-Process -FilePath (Join-Path $PSHOME "powershell.exe") `
  -ArgumentList "-NoProfile -WindowStyle Hidden -EncodedCommand $encodedCommand" `
  -WindowStyle Hidden

[System.Windows.Forms.MessageBox]::Show(
  "Chile is being removed.",
  "Uninstall Chile",
  [System.Windows.Forms.MessageBoxButtons]::OK,
  [System.Windows.Forms.MessageBoxIcon]::Information
) | Out-Null
