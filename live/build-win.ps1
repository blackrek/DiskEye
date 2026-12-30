param([string]$Rustc='rustc.exe',[string]$OutputName='DiskEye.exe',[switch]$Fresh)
$ErrorActionPreference = 'Stop'
Push-Location $PSScriptRoot
try {
    if (-not (Get-Command cl.exe -ErrorAction SilentlyContinue)) {
        $vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
        $vs = & $vswhere -latest -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
        if (-not $vs) { throw 'Visual C++ x64 not found' }
        Import-Module (Join-Path $vs 'Common7\Tools\Microsoft.VisualStudio.DevShell.dll')
        Enter-VsDevShell -VsInstallPath $vs -SkipAutomaticLocation -DevCmdArguments '-arch=x64 -host_arch=x64'
    }


    python lang.py
    if ($LASTEXITCODE) { throw "Languages" }
    # The program is built for a small file: the time of a scan goes to the disk, not to this code.
    cl.exe /DUNICODE /D_UNICODE /c /O1 /Gw /GL /GR- /nologo /EHsc /W4 /std:c++20 /utf-8 /MT win.cpp
    if ($LASTEXITCODE) { throw "C++ build" }
    $version = (Get-Content ..\VERSION -Raw).Trim()
    if ($version -notmatch '^\d+\.\d+\.\d+$') { throw "Bad version: $version" }
    [IO.File]::WriteAllText((Join-Path $PWD 'version.h'), "#define VERSION_NUMBERS $($version -replace '\.',','),0`n#define VERSION_TEXT `"$version`"`n")
    rc.exe /nologo app.rc
    if ($LASTEXITCODE) { throw "Resource build" }
    # The core is most of the bytes a build writes. It is built again only when its
    # sources, the compiler or the options change, or when -Fresh asks for it.
    $options = '--edition=2024','-C','opt-level=s','-C','panic=abort','-C','codegen-units=1','-C','target-feature=+crt-static','--crate-type=staticlib'
    $sources = @(Get-ChildItem *.rs | Sort-Object Name) + (Get-Item ..\core\mapped.rs)
    $stamp = (@(& $Rustc -V) + $options + ($sources | ForEach-Object { (Get-FileHash $_.FullName -Algorithm SHA256).Hash })) -join ' '
    $built = (Test-Path tree.lib) -and (Test-Path tree.stamp) -and ((Get-Content tree.stamp -Raw) -eq $stamp)
    if ($Fresh -or -not $built) {
        & $Rustc -Vv
        & $Rustc @options live.rs -o tree.lib
        if ($LASTEXITCODE) { throw "Rust build" }
        [IO.File]::WriteAllText((Join-Path $PWD 'tree.stamp'), $stamp)
    }
    # The C library is a part of Windows since version 10, so the file does not carry its own copy.
    link.exe /nologo /incremental:no /LTCG /opt:ref /opt:icf /nodefaultlib:libucrt.lib /defaultlib:ucrt.lib /SUBSYSTEM:WINDOWS /out:$OutputName win.obj app.res tree.lib userenv.lib ws2_32.lib advapi32.lib bcrypt.lib ntdll.lib synchronization.lib kernel32.lib
    if ($LASTEXITCODE) { throw "Rust link" }
} finally {
    Pop-Location
}
