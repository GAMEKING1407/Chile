$buildDir = ".\cef_binary_158.0.3+g8c29be2+chromium-158.0.8127.18_windows64\build"

Stop-Process -Name "Chile" -Force -ErrorAction SilentlyContinue
cmake --build $buildDir --config Release --target Chile

if ($LASTEXITCODE -eq 0) {
    $exe = Get-ChildItem -Path $buildDir -Filter "Chile.exe" -Recurse | Select-Object -First 1
    if ($exe) {
        Start-Process $exe.FullName -WorkingDirectory $exe.DirectoryName
    } else {
        Write-Error "Build succeeded, but Chile.exe was not found in $buildDir"
    }
}
