# Usage: .\install.ps1 [-Source]
param([switch]$Source, [switch]$BuildOnly, [switch]$DesktopTest)
& {
    $ErrorActionPreference = 'Stop'
    $ProgressPreference = 'SilentlyContinue'
    function Build-Portable([string]$Root) {
        Push-Location $Root
        $previousPath = $env:Path
        try {
            function Invoke-Tool([string]$Tool, [string[]]$Arguments) {
                & $Tool @Arguments
                if ($LASTEXITCODE) { throw "$Tool exited with $LASTEXITCODE" }
            }
            function Get-VerifiedFile($Url, $Path, $Hash) {
                if (!(Test-Path $Path) -or (Get-FileHash $Path).Hash -ne $Hash) {
                    Invoke-Tool curl.exe @('-q','-fsSL','--proto','=https','--retry','2','-o',$Path,$Url)
                }
                if ((Get-FileHash $Path).Hash -ne $Hash) { throw "Checksum mismatch for $Path" }
            }
            if (!(Get-Command rustup -ErrorAction SilentlyContinue)) { throw 'Install Rust from https://rustup.rs first.' }
            $triple = 'x86_64-pc-windows-gnu'
            $cc = 'x86_64-w64-mingw32-clang.exe'
            $rc = 'x86_64-w64-mingw32-windres.exe'
            $out = Join-Path $PWD 'target\portable\PepeKey'
            New-Item -ItemType Directory -Force "$out\models" | Out-Null
            if (!(Get-Command $cc -ErrorAction SilentlyContinue) -or !(Get-Command $rc -ErrorAction SilentlyContinue)) {
                $tools = 'llvm-mingw-20261215-ucrt-x86_64'
                Get-VerifiedFile "https://github.com/mstorsjo/llvm-mingw/releases/download/20261215/$tools.zip" "target\$tools.zip" '3a8a99a53ba23f48e8f9c41214e3170a97aeb1b0b7d9dd2eb4e2c514669a2797'
                Invoke-Tool tar.exe @('-xf',"target\$tools.zip",'-C','target')
                $env:Path = "$PWD\target\$tools\bin;$env:Path"
            }
            Get-Content models.sha256 | ForEach-Object {
                $hash, $file = $_ -split '\s+'
                Get-VerifiedFile "https://raw.githubusercontent.com/dkaraush/tinyasr/39021c5372df3d311c9968583c60331e03ab097b/models/$file" "$out\models\$file" $hash
            }
            Invoke-Tool rustup @('target','add',$triple)
            Invoke-Tool cargo @('build','--locked','--release','--target',$triple)
            Push-Location windows
            try { Invoke-Tool $rc @('app.rc','-O','coff','-o','../target/icon.o') }
            finally { Pop-Location }
            $libs = @('target/icon.o',"target/$triple/release/libpepekey.a",'-lwinmm','-lshell32','-loleaut32','-lgdi32','-lgdiplus','-lole32','-ladvapi32','-lkernel32','-lntdll','-luserenv','-lws2_32','-ldbghelp','-lsynchronization')
            Invoke-Tool $cc (@('-O2','-std=c11','-static','-s','-municode','-mwindows','windows/main.c','-o',"$out\PepeKey.exe") + $libs)
            Copy-Item LICENSE,LICENSE-nnnoiseless,NOTICE.md,THIRD-PARTY.txt -Destination $out
            Copy-Item docs/guide.md "$out\README.md"
            if ($DesktopTest) {
                Invoke-Tool $cc (@('-O2','-std=c11','-static','windows/desktop-test.c','-o','target/desktop-test.exe') + $libs)
                Invoke-Tool .\target\desktop-test.exe @('--controls')
                Invoke-Tool $cc (@('-O2','-std=c11','-static','windows/session-test.c','-o','target/session-test.exe') + $libs)
            }
        } finally {
            $env:Path = $previousPath
            Pop-Location
        }
    }
    if ($BuildOnly) {
        Build-Portable $PSScriptRoot
        return
    }
    $version = '1.5.7'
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
            Build-Portable "$tmp\source"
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
