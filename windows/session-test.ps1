# Use only disposable processes in the Windows Actions desktop session.
param([ValidateSet('notepad','browser')][string]$Target)
$ErrorActionPreference = 'Stop'
if ($env:GITHUB_ACTIONS -ne 'true') { throw 'CI test only' }
if ($Target -eq 'notepad') {
    $app = Start-Process "$env:WINDIR\System32\notepad.exe" -PassThru
} else {
    $profileDir = "$env:RUNNER_TEMP\PepeQA-$([guid]::NewGuid())"
    $page = ([uri](Resolve-Path .\windows\test-page.html).Path).AbsoluteUri
    $app = Start-Process "$env:ProgramFiles\Google\Chrome\Application\chrome.exe" -ArgumentList @(
        "--user-data-dir=`"$profileDir`"", '--no-first-run', '--no-default-browser-check',
        '--disable-background-networking', '--disable-sync', "--app=$page"
    ) -PassThru
}
try {
    & .\target\session-test.exe $app.Id $Target
    if ($LASTEXITCODE) { throw "$Target text delivery failed ($LASTEXITCODE)" }
} finally {
    if (!$app.HasExited) { $app.Kill() }
}
