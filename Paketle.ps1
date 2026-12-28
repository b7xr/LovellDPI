[CmdletBinding()]
param(
    [Parameter(Mandatory=$true)][string]$WixExe,
    [Parameter(Mandatory=$true)][string]$WixUI,
    [switch]$PaketOnly
)
$ErrorActionPreference='Stop'
$wix=(Resolve-Path -LiteralPath $WixExe).Path
$ext=(Resolve-Path -LiteralPath $WixUI).Path
Push-Location -LiteralPath $PSScriptRoot
try{
    $build=Join-Path $PSScriptRoot 'build'
    $out=Join-Path $PSScriptRoot 'out'
    foreach($d in $build,$out){if(!(Test-Path -LiteralPath $d)){[void](New-Item -ItemType Directory -Path $d)}}
    $package=Join-Path $out 'LovellDPI-2.7.0-x64.msi'
    if(!$PaketOnly){
        & '.\motor.cmd'
        if($LASTEXITCODE){throw 'Motor derlenemedi.'}
        & '.\build.cmd'
        if($LASTEXITCODE){throw 'Panel derlenemedi.'}
        $selfTest=Start-Process -FilePath (Join-Path $build 'LovellDPI.exe') -WorkingDirectory $build -ArgumentList '--self-test' -Wait -PassThru -WindowStyle Hidden
        if($selfTest.ExitCode){throw "Arayuz testi tamamlanamadi ($($selfTest.ExitCode))."}
        & '.\build.cmd' ctl
        if($LASTEXITCODE){throw 'Profil testi tamamlanamadi.'}
    }
    & '.\UiAssets.ps1'
    & $wix build '.\Setup.wxs' -wx -arch x64 -culture tr-TR -ext $ext -intermediateFolder "$out\obj" -out $package
    if($LASTEXITCODE){throw 'MSI olusturulamadi.'}
    & $wix msi validate $package
    if($LASTEXITCODE){throw 'Windows Installer denetimi tamamlanamadi.'}
    Get-Item -LiteralPath $package | Select-Object Name,Length
}finally{Pop-Location}
