# TrapShack RGB build helper: files a running copy of the app (or the
# background service) keeps open can't be overwritten, so the build would
# fail. Windows does allow renaming a file that's in use, so any locked
# program file is moved aside as "<name>.<n>.old" (the running copy keeps
# working) and the build writes a fresh one. Leftovers from earlier builds
# are deleted once nothing uses them.

$ErrorActionPreference = 'SilentlyContinue'
$moved = 0

foreach($dir in @('release', 'dist\TrapShack RGB')) {
    if(-not (Test-Path $dir)) { continue }

    # Old copies that are free now
    Get-ChildItem -Path $dir -Recurse -File -Filter '*.old' | ForEach-Object { Remove-Item $_.FullName -Force }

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
