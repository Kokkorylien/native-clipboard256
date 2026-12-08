param([Parameter(Mandatory=$true)][string]$WindhawkRoot)
$ErrorActionPreference = 'Stop'
$WindhawkRoot = (Resolve-Path -LiteralPath $WindhawkRoot).Path
$supervisor = Join-Path $WindhawkRoot 'clipboard-supervisor.exe'
$engine = Join-Path $WindhawkRoot 'windhawk.exe'
$task = Get-ScheduledTask -TaskName 'NativeClipboard256Supervisor' -ErrorAction SilentlyContinue
if($task){
    if($task.Actions.Execute -notcontains $supervisor){throw 'The task belongs to another installation.'}
    Stop-ScheduledTask -TaskName 'NativeClipboard256Supervisor'
    Unregister-ScheduledTask -TaskName 'NativeClipboard256Supervisor' -Confirm:$false
}
if(Test-Path -LiteralPath $supervisor){Start-Process -FilePath $supervisor -ArgumentList '--stop' -WindowStyle Hidden -Wait}
Start-Process -FilePath $engine -ArgumentList '-exit' -WindowStyle Hidden
Write-Output 'Stopped and removed the login task. Archive and installed files remain on disk.'
