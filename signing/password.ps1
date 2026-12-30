# The keychain password, encrypted by Windows for the current user.
# -New creates it once; without arguments it is written to standard output.
param([switch]$New)
$ErrorActionPreference='Stop'
$file=Join-Path $env:LOCALAPPDATA 'DiskEye-signing\keychain.xml'
if($New){
    if(Test-Path $file){throw 'Password already exists'}
    New-Item -ItemType Directory -Force (Split-Path $file)|Out-Null
    $bytes=[byte[]]::new(24)
    [Security.Cryptography.RandomNumberGenerator]::Fill($bytes)
    ConvertTo-SecureString ([Convert]::ToHexString($bytes).ToLower()) -AsPlainText -Force|Export-Clixml $file
}else{
    [Console]::Out.Write((Import-Clixml $file|ConvertFrom-SecureString -AsPlainText)+"`n")
}
