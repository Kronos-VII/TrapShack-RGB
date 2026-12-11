# TrapShack RGB build helper: a running copy of the app, its fan engine or the
# background service keeps its files locked, so the build could not replace
# them. This closes the app if it runs from this folder. Anything still locked
# is moved aside as "<name>.<n>.old": Windows allows renaming a file that's in
# use, the running copy keeps working, and the build writes a fresh one.
# Leftovers from earlier builds are deleted once nothing uses them.

$root    = Split-Path -Parent $PSScriptRoot
$folders = @((Join-Path $root 'release'), (Join-Path $root 'dist\TrapShack RGB'))
$service = (Get-CimInstance Win32_Service -Filter "Name='TrapShackRGB'" -ErrorAction SilentlyContinue).ProcessId

function Get-RunningHere([string[]]$names) {
    Get-Process -Name $names -ErrorAction SilentlyContinue | Where-Object {
        $path = $_.Path
        $path -and ($folders | Where-Object { $path.StartsWith("$_\", [StringComparison]::OrdinalIgnoreCase) })
    }
}

# The service is left alone, and so is the fan engine: closing that by force
# would leave the fans where they are. When its app goes it hands them back and
# closes by itself, which takes a moment
$app = @(Get-RunningHere 'TrapShack RGB', 'TrapShackRGB' | Where-Object { $_.Id -ne $service })
if($app.Count -gt 0) {
    $app | Stop-Process -Force -ErrorAction SilentlyContinue
    Write-Output '[OK] Closed TrapShack RGB running from this folder, so the build can replace it'
    for($i = 0; $i -lt 40 -and (Get-RunningHere 'TrapShackFans'); $i++) { Start-Sleep -Milliseconds 250 }
}

$moved = 0

foreach($dir in $folders) {
    if(-not (Test-Path $dir)) { continue }

    # Old copies that are free now
    Get-ChildItem -Path $dir -Recurse -File -Filter '*.old' | Remove-Item -Force -ErrorAction SilentlyContinue

    Get-ChildItem -Path $dir -Recurse -File -Include '*.exe', '*.dll', '*.pdb' | ForEach-Object {
        $file = $_.FullName
        try {
            $stream = [System.IO.File]::Open($file, 'Open', 'ReadWrite', 'None')
            $stream.Close()
        } catch {
            $target = $file + '.' + [DateTime]::Now.Ticks + '.old'
            try {
                [System.IO.File]::Move($file, $target)
                $moved++
            } catch {
                Write-Output ("[WARN] In use and could not be moved aside: " + $file)
            }
        }
    }
}

if($moved -gt 0) {
    Write-Output ("[OK] Moved aside $moved file(s) a running TrapShack RGB was using, so the build can replace them")
}
exit 0
