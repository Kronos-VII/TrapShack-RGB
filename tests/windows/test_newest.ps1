#-----------------------------------------------------------------------------#
# TrapShack RGB - the build gets the newest version from GitHub first         #
#                                                                             #
#   A pretend GitHub in a folder. What was changed on this PC always stays.   #
#-----------------------------------------------------------------------------#
$root   = Split-Path -Parent (Split-Path -Parent $PSScriptRoot)
$place  = Join-Path ([IO.Path]::GetTempPath()) "TrapShack newest test"
$github = Join-Path $place "github"
$folder = Join-Path $place "my folder"
$build  = "6 - Build on this PC.bat"
$failed = 0

function Assert-That([bool]$ok, [string]$what) {
    Write-Host $(if ($ok) { "PASS $what" } else { $script:failed++; "FAIL $what" })
}
function Invoke-Git([string]$where) {
    & git -C $where -c user.name=Test -c user.email=test@localhost -c core.autocrlf=false @args 2>&1 | Out-Null
}
function Set-Text([string]$path, [string]$text) { [IO.File]::WriteAllText($path, $text) }
function Get-Text([string]$name) { [IO.File]::ReadAllText((Join-Path $folder $name)) }
function Publish-Change([string]$name, [string]$text) {
    Set-Text (Join-Path $github $name) $text
    Invoke-Git $github add -A
    Invoke-Git $github commit -m $name
}
function Get-Newest { (& powershell -NoProfile -ExecutionPolicy Bypass -File "$folder\scripts\get-newest.ps1") -join "`n" }

Remove-Item -LiteralPath $place -Recurse -Force -ErrorAction SilentlyContinue
[IO.Directory]::CreateDirectory("$github\scripts") | Out-Null
Invoke-Git $github init -b main
[IO.File]::Copy("$root\scripts\get-newest.ps1", "$github\scripts\get-newest.ps1")
[IO.File]::Copy("$root\$build", "$github\$build")
Publish-Change "app.txt" "one"
Publish-Change "other.txt" "one"
Invoke-Git $place clone $github $folder

try {
    $said = Get-Newest
    Assert-That ($said -match "\[OK\].*newest") "says so when the folder is the newest ($said)"

    Publish-Change "app.txt" "two"
    Set-Text "$folder\other.txt" "mine"
    $said = Get-Newest
    Assert-That ((Get-Text "app.txt") -eq "two" -and $said -match "\[OK\]") "a merged change is there before the build ($said)"
    Assert-That ((Get-Text "other.txt") -eq "mine") "a file changed on this PC stays as it is"

    Publish-Change "other.txt" "three"
    $said = Get-Newest
    Assert-That ((Get-Text "other.txt") -eq "mine" -and $said -match "\[!\]") "also when GitHub has a newer one, and it is told ($said)"
    Invoke-Git $folder checkout -- other.txt

    Invoke-Git $folder checkout -b trying
    $said = Get-Newest
    Assert-That ((Get-Text "other.txt") -eq "one" -and $said -match "\[!\]") "another branch is left alone ($said)"
    Invoke-Git $folder checkout main

    # The script that is running is itself replaced by a newer one: that one builds
    Publish-Change $build "@echo %*> ran.txt`r`n"
    & cmd /c "`"$folder\$build`" --quiet" | Out-Null
    Assert-That ([IO.File]::Exists("$folder\ran.txt") -and (Get-Text "ran.txt") -match "--updated --quiet") "the newest build script is the one that builds"

    Set-Text "$folder\app.txt" "four"
    Invoke-Git $folder commit -am mine
    Publish-Change "other.txt" "four"
    $said = Get-Newest
    Assert-That ((Get-Text "app.txt") -eq "four" -and (Get-Text "other.txt") -eq "three" -and $said -match "\[!\]") "changes saved here but not sent are kept ($said)"

    Invoke-Git $folder remote set-url origin "$place\nowhere"
    $said = Get-Newest
    Assert-That ($LASTEXITCODE -eq 0 -and $said -match "\[!\]") "without GitHub it builds what is there ($said)"
}
finally {
    Remove-Item -LiteralPath $place -Recurse -Force -ErrorAction SilentlyContinue
}

if ($failed) { throw "The tests of getting the newest version failed" }
