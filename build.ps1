[CmdletBinding()]
param(
    [string]$QtBin = 'D:\Qt\Qt5.14.2\5.14.2\mingw73_64\bin',
    [string]$MinGWBin = 'D:\Qt\Qt5.14.2\Tools\mingw730_64\bin',
    [string]$TlsBin = (Join-Path $PSScriptRoot 'portable'),
    [switch]$Package,
    [int]$Jobs = 4
)

$ErrorActionPreference = 'Stop'
$originalPath = $env:Path
$originalPlatform = $env:QT_QPA_PLATFORM
$root = $PSScriptRoot
$build = Join-Path $root 'build'
$qmake = Join-Path $QtBin 'qmake.exe'
$make = Join-Path $MinGWBin 'mingw32-make.exe'
$deploy = Join-Path $QtBin 'windeployqt.exe'

function Build-GalaxyTarget([string]$Folder, [string]$Project) {
    $target = Join-Path $build $Folder
    New-Item -ItemType Directory -Force -Path $target | Out-Null
    Push-Location -LiteralPath $target
    try {
        & $qmake $Project
        if ($LASTEXITCODE) { throw "qmake failed for $Project" }
        & $make -f Makefile.Release -j $Jobs
        if ($LASTEXITCODE) { throw "Build failed for $Project" }
    } finally {
        Pop-Location
    }
}

try {
    $env:Path = "$QtBin;$MinGWBin;$originalPath"
    $env:QT_QPA_PLATFORM = 'windows'
    Build-GalaxyTarget 'checks' '..\..\tests\checks.pro'
    & (Join-Path $build 'checks\release\checks.exe')
    if ($LASTEXITCODE) { throw 'Fixture checks failed' }
    Build-GalaxyTarget 'stage' '..\..\NotesBrowser.pro'
    $exe = Join-Path $build 'stage\release\NotesBrowser-Galaxy.exe'
    if (!(Test-Path -LiteralPath $exe)) { throw 'Application executable not found' }
    Write-Output "Built $exe"
    if ($Package) {
        # Only deploy the executable, dependencies and instructions. No vault, test
        # output or developer configuration is copied from the build directory.
        $stage = Join-Path $build ('bundle-' + [guid]::NewGuid().ToString('N'))
        $bundle = Join-Path $stage 'NotesBrowser-Galaxy'
        New-Item -ItemType Directory -Path $bundle -Force | Out-Null
        $targetExe = Join-Path $bundle 'NotesBrowser-Galaxy.exe'
        Copy-Item -LiteralPath $exe -Destination $targetExe
        Push-Location -LiteralPath $bundle
        try {
            & $deploy --no-translations --no-opengl-sw --compiler-runtime 'NotesBrowser-Galaxy.exe'
            if ($LASTEXITCODE) { throw 'Qt deployment failed' }
        } finally {
            Pop-Location
        }
        foreach ($required in 'platforms\qwindows.dll','Qt5Core.dll','Qt5Gui.dll','Qt5Network.dll','Qt5Widgets.dll') {
            if (!(Test-Path -LiteralPath (Join-Path $bundle $required))) { throw "Missing runtime $required" }
        }
        foreach ($dll in 'libcrypto-1_1-x64.dll','libssl-1_1-x64.dll') {
            Copy-Item -LiteralPath (Join-Path $TlsBin $dll) -Destination $bundle
        }
        Copy-Item -LiteralPath (Join-Path $root 'README.md') -Destination $bundle
        $distribution = Join-Path $root 'dist'
        New-Item -ItemType Directory -Path $distribution -Force | Out-Null
        $archive = Join-Path $distribution 'NotesBrowser-Galaxy-Windows-x64.zip'
        Compress-Archive -LiteralPath $bundle -DestinationPath $archive -Force
        Write-Output "Packaged $archive"
    }
} finally {
    $env:Path = $originalPath
    $env:QT_QPA_PLATFORM = $originalPlatform
}
