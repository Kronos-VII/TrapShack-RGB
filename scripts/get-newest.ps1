# TrapShack RGB build helper: brings the folder to the newest version on GitHub
# first, so a change that was merged there is never left out of a build. It only
# ever moves the folder forward. Anything changed on this PC is kept, and where
# that is in the way the build goes on with what the folder has.

$env:GIT_TERMINAL_PROMPT = '0'      # never waits for a sign-in nobody sees
$env:GCM_INTERACTIVE     = 'never'
$env:PATH               += ";$env:ProgramFiles\Git\cmd"
Set-Location -LiteralPath (Split-Path -Parent $PSScriptRoot)

function Stop-Here([string]$why) {
    Write-Output "[!] Building what is in this folder: $why"
    exit 0
}

if(-not (Get-Command git -ErrorAction SilentlyContinue)) { Stop-Here "Git isn't installed, so GitHub couldn't be asked for a newer version." }
if((git symbolic-ref --short -q HEAD 2>$null) -ne 'main')  { Stop-Here "it isn't on the main version." }

git -c http.lowSpeedLimit=1000 -c http.lowSpeedTime=20 fetch -q origin main 2>$null
if($LASTEXITCODE -ne 0) { Stop-Here "GitHub couldn't be reached. If you merged something, check your internet connection and run this again." }

$newer = [int](git rev-list --count HEAD..FETCH_HEAD 2>$null)
$mine  = [int](git rev-list --count FETCH_HEAD..HEAD 2>$null)

if($newer -eq 0) {
    Write-Output "[OK] This folder has the newest version."
    exit 0
}
if($mine -gt 0) { Stop-Here 'it has changes that were never sent, and GitHub has newer ones. Run "2 - Push my changes.bat" to bring them together, then run this again.' }

git merge -q --ff-only FETCH_HEAD 2>$null | Out-Null
if($LASTEXITCODE -ne 0) { Stop-Here 'files changed on this PC are also newer on GitHub. Run "2 - Push my changes.bat" to bring them together, then run this again.' }

Write-Output "[OK] Got the newest version from GitHub."
exit 0
