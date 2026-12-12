#-----------------------------------------------------------------------------#
# TrapShack RGB - cooler test report                                          #
#                                                                             #
#   Looks only: changes nothing on this PC. Lists the coolers and screens     #
#   TrapShack knows (ASUS Ryujin, Turzx), every COM port, whether Armoury     #
#   Crate is running, what the background service says about the coolers,    #
#   and the coolers part of its log. Saves it all to cooler-test.txt and      #
#   copies it, ready to paste to Claude.                                      #
#-----------------------------------------------------------------------------#
param([Parameter(Mandatory)][string]$Out)

$ErrorActionPreference = "Continue"
$lines = New-Object System.Collections.Generic.List[string]
function Say([string]$text = "") { $lines.Add($text) }
function Heading([string]$text) { Say ""; Say $text; Say ("-" * $text.Length) }

Say "TrapShack RGB cooler test  -  $(Get-Date -Format 'yyyy-MM-dd HH:mm')"
Say "Windows: $((Get-CimInstance Win32_OperatingSystem).Caption) $((Get-CimInstance Win32_OperatingSystem).BuildNumber)"

#-----------------------------------------------------------------------------#
# USB: the coolers and screens TrapShack knows                               #
#   0B05:1ADA 1BCB 1AA2 1ADE  ASUS ROG Ryujin family                         #
#   1CBE:0088                 Turzx 8.8" screen (newer revision)             #
#-----------------------------------------------------------------------------#
Heading "Coolers and screens plugged in (USB)"
$known = Get-PnpDevice -PresentOnly -ErrorAction SilentlyContinue |
         Where-Object { $_.InstanceId -match 'VID_0B05&PID_(1ADA|1BCB|1AA2|1ADE)' -or $_.InstanceId -match 'VID_1CBE' }
if ($known) {
    foreach ($d in $known | Sort-Object InstanceId) {
        $id = if ($d.InstanceId -match 'VID_([0-9A-F]{4})&PID_([0-9A-F]{4})') { "$($Matches[1]):$($Matches[2])" } else { "?" }
        Say ("  {0}  {1}  [{2}, {3}]  {4}" -f $id, $d.FriendlyName, $d.Class, $d.Status, $d.InstanceId)
    }
} else {
    Say "  None found. Check the cooler's USB cable goes to a motherboard USB header."
}

#-----------------------------------------------------------------------------#
# COM ports: the original Turzx screens show up as one                       #
#-----------------------------------------------------------------------------#
Heading "COM ports"
$ports = Get-PnpDevice -PresentOnly -Class Ports -ErrorAction SilentlyContinue
if ($ports) {
    foreach ($p in $ports | Sort-Object FriendlyName) {
        $id = if ($p.InstanceId -match 'VID_([0-9A-F]{4})&PID_([0-9A-F]{4})') { "USB $($Matches[1]):$($Matches[2])" } else { "not USB" }
        Say ("  {0}  [{1}, {2}]" -f $p.FriendlyName, $id, $p.Status)
    }
} else {
    Say "  None."
}

#-----------------------------------------------------------------------------#
# Armoury Crate                                                               #
#-----------------------------------------------------------------------------#
Heading "Armoury Crate"
$programs = Get-Process -ErrorAction SilentlyContinue | Where-Object { $_.ProcessName -match '^(ArmouryCrate|ArmourySocketServer|ArmourySwAgent|ArmouryHtmlDebugServer|ROGLive|LightingService|asus_framework)' }
if ($programs) {
    Say ("  Running: " + (($programs | Select-Object -ExpandProperty ProcessName -Unique) -join ", "))
} else {
    Say "  No Armoury Crate programs running."
}
foreach ($name in @("ArmouryCrateService", "ROG Live Service", "LightingService")) {
    $svc = Get-Service -Name $name -ErrorAction SilentlyContinue
    if ($svc) { Say ("  Service {0}: {1}, starts {2}" -f $name, $svc.Status, $svc.StartType) }
}

