# setup.ps1 [USER@SERVER]: from a Windows computer with Darkspore, sets up a Phylum server on another one that you can reach with SSH. It looks for
# what is needed, asks before it installs something, copies the game's data over and starts everything. Run it again for a new version.
# On the server, setup.sh goes on. Start this one with setup.cmd.
param([string]$Server)
$ErrorActionPreference = 'Stop'
Set-Location $PSScriptRoot

$Pack = 'phylum-game-data.tar.gz'
$Releases = 'https://github.com/IgnjatRadojicic/Phylum/releases'
$Phylum = Join-Path $env:LOCALAPPDATA 'PhylumLauncher\current\Phylum.exe'
$Known = Join-Path $PSScriptRoot 'set-up-before.txt'

function Stop-Here([string]$Text) { Write-Host "`n$Text" -ForegroundColor Yellow; exit 1 }
function Show-Found([string]$What, [string]$Text) { Write-Host ('  {0,-10} {1}' -f $What, $Text) }
function Confirm-Step([string]$Question) {
    while ($true) {
        $answer = Read-Host "$Question [yes]"
        if ($answer -match '^(y|yes|)$') { return $true }
        if ($answer -match '^(n|no)$') { return $false }
    }
}

Write-Host 'Looking for what this computer needs'
if (-not (Get-Command ssh -ErrorAction SilentlyContinue) -or -not (Get-Command scp -ErrorAction SilentlyContinue)) {
    Show-Found 'SSH' 'is not installed'
    if (-not (Confirm-Step '  Install it now? It is a part of Windows, and Windows asks for your permission')) { Stop-Here 'Without SSH this computer cannot reach the server.' }
    Start-Process powershell -Verb RunAs -Wait -ArgumentList '-NoProfile', '-Command', 'Add-WindowsCapability -Online -Name OpenSSH.Client~~~~0.0.1.0'
    $env:Path += ";$env:WINDIR\System32\OpenSSH"
    if (-not (Get-Command ssh -ErrorAction SilentlyContinue)) { Stop-Here 'That did not work. Look in the settings of Windows under "Optional features" for "OpenSSH Client".' }
}
Show-Found 'SSH' 'is there'

if (-not (Test-Path $Phylum)) {
    Show-Found 'Phylum' 'is not installed'
    if (-not (Confirm-Step '  Download and install it now? It reads what the server needs out of the game')) { Stop-Here 'Nothing was changed.' }
    $setup = Join-Path $env:TEMP 'PhylumLauncher-win-Setup.exe'
    [Net.ServicePointManager]::SecurityProtocol = [Net.SecurityProtocolType]::Tls12
    $ProgressPreference = 'SilentlyContinue'  # Showing it makes the download many times slower
    try { Invoke-WebRequest "$Releases/download/v$((Get-Content VERSION -Raw).Trim())/PhylumLauncher-win-Setup.exe" -OutFile $setup -UseBasicParsing } catch { Stop-Here "That did not work: $Releases" }
    Start-Process $setup -Wait
    if (-not (Test-Path $Phylum)) { Stop-Here "Phylum was not installed. Get it here: $Releases" }
    Write-Host '  Close the window of Phylum if it has opened. This goes on by itself after that.'
}
Show-Found 'Phylum' $Phylum

while (-not $Server) { $Server = (Read-Host "`nHow do you sign in to the server? Such as root@203.0.113.7").Trim() }
if ($Server -notmatch '^([A-Za-z0-9._-]+@)?[A-Za-z0-9][A-Za-z0-9.:-]*$') { Stop-Here 'It has to look like this: NAME@ADDRESS' }

# The data goes there once. A new version of the server needs only its own few files
$isNew = -not ((Test-Path $Known) -and ((Get-Content $Known) -contains $Server))
if ($isNew -and -not (Test-Path $Pack)) {
    Write-Host "`nReading what the server needs out of the game. That takes up to a minute"
    $hasAsked = $false
    while ($true) {
        # Phylum has no text window, so all that comes back is a number
        $run = Start-Process $Phylum -ArgumentList '--server-files', ('"{0}"' -f (Join-Path $PSScriptRoot $Pack)) -Wait -PassThru
        if ($run.ExitCode -eq 5) { Read-Host 'Phylum is open. Close it, then press Enter'; continue }
        if ($run.ExitCode -ne 2) { break }
        if (-not $hasAsked) {
            Show-Found 'Darkspore' 'is not installed'
            if (-not (Confirm-Step '  Get it from Steam now? The demo is free and has the whole game, about 6 GB')) { Stop-Here 'If you have it in another folder: open Phylum once, show it the folder, and run this again.' }
            try { Start-Process 'steam://install/102830' } catch { Stop-Here 'Steam is not installed: https://store.steampowered.com/about' }
            Write-Host '  Click "Install" in Steam. This goes on by itself once it is there.'
            $hasAsked = $true
        }
        Start-Sleep -Seconds 15
    }
    switch ($run.ExitCode) {
        0 { if (-not (Test-Path $Pack)) { Stop-Here "This Phylum is too old for it. Open it, let it update itself, and run this again." } }
        3 { Stop-Here 'One of the files of Darkspore is damaged. In Steam: right-click it, "Properties", "Installed Files", "Verify integrity of game files".' }
        4 { Stop-Here 'The file could not be written. Is the disk full?' }
        default { Stop-Here "Phylum could not do it (number $($run.ExitCode)). Report it with the logs: Phylum, Settings, `"Save logs`"." }
    }
}

# In one go, or SSH would ask for the password for each file
$stage = Join-Path ([IO.Path]::GetTempPath()) ([IO.Path]::GetRandomFileName())
$folder = Join-Path $stage 'phylum-server'
New-Item -ItemType Directory $folder | Out-Null
try {
    Copy-Item setup.sh, compose.yaml, Caddyfile, README.txt, LICENSE, LICENSES.md, VERSION $folder
    # Under another name until it is whole: a line that breaks must not leave half of it as the right one
    if ($isNew) { Copy-Item $Pack (Join-Path $folder "$Pack.part") }
    Write-Host "`nCopying to $Server. The first time, SSH asks whether you trust this computer: answer `"yes`"."
    Write-Host 'It asks for the password of the server twice, once for the copy and once to start it. The password goes to SSH alone.'
    & scp -r $folder "${Server}:"
    if ($LASTEXITCODE -ne 0) { Stop-Here "That did not work. Can you sign in with this? ssh $Server" }
} finally {
    Remove-Item -Recurse -Force $stage
}
Write-Host "`nFrom here on, this is $Server"
& ssh -t $Server "cd phylum-server && { [ ! -f $Pack.part ] || mv $Pack.part $Pack; } && bash setup.sh --here"
if ($LASTEXITCODE -eq 0 -and $isNew) { Add-Content $Known $Server }
