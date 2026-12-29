# Synthetic input only. Write raw PCM in the same format as waveIn.
$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName System.Speech
$voice = New-Object System.Speech.Synthesis.SpeechSynthesizer
$format = [System.Speech.AudioFormat.SpeechAudioFormatInfo]::new(
    16000,
    [System.Speech.AudioFormat.AudioBitsPerSample]::Sixteen,
    [System.Speech.AudioFormat.AudioChannel]::Mono)
function Get-Speech([string]$line) {
    $stream = New-Object System.IO.MemoryStream
    try {
        $voice.SetOutputToAudioStream($stream, $format)
        $voice.Speak($line)
        $voice.SetOutputToNull()
        return ,$stream.ToArray()
    } finally { $stream.Dispose() }
}
try {
    Write-Host "Synthetic voice $($voice.Voice.Name)"
    $first = Get-Speech 'Hello, this is a test of speech recognition on my computer.'
    $middle = Get-Speech 'Please call me tomorrow after lunch.'
    $last = Get-Speech 'This is the final sentence. Green apple.'
    if (!$first.Length -or !$middle.Length -or !$last.Length) { throw 'Empty speech fixture' }
} finally { $voice.Dispose() }
$file = [IO.File]::Create("$PWD\target\fixture.pcm")
try {
    $file.Write($first,0,$first.Length)
    $file.Write((New-Object byte[] 12800),0,12800)
    $file.Write($middle,0,$middle.Length)
    $file.Write((New-Object byte[] 64000),0,64000)
    Set-Content -Path "$PWD\target\last-phrase.txt" -Value $file.Position -Encoding ASCII
    $file.Write($last,0,$last.Length)
    $file.Write((New-Object byte[] 48000),0,48000)
} finally { $file.Dispose() }
