# Build the portable app in a fresh directory, with no administrator access.
param([switch]$DesktopTest)
$ErrorActionPreference = 'Stop'
Push-Location (Split-Path $PSScriptRoot)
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
    }
} finally {
    $env:Path = $previousPath
    Pop-Location
}