#-----------------------------------------------------------------------------#
# TrapShack's background service                                             #
#-----------------------------------------------------------------------------#
Heading "TrapShack background service"
$service = Get-CimInstance Win32_Service -Filter "Name='TrapShackRGB'" -ErrorAction SilentlyContinue
$folder  = $null
if ($service) {
    Say ("  {0}, starts {1}" -f $service.State, $service.StartMode)
    $exe = ($service.PathName -replace '^"([^"]+)".*$', '$1')
    $folder = Join-Path (Split-Path -Parent $exe) "service_config"
} else {
    Say "  Not installed. Turn on 'Restore lighting at startup' in TrapShack's Settings."
}

#-----------------------------------------------------------------------------#
# What the service says about each cooler (the same answer the app gets)     #
#-----------------------------------------------------------------------------#
Heading "Coolers the service sees"
$answer = $null
try {
    $pipe = New-Object System.IO.Pipes.NamedPipeClientStream(".", "TrapShackCoolers", [System.IO.Pipes.PipeDirection]::InOut)
    $pipe.Connect(3000)
    $pipe.ReadMode = [System.IO.Pipes.PipeTransmissionMode]::Message
    $request = [Text.Encoding]::UTF8.GetBytes('{"cmd":"list"}')
    $pipe.Write($request, 0, $request.Length)
    $buffer = New-Object byte[] 65536
    $text   = New-Object System.Text.StringBuilder
    do {
        $read = $pipe.Read($buffer, 0, $buffer.Length)
        [void]$text.Append([Text.Encoding]::UTF8.GetString($buffer, 0, $read))
    } while ($read -gt 0 -and -not $pipe.IsMessageComplete)
    $pipe.Dispose()
    $answer = $text.ToString() | ConvertFrom-Json
} catch {
    Say "  No answer from the service ($($_.Exception.Message))."
}
if ($answer -and $answer.coolers) {
    foreach ($c in $answer.coolers) {
        Say ("  {0}  [{1}]" -f $c.name, $c.key)
        Say ("    state {0}, {1}, firmware '{2}'" -f $c.state, $c.support, $c.firmware)
        $pause = if ($null -eq $c.pause_armoury) { "not in this version" } else { $c.pause_armoury }
        Say ("    control {0}, Armoury pause {1}, screen shows {2}" -f $c.control, $pause, $c.mode)
        if ($c.screen) { Say ("    screen {0}x{1}, ready {2}" -f $c.screen.width, $c.screen.height, $c.screen.available) }
        if ($c.reading) {
            $liquid = if ($null -eq $c.reading.coolant) { "?" } else { [math]::Round([double]$c.reading.coolant, 1) }
            Say ("    liquid {0} C, pump {1} RPM ({2}%), fan {3} RPM ({4}%)" -f $liquid, $c.reading.pump_rpm, $c.reading.pump_percent, $c.reading.fan_rpm, $c.reading.fan_percent)
        } else {
            Say "    no readings yet"
        }
    }
} elseif ($answer) {
    Say "  The service is running but sees no cooler."
}

#-----------------------------------------------------------------------------#
# The coolers part of the service log                                        #
#-----------------------------------------------------------------------------#
Heading "Service log (coolers and Armoury Crate, newest 60 lines)"
$log = if ($folder) { Get-ChildItem (Join-Path $folder "logs") -Filter *.log -ErrorAction SilentlyContinue | Sort-Object LastWriteTime -Descending | Select-Object -First 1 }
if ($log) {
    Say "  From $($log.Name)"
    Get-Content $log.FullName -ErrorAction SilentlyContinue |
        Where-Object { $_ -match 'TrapShack Coolers|Armoury|Screen player' } |
        Select-Object -Last 60 | ForEach-Object { Say "  $_" }
} else {
    Say "  No service log found."
}

#-----------------------------------------------------------------------------#
# Save, with this PC's user folder left out                                   #
#-----------------------------------------------------------------------------#
$report = ($lines -join "`r`n").Replace($env:USERPROFILE, "%USERPROFILE%")
Set-Content -Path $Out -Value $report -Encoding UTF8
Set-Clipboard -Value $report
Write-Host $report
