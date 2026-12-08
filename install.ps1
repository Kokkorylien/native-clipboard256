param(
    [Parameter(Mandatory=$true)][string]$WindhawkRoot,
    [string]$BuildDirectory = (Join-Path $PSScriptRoot 'out')
)
$ErrorActionPreference = 'Stop'
$WindhawkRoot = (Resolve-Path -LiteralPath $WindhawkRoot).Path.TrimEnd('\')
$BuildDirectory = (Resolve-Path -LiteralPath $BuildDirectory).Path
$generated = Get-Content -LiteralPath (Join-Path $BuildDirectory 'clipboard-build-config.h') -Raw
$expected = '#define CLIPBOARD_ROOT L"'+$WindhawkRoot.Replace('\','\\').Replace('"','\"')+'"'
if(-not $generated.Contains($expected)){throw 'Build again for this exact WindhawkRoot before installing.'}
if(Get-ScheduledTask -TaskName 'NativeClipboard256Supervisor' -ErrorAction SilentlyContinue){
    throw 'The supervisor task already exists. Stop the existing installation before updating.'
}
$supervisorPath = Join-Path $WindhawkRoot 'clipboard-supervisor.exe'
$modPath = Join-Path $WindhawkRoot 'AppData\Engine\Mods\64\native-clipboard256-persistent.dll'
foreach($path in @($supervisorPath,$modPath)){
    if(Test-Path -LiteralPath $path){throw "Installation already exists: $path"}
}
$engineSettings = Join-Path $WindhawkRoot 'AppData\Engine\settings.ini'
if(Test-Path -LiteralPath $engineSettings){
    throw 'Use a fresh dedicated Windhawk portable directory: engine settings already exist.'
}
foreach($name in @('windhawk.exe','windhawk.ini')){
    if(-not (Test-Path -LiteralPath (Join-Path $WindhawkRoot $name))){throw "Missing $name in portable directory"}
}
foreach($name in @('native-clipboard256-persistent.dll','clipboard-supervisor.exe','libc++.whl','libunwind.whl')){
    if(-not (Test-Path -LiteralPath (Join-Path $BuildDirectory $name) -PathType Leaf)){throw "Missing build output: $name"}
}
$portableConfig = Get-Content -LiteralPath (Join-Path $WindhawkRoot 'windhawk.ini') -Raw
if($portableConfig -notmatch '(?m)^Portable=1\s*$' -or $portableConfig -notmatch '(?m)^AppDataPath=AppData\s*$'){
    throw 'Expected a Windhawk portable configuration with AppDataPath=AppData.'
}
New-Item -ItemType Directory -Path (Split-Path $modPath -Parent) -Force | Out-Null
Copy-Item -LiteralPath (Join-Path $BuildDirectory 'native-clipboard256-persistent.dll') -Destination $modPath
Copy-Item -LiteralPath (Join-Path $BuildDirectory 'clipboard-supervisor.exe') -Destination $supervisorPath
# Match the dependency names used by Windhawk's compiler/runtime.
foreach($name in @('libc++','libunwind')){
    $from = Join-Path $BuildDirectory ($name+'.whl')
    Copy-Item -LiteralPath $from -Destination (Join-Path (Split-Path $modPath -Parent) ($name+'.whl'))
}
$systemDirectory = Join-Path $env:windir 'System32'
@"
[Settings]
Include=$systemDirectory\svchost.exe
Exclude=*
LoggingVerbosity=0
LoggingEnabled=0
DebugLoggingEnabled=0
"@ | Set-Content -LiteralPath $engineSettings -Encoding Unicode
@'
[Mod]
LibraryFileName=native-clipboard256-persistent.dll
Disabled=0
LoggingEnabled=0
DebugLoggingEnabled=0
Include=svchost.exe
Exclude=
PatternsMatchCriticalSystemProcesses=1
Architecture=x86-64
Version=0.7.5-local3
[Settings]
maxItems=256
maxItemSizeMB=4
forceIncludeAll=0
'@ | Set-Content -LiteralPath (Join-Path $WindhawkRoot 'AppData\Engine\Mods\local@native-clipboard256.ini') -Encoding Unicode
$sid = [System.Security.Principal.WindowsIdentity]::GetCurrent().User.Value
$action = New-ScheduledTaskAction -Execute $supervisorPath -WorkingDirectory $WindhawkRoot
$trigger = New-ScheduledTaskTrigger -AtLogOn -User $sid
$principal = New-ScheduledTaskPrincipal -UserId $sid -LogonType Interactive -RunLevel Limited
$settings = New-ScheduledTaskSettingsSet -AllowStartIfOnBatteries -DontStopIfGoingOnBatteries `
    -ExecutionTimeLimit ([timespan]::Zero) -RestartCount 999 -RestartInterval (New-TimeSpan -Minutes 1) `
    -MultipleInstances IgnoreNew -StartWhenAvailable
Register-ScheduledTask -TaskName 'NativeClipboard256Supervisor' -Action $action -Trigger $trigger `
    -Principal $principal -Settings $settings -Description 'Keep native Win+V expansion and persistence running.' | Out-Null
Start-ScheduledTask -TaskName 'NativeClipboard256Supervisor'
Write-Output 'Installed. Open Win+V once, then inspect AppData\PersistenceStatus.ini and AppData\Supervisor.log.'
