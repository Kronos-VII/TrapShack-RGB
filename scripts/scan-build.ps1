#-----------------------------------------------------------------------------#
# scan-build.ps1                                                              #
#                                                                             #
#   Asks Microsoft Defender whether it would remove this build, before        #
#   anybody else gets it. Nothing is deleted, and folders Defender was told   #
#   to ignore on this PC are checked all the same.                            #
#                                                                             #
#   Exit code: 0 nothing found, 1 Defender would remove it, 2 could not check #
#-----------------------------------------------------------------------------#
param(
    [Parameter(Mandatory)][string]$Folder,
    [string]$Scanner
)

$ErrorActionPreference = "Stop"

if (-not $Scanner) {
    # Windows keeps updated copies next to the one it came with: newest first
    $candidates = @(Get-ChildItem "$env:ProgramData\Microsoft\Windows Defender\Platform\*\MpCmdRun.exe" -ErrorAction SilentlyContinue |
                    Sort-Object LastWriteTime -Descending | ForEach-Object FullName)
    $candidates += "$env:ProgramFiles\Windows Defender\MpCmdRun.exe"
    $Scanner = $candidates | Where-Object { Test-Path $_ } | Select-Object -First 1
}

if (-not $Scanner) {
    Write-Host "[WARN] Microsoft Defender isn't on this PC, so the build was not checked."
    exit 2
}

$result = 0

foreach ($name in "TrapShack-RGB-Setup.exe", "TrapShack RGB\TrapShack RGB.exe", "TrapShack RGB\fans\TrapShackFans.exe") {
    $file = Join-Path $Folder $name

    if (-not (Test-Path -LiteralPath $file)) {
        Write-Host "[X] $name is missing. Defender may have removed it already."
        exit 1
    }

    $path   = (Resolve-Path -LiteralPath $file).ProviderPath
    $output = & $Scanner -Scan -ScanType 3 -File $path -DisableRemediation | Out-String
    $code   = $LASTEXITCODE

    if ($code -eq 0) {
        Write-Host "[OK] Defender found nothing in $name"
    }
    elseif ($output -match 'Threat\s*:\s*(.+)') {
        Write-Host "[X] Defender would remove ${name}: $($Matches[1].Trim())"
        $result = 1
    }
    else {
        Write-Host "[WARN] Defender could not check $name (code $code)."
        if ($result -eq 0) { $result = 2 }
    }
}

exit $result
