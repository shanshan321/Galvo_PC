$ErrorActionPreference = 'Stop'

$buildDir = Join-Path $PSScriptRoot 'build\windows-release'
$cache = @{}
$cacheFile = Join-Path $buildDir 'CMakeCache.txt'
if (Test-Path -LiteralPath $cacheFile -PathType Leaf) {
    foreach ($line in Get-Content -LiteralPath $cacheFile) {
        if ($line -match '^(CMAKE_COMMAND|CMAKE_MAKE_PROGRAM|CMAKE_CXX_COMPILER|Qt6_DIR):[^=]+=(.+)$') {
            $cache[$Matches[1]] = $Matches[2]
        }
    }
}

if (-not $env:QT_ROOT) {
    $qtCandidates = @()
    if ($cache['Qt6_DIR']) { $qtCandidates += Join-Path $cache['Qt6_DIR'] '..\..\..' }
    $installRoots = ($env:SystemDrive + '\'), [IO.Path]::GetPathRoot($PSScriptRoot), $env:USERPROFILE
    foreach ($root in ($installRoots | Select-Object -Unique)) {
        $qtCandidates += Join-Path $root 'Qt\6.6.3\msvc2019_64'
        $qtCandidates += Join-Path $root 'Qt6\6.6.3\msvc2019_64'
    }
    $env:QT_ROOT = $qtCandidates | Where-Object {
        Test-Path -LiteralPath (Join-Path $_ 'bin\windeployqt.exe') -PathType Leaf
    } | Select-Object -First 1
    if (-not $env:QT_ROOT) {
        throw 'Qt 6.6.3 MSVC x64 was not found. Set QT_ROOT to the kit directory and rerun package-windows.cmd.'
    }
}

$qtRoot = (Resolve-Path -LiteralPath $env:QT_ROOT).ProviderPath
$env:QT_ROOT = $qtRoot
$deployQt = Join-Path $qtRoot 'bin\windeployqt.exe'
$qtPaths = Join-Path $qtRoot 'bin\qtpaths.exe'
if (-not (Test-Path -LiteralPath $deployQt -PathType Leaf) -or
    -not (Test-Path -LiteralPath $qtPaths -PathType Leaf)) {
    throw "Qt deployment tools were not found in $qtRoot\bin."
}
$qtVersion = & $qtPaths --qt-version
if ($LASTEXITCODE -ne 0 -or $qtVersion -ne '6.6.3') {
    throw "QT_ROOT must point to Qt 6.6.3 MSVC x64. Detected version: $qtVersion"
}
$qtSpec = & $qtPaths --query QMAKE_XSPEC
if ($LASTEXITCODE -ne 0 -or $qtSpec -ne 'win32-msvc') {
    throw "QT_ROOT must point to the MSVC Qt kit. Detected mkspec: $qtSpec"
}

$vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
$hasVswhere = Test-Path -LiteralPath $vswhere -PathType Leaf
if ($env:VSCMD_ARG_TGT_ARCH -ne 'x64' -or -not $env:VCToolsRedistDir) {
    $vcvars = $null
    $versionArgument = ''
    $compiler = $cache['CMAKE_CXX_COMPILER']
    if ($compiler -and (Test-Path -LiteralPath $compiler -PathType Leaf) -and
        $compiler -match '^(.+)[\\/]VC[\\/]Tools[\\/]MSVC[\\/](\d+\.\d+\.\d+)[\\/]') {
        $vcvars = Join-Path $Matches[1] 'VC\Auxiliary\Build\vcvars64.bat'
        $versionArgument = '-vcvars_ver=' + $Matches[2]
    }
    if ((-not $vcvars -or -not (Test-Path -LiteralPath $vcvars -PathType Leaf)) -and $hasVswhere) {
        $vsRoot = & $vswhere -latest -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
        if ($vsRoot) { $vcvars = Join-Path $vsRoot 'VC\Auxiliary\Build\vcvars64.bat' }
        $versionArgument = ''
    }
    if (-not $vcvars -or -not (Test-Path -LiteralPath $vcvars -PathType Leaf)) {
        throw 'Visual Studio x64 C++ tools were not found. Install the Desktop development with C++ workload.'
    }

    Write-Host "Initializing MSVC x64: $vcvars"
    $startInfo = New-Object Diagnostics.ProcessStartInfo $env:ComSpec
    $startInfo.Arguments = '/d /u /c call "%GALVO_PACKAGE_VCVARS%" ' + $versionArgument + ' >nul && set'
    $startInfo.EnvironmentVariables['GALVO_PACKAGE_VCVARS'] = $vcvars
    $startInfo.UseShellExecute = $false
    $startInfo.CreateNoWindow = $true
    $startInfo.RedirectStandardOutput = $true
    $startInfo.StandardOutputEncoding = [Text.Encoding]::Unicode
    $setup = [Diagnostics.Process]::Start($startInfo)
    try {
        $environment = $setup.StandardOutput.ReadToEnd()
        $setup.WaitForExit()
        if ($setup.ExitCode -ne 0) { throw "MSVC x64 environment initialization failed with exit code $($setup.ExitCode)." }
    } finally {
        $setup.Dispose()
    }
    foreach ($entry in $environment -split '\r?\n') {
        if ($entry -match '^([^=]+)=(.*)$') {
            [Environment]::SetEnvironmentVariable($Matches[1], $Matches[2], 'Process')
        }
    }
    if ($env:VSCMD_ARG_TGT_ARCH -ne 'x64' -or -not $env:VCToolsRedistDir) {
        throw 'The Visual Studio x64 environment or its C++ redistributable files are unavailable.'
    }
}

function Add-BuildTool($name, $cachedPath, $qtToolsPath, $vsToolsPath) {
    $candidates = @($cachedPath)
    $candidates += @(Get-Command $name -CommandType Application -All -ErrorAction SilentlyContinue | Select-Object -ExpandProperty Source)
    $candidates += Join-Path $qtRoot $qtToolsPath
    if ($hasVswhere) { $candidates += @(& $vswhere -products '*' -find $vsToolsPath) }

    foreach ($tool in ($candidates | Select-Object -Unique)) {
        if (-not $tool -or -not (Test-Path -LiteralPath $tool -PathType Leaf)) { continue }
        if ($name -eq 'cmake.exe') {
            $versionOutput = @(& $tool --version)
            if ($LASTEXITCODE -ne 0 -or $versionOutput[0] -notmatch '^cmake version (\d+\.\d+\.\d+)' -or
                [version]$Matches[1] -lt [version]'3.21') { continue }
        }
        $toolDir = Split-Path -Parent (Resolve-Path -LiteralPath $tool).ProviderPath
        $env:Path = "$toolDir;$env:Path"
        return
    }
    if ($name -eq 'cmake.exe') { throw 'CMake 3.21 or newer was not found. Install it or add it to PATH.' }
    throw "$name was not found. Install it or add it to PATH."
}

Add-BuildTool 'cmake.exe' $cache['CMAKE_COMMAND'] '..\..\Tools\CMake_64\bin\cmake.exe' `
    'Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe'
Add-BuildTool 'ninja.exe' $cache['CMAKE_MAKE_PROGRAM'] '..\..\Tools\Ninja\ninja.exe' `
    'Common7\IDE\CommonExtensions\Microsoft\CMake\Ninja\ninja.exe'

$redistRoot = Join-Path $env:VCToolsRedistDir 'x64'
$crtDirectory = @(Get-ChildItem -LiteralPath $redistRoot -Directory -Filter 'Microsoft.VC*.CRT')
if ($crtDirectory.Count -ne 1) {
    throw "Expected one MSVC x64 CRT directory under $redistRoot."
}
$crtFiles = Get-ChildItem -LiteralPath $crtDirectory[0].FullName -File -Filter '*.dll'

# Rebuild all objects before packaging, including when Ninja missed a header dependency.
& (Join-Path $PSScriptRoot 'build-ela.cmd') --clean-first
if ($LASTEXITCODE -ne 0) {
    throw "Release build failed with exit code $LASTEXITCODE."
}

$outputDir = (New-Item -ItemType Directory -Force -Path (Join-Path $PSScriptRoot 'out')).FullName
$archive = Join-Path $outputDir 'Galvo_IDEA-windows-x64.zip'
$tempDir = Join-Path $outputDir ('.package-' + [IO.Path]::GetRandomFileName())
$stage = Join-Path $tempDir 'Galvo_IDEA'
$tempArchive = Join-Path $tempDir 'Galvo_IDEA.zip'

try {
    New-Item -ItemType Directory -Path $stage | Out-Null
    $exe = Join-Path $stage 'Galvo_PC.exe'
    $elaDll = Join-Path $stage 'ElaWidgetTools.dll'
    Copy-Item -LiteralPath (Join-Path $buildDir 'Galvo_PC.exe') -Destination $exe
    Copy-Item -LiteralPath (Join-Path $buildDir 'ElaWidgetTools.dll') -Destination $elaDll

    # Deploy the CRT next to the executable so the ZIP needs no separate installer.
    & $deployQt --qtpaths $qtPaths --release --no-compiler-runtime $exe $elaDll
    if ($LASTEXITCODE -ne 0) {
        throw "windeployqt failed with exit code $LASTEXITCODE."
    }
    $crtFiles | Copy-Item -Destination $stage
    Set-Content -LiteralPath (Join-Path $stage 'qt.conf') -Encoding Ascii `
        -Value '[Paths]', 'Prefix=.', 'Plugins=.', 'Translations=translations'

    $licenseDir = (New-Item -ItemType Directory -Path (Join-Path $stage 'licenses')).FullName
    Copy-Item -LiteralPath (Join-Path $PSScriptRoot 'third_party\ElaWidgetTools\LICENSE') `
        -Destination (Join-Path $licenseDir 'ElaWidgetTools.txt')
    $qtLicense = Join-Path $qtRoot '..\..\Licenses\LICENSE'
    if (Test-Path -LiteralPath $qtLicense -PathType Leaf) {
        Copy-Item -LiteralPath $qtLicense -Destination (Join-Path $licenseDir 'Qt.txt')
    }

    $requiredFiles = 'Qt6Core.dll', 'Qt6Gui.dll', 'Qt6SerialPort.dll', 'Qt6Widgets.dll', `
        'platforms\qwindows.dll', 'msvcp140.dll', 'vcruntime140.dll', 'vcruntime140_1.dll'
    foreach ($file in $requiredFiles) {
        if (-not (Test-Path -LiteralPath (Join-Path $stage $file) -PathType Leaf)) {
            throw "Package is missing $file."
        }
    }

    Add-Type -AssemblyName System.IO.Compression.FileSystem
    [IO.Compression.ZipFile]::CreateFromDirectory($stage, $tempArchive, 'Optimal', $true)
    if ([IO.File]::Exists($archive)) {
        [IO.File]::Replace($tempArchive, $archive, [NullString]::Value)
    } else {
        [IO.File]::Move($tempArchive, $archive)
    }
    Write-Host "Package created: $archive"
} finally {
    $resolvedTempDir = Resolve-Path -LiteralPath $tempDir -ErrorAction SilentlyContinue
    if ($resolvedTempDir -and (Split-Path -Parent $resolvedTempDir.ProviderPath) -eq $outputDir) {
        Remove-Item -LiteralPath $resolvedTempDir.ProviderPath -Recurse -Force
    }
}
