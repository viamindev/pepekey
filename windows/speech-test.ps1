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
    $last = Get-Speech 'This is the final sentence. Green apple.'
    if (!$first.Length -or !$last.Length) { throw 'Empty speech fixture' }
} finally { $voice.Dispose() }
$file = [IO.File]::Create("$PWD\target\fixture.pcm")
try {
    $pause = New-Object byte[] 48000
    while ($file.Length -lt 720 * 32000) {
        $file.Write($first,0,$first.Length)
        $file.Write($pause,0,$pause.Length)
    }
    # The final words must also survive a long pause.
    $file.Write((New-Object byte[] 640000),0,640000)
    $file.Write($last,0,$last.Length)
    $file.Write((New-Object byte[] 128000),0,128000)
} finally { $file.Dispose() }
