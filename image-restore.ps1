param(
    [Parameter(Mandatory=$true)][string]$WindhawkRoot,
    [ValidateSet('Build','Install','Stop')][string]$Action = 'Build'
)
$ErrorActionPreference = 'Stop'
$root = (Resolve-Path -LiteralPath $WindhawkRoot).Path
$exe = Join-Path $root 'ImageRestore.exe'
$name = 'NativeClipboard256ImageRestore'
if ($Action -ne 'Stop') {
    $out = Join-Path $PSScriptRoot 'out'
    New-Item -ItemType Directory -Force -Path $out | Out-Null
    $binary = Join-Path $out 'ImageRestore.exe'
    $facades = Join-Path ${env:ProgramFiles(x86)} 'Reference Assemblies\Microsoft\Framework\.NETFramework\v4.8\Facades'
    $metadata = Join-Path ${env:ProgramFiles(x86)} 'Windows Kits\10\UnionMetadata'
    $winmd = Get-ChildItem "$metadata\10.*\Windows.winmd" | Sort-Object { [version]$_.Directory.Name } -Descending | Select-Object -First 1
    if (!$winmd) {throw 'Install a Windows 10 or 11 SDK first.'}
    & "$env:windir\Microsoft.NET\Framework64\v4.0.30319\csc.exe" /nologo /nowarn:1701 /target:winexe "/out:$binary" /r:System.Security.dll /r:System.Runtime.WindowsRuntime.dll "/r:$facades\System.Runtime.dll" "/r:$facades\System.Runtime.InteropServices.WindowsRuntime.dll" "/r:$($winmd.FullName)" "$PSScriptRoot\ImageRestore.cs"
    if ($LASTEXITCODE) {throw 'ImageRestore build failed.'}
    if ($Action -eq 'Build') {return $binary}
}
$task = Get-ScheduledTask -TaskName $name -ErrorAction SilentlyContinue
if ($task) {
    if ($task.Actions.Execute -notcontains $exe) {throw 'Task belongs to a different installation.'}
    Stop-ScheduledTask -TaskName $name
    Unregister-ScheduledTask -TaskName $name -Confirm:$false
}
if ($Action -eq 'Stop') {return}
Copy-Item -LiteralPath $binary -Destination $exe -Force
$sid = [Security.Principal.WindowsIdentity]::GetCurrent().User.Value
$settings = New-ScheduledTaskSettingsSet -AllowStartIfOnBatteries -DontStopIfGoingOnBatteries -ExecutionTimeLimit ([timespan]::Zero) -RestartCount 3 -RestartInterval (New-TimeSpan -Minutes 1) -MultipleInstances IgnoreNew
Register-ScheduledTask -TaskName $name -Action (New-ScheduledTaskAction -Execute $exe -WorkingDirectory $root) -Trigger (New-ScheduledTaskTrigger -AtLogOn -User $sid) -Principal (New-ScheduledTaskPrincipal -UserId $sid -LogonType Interactive -RunLevel Limited) -Settings $settings | Out-Null
Start-ScheduledTask -TaskName $name
