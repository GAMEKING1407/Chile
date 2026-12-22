$buildDir = ".\cef_binary_158.0.3+g8c29be2+chromium-158.0.8127.18_windows64\build"

# 1. Load Visual Studio C++ & Windows SDK environment variables if not already loaded
if (-not $env:LIB -or ($env:LIB -notmatch "Windows Kits")) {
    $vsDevShell = "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\Common7\Tools\Launch-VsDevShell.ps1"
    if (Test-Path $vsDevShell) {
        & $vsDevShell -Arch amd64 -SkipAutomaticLocation | Out-Null
    }
}

# 2. Kill any running instance (bootstrap.exe or Chile.exe)
Stop-Process -Name "Chile", "bootstrap" -Force -ErrorAction SilentlyContinue

# 3. Build both the DLL and the bootstrap executable
cmake --build $buildDir --config Release --target Chile bootstrap

# 4. Launch the app if the build succeeded
if ($LASTEXITCODE -eq 0) {
    $releaseDir = "$buildDir\tests\cefsimple\Release"
    $exe = Get-ChildItem -Path $releaseDir -Filter "*.exe" | Where-Object { $_.Name -in "Chile.exe", "bootstrap.exe" } | Select-Object -First 1
    if ($exe) {
        Start-Process $exe.FullName -WorkingDirectory $exe.DirectoryName
    } else {
        Write-Error "Build succeeded, but no executable was found in $releaseDir"
    }
}
