$ErrorActionPreference = 'Stop'
$root = Split-Path $PSScriptRoot -Parent
Set-Location $root
function Invoke-SounceProcess([string]$File, [string[]]$Options) {
    $process = Start-Process -FilePath $File -ArgumentList $Options -PassThru -NoNewWindow
    if (!$process.WaitForExit(180000)) { $process.Kill(); throw "Timeout running $File" }
    if ($process.ExitCode -ne 0) {
        if (Test-Path sounce-failure.log) { Get-Content sounce-failure.log }
        throw "$File exited with $($process.ExitCode)"
    }
}
$stem = 'Sounce-0.1.0-Windows-x64'
$bin = "$root\build\Sounce_artefacts\Release\Sounce.exe"
$juce = "$root\build\_deps\juce-src"
if (!(Test-Path $bin)) { throw "Missing Release binary" }
New-Item -Type Directory -Force stage, out, evidence, stage\Notices | Out-Null
Copy-Item $bin, 'LICENSE', 'README.md', 'THIRD_PARTY_NOTICES.md' -Destination stage
Copy-Item docs stage -Recurse -Force
Copy-Item "$juce\LICENSE.md", "$juce\JUCE.spdx.json" -Destination stage\Notices
Copy-Item "$juce\modules\juce_audio_processors_headless\format_types\VST3_SDK\LICENSE.txt" stage\Notices\VST3.txt
# Include the original JUCE dependency notices verbatim with the executable.
Get-ChildItem "$juce\modules" -File -Recurse | Where-Object {
    $_.Name -match '^(LICENSE|LICENCE|COPYING|NOTICE|COPYRIGHT)([._-].*)?$'
} | ForEach-Object {
    $relative = [IO.Path]::GetRelativePath($juce, $_.FullName)
    $dest = Join-Path "$root\stage\Notices" $relative
    New-Item -ItemType Directory -Force (Split-Path $dest) | Out-Null
    Copy-Item $_.FullName -Destination $dest
}
Push-Location evidence
Invoke-SounceProcess $bin @('--screenshots')
Invoke-SounceProcess $bin @('--benchmark')
if (!(Test-Path 'Sounce-0.png') -or !(Test-Path 'benchmark.csv')) { throw 'Missing verification output' }
Get-Content benchmark.csv
Pop-Location
Compress-Archive -Path stage\* -DestinationPath "out\$stem-Portable.zip" -Force
$compiler = "${env:ProgramFiles(x86)}\Inno Setup 6\ISCC.exe"
if (!(Test-Path $compiler)) { $compiler = (Get-Command iscc.exe -ErrorAction Stop).Source }
& $compiler packaging\Sounce.iss
if ($LASTEXITCODE) { throw 'Installer compiler failed' }
$target = Join-Path $env:TEMP ('Sounce-' + [guid]::NewGuid())
Invoke-SounceProcess "$root\out\$stem-Setup.exe" @('/VERYSILENT','/SUPPRESSMSGBOXES','/NORESTART',"/DIR=`"$target`"")
if ((Get-FileHash "$target\Sounce.exe").Hash -ne (Get-FileHash $bin).Hash) { throw 'Installed binary mismatch' }
Invoke-SounceProcess "$target\Sounce.exe" @('--smoke')
Invoke-SounceProcess "$target\Sounce.exe" @('--self-test')
Invoke-SounceProcess "$target\unins000.exe" @('/VERYSILENT','/SUPPRESSMSGBOXES','/NORESTART')
if (Test-Path "$target\Sounce.exe") { throw 'Uninstall failed' }
$portable = "$target-portable"
Expand-Archive "out\$stem-Portable.zip" -DestinationPath $portable
Invoke-SounceProcess "$portable\Sounce.exe" @('--smoke')
git archive --format=zip --output=out/Sounce-0.1.0-source.zip HEAD
if ($LASTEXITCODE) { throw 'Project archive failed' }
tar.exe -czf out/JUCE-9.0.7-source.tar.gz -C build/_deps juce-src
if ($LASTEXITCODE) { throw 'Dependency archive failed' }
Copy-Item evidence\benchmark.csv out\Windows-benchmark.csv
$hashes = Get-ChildItem out -File | Where-Object { $_.Name -ne 'SHA256SUMS.txt' } | Sort-Object Name | ForEach-Object {
    $digest = (Get-FileHash -Algorithm SHA256 $_.FullName).Hash.ToLowerInvariant()
    "$digest  $($_.Name)"
}
[IO.File]::WriteAllText("$root\out\SHA256SUMS.txt", ($hashes -join "`n") + "`n", [Text.Encoding]::ASCII)
Get-Content out\SHA256SUMS.txt
