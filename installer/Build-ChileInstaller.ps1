$scriptFile = ".\installer\Build-ChileInstaller.ps1"
$content = Get-Content -Path $scriptFile -Raw

$oldBlock = @'
    (Join-Path $env:ProgramFiles "Inno Setup 6\ISCC.exe"),
    (Join-Path $env:LOCALAPPDATA "Programs\Inno Setup 7\ISCC.exe"),
    (Join-Path $env:LOCALAPPDATA "Programs\Inno Setup 6\ISCC.exe")
  )
'@

$newBlock = @'
    (Join-Path $env:ProgramFiles "Inno Setup 6\ISCC.exe"),
    (Join-Path $env:LOCALAPPDATA "Programs\Inno Setup 7\ISCC.exe"),
    (Join-Path $env:LOCALAPPDATA "Programs\Inno Setup 6\ISCC.exe")
  )
'@

$content.Replace($oldBlock, $newBlock) | Set-Content -Path $scriptFile -NoNewline
