# Usage: .\install.ps1 [-Source]
param([switch]$Source)
& {
    $ErrorActionPreference = 'Stop'
    $ProgressPreference = 'SilentlyContinue'
    $version = '1.5.4'
    $repo = 'https://github.com/viamindev/pepekey'
    $base = "$repo/releases/download/v$version"
    function Show-Step($Number,$Text) {
        Write-Host "  $Number/4   " -ForegroundColor Green -NoNewline
        Write-Host $Text
    }
    Write-Host ''
    Write-Host '  (o_o)  PepeKey   ' -ForegroundColor Green -NoNewline
    Write-Host "v$version  /  Windows x64" -ForegroundColor DarkGray
    Write-Host ''
    Show-Step 1 'Checking your system'
    if (![Environment]::Is64BitOperatingSystem) { throw 'Windows x64 is required.' }
    if (Get-Process PepeKey -ErrorAction SilentlyContinue) { throw 'Quit PepeKey from the tray first.' }
    $tmp = Join-Path ([IO.Path]::GetTempPath()) ([guid]::NewGuid().ToString())
    New-Item -ItemType Directory -Path $tmp | Out-Null
    try {
        if ($Source) {
            Show-Step 2 "Fetching source  /  v$version"
            git clone -q --depth 1 --branch "v$version" "$repo.git" "$tmp\source"
            if ($LASTEXITCODE) { throw 'Could not download the source.' }
            Show-Step 3 'Compiling locally  /  Rust + Win32'
            & "$tmp\source\windows\build.ps1"
            Show-Step 4 'Installing a local build'
            $folder = Join-Path $env:LOCALAPPDATA 'Programs\PepeKey-Source'
            New-Item -ItemType Directory -Force $folder | Out-Null
            Copy-Item "$tmp\source\target\portable\PepeKey\*" $folder -Recurse -Force
            $link = (New-Object -ComObject WScript.Shell).CreateShortcut((Join-Path ([Environment]::GetFolderPath('Programs')) 'PepeKey (Source).lnk'))
            $link.TargetPath = "$folder\PepeKey.exe"
            $link.Save()
        } else {
            $file = "PepeKey-$version-windows-x64-setup.exe"
            Show-Step 2 "Downloading  /  $file"
            curl.exe -q --proto '=https' -fL --retry 2 --progress-bar "$base/$file" -o "$tmp\$file"
            if ($LASTEXITCODE) { throw 'Download failed.' }
            Show-Step 3 'Verifying SHA-256'
            $sum = curl.exe -q --proto '=https' -fsSL --retry 2 "$base/$file.sha256"
            if ($LASTEXITCODE -or !$sum -or ($sum -split '\s+')[0] -ne (Get-FileHash "$tmp\$file").Hash) {
                throw 'Checksum mismatch. Nothing installed.'
            }
            Show-Step 4 'Installing for your account'
            $result = Start-Process "$tmp\$file" -ArgumentList '/S' -Wait -PassThru
            if ($result.ExitCode -ne 0) { throw "Setup failed ($($result.ExitCode))." }
            $folder = Join-Path $env:LOCALAPPDATA 'Programs\PepeKey'
        }
        if (!(Test-Path "$folder\PepeKey.exe")) { throw 'Installation incomplete.' }
        Write-Host "`n  OK    PepeKey installed" -ForegroundColor Green
        Write-Host "        Ctrl + Alt + Space  /  start and stop`n" -ForegroundColor DarkGray
        if ($env:PEPEKEY_NO_LAUNCH -ne '1') { Start-Process "$folder\PepeKey.exe" }
    } finally { Remove-Item -LiteralPath $tmp -Recurse -Force }
}
