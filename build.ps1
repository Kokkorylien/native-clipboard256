param(
    [Parameter(Mandatory=$true)][string]$WindhawkRoot,
    [string]$Compiler,
    [string]$OutputDirectory = (Join-Path $PSScriptRoot 'out')
)
$ErrorActionPreference = 'Stop'
$WindhawkRoot = (Resolve-Path -LiteralPath $WindhawkRoot).Path.TrimEnd('\')
if(-not $Compiler){$Compiler = Join-Path $WindhawkRoot 'Compiler\bin\clang++.exe'}
$Compiler = (Resolve-Path -LiteralPath $Compiler).Path
$compilerRoot = Split-Path (Split-Path $Compiler -Parent) -Parent
$engineLib = Join-Path $WindhawkRoot 'Engine\64\windhawk.lib'
foreach($path in @($engineLib,(Join-Path $WindhawkRoot 'windhawk.exe'))){
    if(-not (Test-Path -LiteralPath $path -PathType Leaf)){throw "Missing Windhawk dependency: $path"}
}
New-Item -ItemType Directory -Path $OutputDirectory -Force | Out-Null
$OutputDirectory = (Resolve-Path -LiteralPath $OutputDirectory).Path
$generated = Join-Path $OutputDirectory 'clipboard-build-config.h'
$rootLiteral = $WindhawkRoot.Replace('\','\\').Replace('"','\"')
[IO.File]::WriteAllText($generated,"#pragma once`n#define CLIPBOARD_ROOT L`"$rootLiteral`"`n",[Text.UTF8Encoding]::new($false))
$common = @('-target','x86_64-w64-mingw32','-std=c++23','-O2','-DUNICODE','-D_UNICODE',
    '-D_WIN32_WINNT=0x0A00',"-I$(Join-Path $compilerRoot 'include')","-I$PSScriptRoot",'-include',$generated)
$mod = Join-Path $OutputDirectory 'native-clipboard256-persistent.dll'
& $Compiler @common '-fms-extensions' '-shared' '-DWH_MOD' '-DWH_MOD_ID=L"local@native-clipboard256"' `
    '-DWH_MOD_VERSION=L"0.7.5-local3"' '-Wl,--export-all-symbols' `
    (Join-Path $PSScriptRoot 'native-clipboard256.wh.cpp') $engineLib `
    '-lruntimeobject' '-lole32' '-loleaut32' '-o' $mod
if($LASTEXITCODE -ne 0){throw "Mod build failed: $LASTEXITCODE"}
$supervisor = Join-Path $OutputDirectory 'clipboard-supervisor.exe'
& $Compiler @common '-municode' '-mwindows' (Join-Path $PSScriptRoot 'clipboard-supervisor.cpp') '-o' $supervisor
if($LASTEXITCODE -ne 0){throw "Supervisor build failed: $LASTEXITCODE"}
$runtimeSource = Join-Path $compilerRoot 'x86_64-w64-mingw32\bin'
foreach($name in @('libc++','libunwind')){
    Copy-Item -LiteralPath (Join-Path $runtimeSource ($name+'.dll')) `
        -Destination (Join-Path $OutputDirectory ($name+'.whl'))
}
[pscustomobject]@{RuntimeRoot=$WindhawkRoot;Mod=$mod;Supervisor=$supervisor}
