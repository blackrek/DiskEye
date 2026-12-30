# Install or update DiskEye on Windows:
#   irm <address of this file> | iex
# A file fetched by PowerShell carries no mark of the web, so Windows starts the program
# without the warning it shows after a browser download. The file is installed only if its
# checksum is the one published with the release.
#   DISKEYE_QUIET   install without opening the program
#   DISKEYE_URL     another address of the files
# The script runs inside the window of the user: it must not call exit or leave variables behind.
& {
    $ErrorActionPreference = 'Stop'
    $ProgressPreference = 'SilentlyContinue'
    if ([Environment]::OSVersion.Platform -ne 'Win32NT' -or [Environment]::OSVersion.Version.Major -lt 10 -or
        -not [Environment]::Is64BitOperatingSystem) { throw 'DiskEye needs 64-bit Windows 10 or 11.' }
    # Windows PowerShell 5.1 may start with older protocols only.
    [Net.ServicePointManager]::SecurityProtocol = [Net.ServicePointManager]::SecurityProtocol -bor [Net.SecurityProtocolType]::Tls12

    $source = if ($env:DISKEYE_URL) { $env:DISKEYE_URL } else { 'https://github.com/blackrek/DiskEye/releases/latest/download' }
    $folder = Join-Path $env:LOCALAPPDATA 'Programs\DiskEye'
    $program = Join-Path $folder 'DiskEye.exe'
    $new = "$program.new"
    if (Get-Process DiskEye -ErrorAction SilentlyContinue | Where-Object Path -eq $program) {
        throw 'Close DiskEye and run the command again.'
    }

    Write-Host 'Downloading DiskEye...'
    New-Item -ItemType Directory -Force $folder | Out-Null
    try {
        $sums = "$new.sums"
        Invoke-WebRequest "$source/SHA256SUMS" -OutFile $sums -UseBasicParsing
        Invoke-WebRequest "$source/DiskEye.exe" -OutFile $new -UseBasicParsing
        $expected = Get-Content $sums | Where-Object { $_ -match '^([0-9a-f]{64})\s+\*?DiskEye\.exe$' } | ForEach-Object { $_.Substring(0, 64) }
        if (-not $expected -or (Get-FileHash $new -Algorithm SHA256).Hash -ne $expected) {
            throw 'The checksum does not match. Nothing was installed.'
        }
        Move-Item $new $program -Force
    } finally {
        Remove-Item $new, $sums -Force -ErrorAction SilentlyContinue
    }

    try {
        $shortcut = (New-Object -ComObject WScript.Shell).CreateShortcut((Join-Path $env:APPDATA 'Microsoft\Windows\Start Menu\Programs\DiskEye.lnk'))
        $shortcut.TargetPath = $program
        $shortcut.WorkingDirectory = $folder
        $shortcut.Save()
    } catch { Write-Host "No shortcut in the Start menu: $($_.Exception.Message)" }
    Write-Host "Installed: DiskEye $((Get-Item $program).VersionInfo.FileVersion), $program"
    if (-not $env:DISKEYE_QUIET) { Start-Process $program }
}
