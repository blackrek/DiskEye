# Builds the tests and runs them. The program has to be built first: .\build-win.ps1
param([string]$Rustc='rustc.exe')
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

    if (-not (Test-Path DiskEye.exe)) { throw 'Run build-win.ps1 first' }
    $env:DISK_TEST_READER = (Resolve-Path DiskEye.exe).Path
    # Starts a program without waiting. Its output goes to a file and is printed when it ends.
    function Start-Part([string]$Name, [string]$Program, [string[]]$Arguments) {
        $log = Join-Path $logs ($Name -replace '\W','-')
        $start = @{ FilePath=$Program; NoNewWindow=$true; PassThru=$true; RedirectStandardOutput="$log.out"; RedirectStandardError="$log.err" }
        if ($Arguments) { $start.ArgumentList = $Arguments }
        $process = Start-Process @start
        $null = $process.Handle   # keeps the exit code readable after the end
        @{ Name=$Name; Process=$process; Log=$log }
    }
    function Wait-Part($Part) {
        $Part.Process.WaitForExit()
        Write-Host "== $($Part.Name): exit $($Part.Process.ExitCode)"
        if ($Part.Process.ExitCode) { $script:failed += $Part }
        else { Get-Content -Encoding UTF8 "$($Part.Log).out", "$($Part.Log).err" | Write-Host }
    }
    # Prints the failed parts last, where they are easy to find.
    function Assert-Passed {
        if (-not $failed) { return }
        foreach ($part in $failed) {
            Write-Host "== $($part.Name) failed, exit $($part.Process.ExitCode)"
            Get-Content -Encoding UTF8 "$($part.Log).out", "$($part.Log).err" -Tail 30 | Write-Host
        }
        throw "Failed: $(($failed | ForEach-Object Name) -join ', ')"
    }
    $logs = Join-Path ([IO.Path]::GetTempPath()) "diskeye-tests-$PID"
    $null = New-Item -ItemType Directory $logs
    $failed = @()
    $core = Start-Part 'build of the core tests' $Rustc @('--edition=2024','--test','live.rs','-o','check.exe')
    $libraries = 'tree.lib','userenv.lib','ws2_32.lib','advapi32.lib','bcrypt.lib','ntdll.lib','synchronization.lib','kernel32.lib'
    $builds = foreach ($name in 'test-prefs','test-actions','test-labels','test-watch') {
        $program = if ($name -eq 'test-watch') { 'check-watch.exe' } else { "$name.exe" }
        Start-Part "build of $name" 'cl.exe' (@('/DUNICODE','/D_UNICODE','/O2','/nologo','/EHsc','/W3','/std:c++20','/utf-8','/MT',"$name.cpp") +
            $libraries + @('/link','/SUBSYSTEM:CONSOLE',"/out:$program"))
    }
    $builds + $core | ForEach-Object { Wait-Part $_ }
    Assert-Passed
    # The tests use separate temporary folders, so they run side by side.
    $tests = @(
        Start-Part 'core' '.\check.exe'
        Start-Part 'test-prefs' '.\test-prefs.exe'
        Start-Part 'test-actions' '.\test-actions.exe'
        Start-Part 'test-labels' '.\test-labels.exe'
        Start-Part 'check-watch' 'python' @('-B','check-watch.py')
    )
    $tests | ForEach-Object { Wait-Part $_ }
    Wait-Part (Start-Part 'check-labels' 'python' @('-B','check-labels.py'))
    Assert-Passed
} finally {
    if ($logs) { Remove-Item -Recurse -Force $logs -ErrorAction SilentlyContinue }
    Pop-Location
}
