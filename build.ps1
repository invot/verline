param(
    [ValidateSet('all', 'tests', 'smoke', 'configure', 'package')][string]$Target = 'all',
    [ValidateRange(1, 65535)][int]$Jobs = 4,
    [ValidateSet('Auto', 'MSVC', 'MinGW')][string]$Toolchain = 'Auto',
    [string]$JuceDir = $env:VERLINE_JUCE_DIR,
    [string]$IsccPath = ''
)

$ErrorActionPreference = 'Stop'
$toolRoot = Join-Path $PSScriptRoot '../sightline/.tools'
$bundledCmake = Join-Path $toolRoot 'cmake-3.31.6-windows-x86_64/bin/cmake.exe'
$mingw = [IO.Path]::GetFullPath((Join-Path $toolRoot 'mingw64/bin')).Replace('\', '/')
$hasMinGW = (Test-Path -LiteralPath $bundledCmake) -and (Test-Path -LiteralPath "$mingw/c++.exe")

if ($Toolchain -eq 'Auto') {
    $Toolchain = if ($hasMinGW) { 'MinGW' } else { 'MSVC' }
}

$configureArgs = @()
if ($Toolchain -eq 'MinGW') {
    if (!$hasMinGW) { throw "The bundled CMake and MinGW tools are required under $toolRoot." }
    $cmake = $bundledCmake
    $shim = (Join-Path $PSScriptRoot 'Source/platform/mingw_uia_shim.h').Replace('\', '/')
    # JUCE configures its host tools in a separate build that reads CXXFLAGS.
    $mingwFlags = "-include utility -include cstring -include cstdint -include cstdio -include `"$shim`" -static"
    $configureArgs = @(
        '-G', 'MinGW Makefiles', '-DCMAKE_BUILD_TYPE=Release',
        "-DCMAKE_C_COMPILER=$mingw/gcc.exe", "-DCMAKE_CXX_COMPILER=$mingw/c++.exe",
        "-DCMAKE_RC_COMPILER=$mingw/windres.exe", "-DCMAKE_MAKE_PROGRAM=$mingw/mingw32-make.exe",
        "-DCMAKE_CXX_FLAGS=$mingwFlags"
    )
} else {
    $cmakeCommand = Get-Command cmake.exe -CommandType Application -ErrorAction SilentlyContinue | Select-Object -First 1
    if (!$cmakeCommand) { throw 'Install CMake 3.22 or later and add it to PATH.' }
    $cmake = $cmakeCommand.Source
    $configureArgs = @('-A', 'x64', '-DCMAKE_MSVC_RUNTIME_LIBRARY=MultiThreaded')
}

if (!$JuceDir) {
    $JuceDir = Join-Path $PSScriptRoot '.tools/JUCE-8.0.6'
    if (!(Test-Path -LiteralPath (Join-Path $JuceDir 'CMakeLists.txt'))) {
        $JuceDir = Join-Path $toolRoot 'JUCE-8.0.6'
    }
}
$JuceDir = [IO.Path]::GetFullPath($ExecutionContext.SessionState.Path.GetUnresolvedProviderPathFromPSPath($JuceDir))
if ($Target -ne 'tests' -and !(Test-Path -LiteralPath (Join-Path $JuceDir 'CMakeLists.txt') -PathType Leaf)) {
    throw 'JUCE 8.0.6 is required for plug-in builds. See README.md or pass -JuceDir with a JUCE source path.'
}

$buildPath = Join-Path $PSScriptRoot "build/windows-$($Toolchain.ToLowerInvariant())"
$originalPath = $env:PATH
$originalCxxFlags = $env:CXXFLAGS
$originalManifestRc = $env:SIGHTLINE_MANIFEST_RC
try {
    if ($Toolchain -eq 'MinGW') {
        $env:PATH = "$mingw;$originalPath"
        $env:CXXFLAGS = $mingwFlags
        $env:SIGHTLINE_MANIFEST_RC = (Join-Path $PSScriptRoot 'Source/platform/win_manifest.rc').Replace('\', '/')
    }

    & $cmake -S $PSScriptRoot -B $buildPath @configureArgs "-DVERLINE_JUCE_DIR=$JuceDir"
    if ($LASTEXITCODE -ne 0) { throw "CMake configure failed ($LASTEXITCODE)." }
    if ($Target -eq 'configure') { return }

    $buildTargets = switch ($Target) {
        'tests' { '--target'; 'VerlineTests' }
        'smoke' { '--target'; 'VerlineSmoke' }
        'package' { '--target'; 'Verline_VST3'; 'Verline_Standalone' }
    }
    & $cmake --build $buildPath --config Release --parallel $Jobs @buildTargets
    if ($LASTEXITCODE -ne 0) { throw "Build failed ($LASTEXITCODE)." }

    if ($Target -eq 'tests') {
        $ctest = Join-Path (Split-Path $cmake) 'ctest.exe'
        & $ctest --test-dir $buildPath -C Release --output-on-failure -R '^VerlineDSP$'
        if ($LASTEXITCODE -ne 0) { throw "DSP tests failed ($LASTEXITCODE)." }
    } elseif ($Target -eq 'smoke') {
        $executableDir = if ($Toolchain -eq 'MSVC') { Join-Path $buildPath 'Release' } else { $buildPath }
        $screenshots = Join-Path $PSScriptRoot 'docs/screenshots'
        & (Join-Path $executableDir 'VerlineSmoke.exe') --snapshot (Join-Path $screenshots 'verline.png')
        if ($LASTEXITCODE -ne 0) { throw "Smoke checks failed ($LASTEXITCODE)." }
    } elseif ($Target -eq 'package') {
        $versionMatch = Select-String -Path (Join-Path $PSScriptRoot 'CMakeLists.txt') -Pattern 'project\(Verline VERSION ([0-9]+\.[0-9]+\.[0-9]+)' | Select-Object -First 1
        if (!$versionMatch) { throw 'Could not read the project version from CMakeLists.txt.' }
        $version = $versionMatch.Matches[0].Groups[1].Value
        $dist = Join-Path $PSScriptRoot 'dist'
        $artefacts = Join-Path $buildPath 'Verline_artefacts/Release'
        $vst = Join-Path $artefacts 'VST3/verline.vst3'
        $app = Join-Path $artefacts 'Standalone/verline.exe'
        if (!(Test-Path -LiteralPath $vst) -or !(Test-Path -LiteralPath $app)) {
            throw 'Build the VST3 and standalone before packaging.'
        }

        New-Item -ItemType Directory -Force $dist | Out-Null
        $stage = Join-Path $dist 'verline.vst3'
        if (Test-Path -LiteralPath $stage) {
            $resolved = (Resolve-Path -LiteralPath $stage).Path
            if ($resolved -ne (Join-Path $PSScriptRoot 'dist/verline.vst3')) { throw 'Unexpected staging path.' }
            Remove-Item -LiteralPath $resolved -Recurse -Force
        }
        Copy-Item -LiteralPath $vst -Destination $dist -Recurse
        Copy-Item -LiteralPath $app -Destination $dist -Force
        Copy-Item -LiteralPath (Join-Path $PSScriptRoot 'docs/QUICKSTART.txt') -Destination $dist -Force
        Compress-Archive -LiteralPath $stage -DestinationPath (Join-Path $dist "verline-$version-vst3-windows-x64.zip") -Force

        if (!$IsccPath) {
            $candidates = @(
                (Join-Path $PSScriptRoot '.tools/InnoSetup/ISCC.exe'),
                (Join-Path $PSScriptRoot '.tools/InnoSetup/{app}/ISCC.exe'),
                (Join-Path $PSScriptRoot '../glitchline/.tools/InnoSetup/{app}/ISCC.exe'),
                'C:/Program Files (x86)/Inno Setup 6/ISCC.exe',
                'C:/Program Files/Inno Setup 6/ISCC.exe',
                (Join-Path $env:LOCALAPPDATA 'Programs/Inno Setup 6/ISCC.exe')
            )
            $IsccPath = $candidates | Where-Object { Test-Path -LiteralPath $_ } | Select-Object -First 1
        }
        if (!$IsccPath) {
            throw "Inno Setup 6 (ISCC.exe) was not found. Staged files are in $dist; install Inno Setup 6 or pass -IsccPath."
        }
        & $IsccPath "/DAppVersion=$version" (Join-Path $PSScriptRoot 'installer/verline.iss')
        if ($LASTEXITCODE -ne 0) { throw "Installer build failed ($LASTEXITCODE)." }

        $lines = Get-ChildItem -LiteralPath $dist -File | Where-Object Extension -in @('.exe', '.zip') |
            ForEach-Object {
                '{0}  {1}' -f (Get-FileHash -LiteralPath $_.FullName -Algorithm SHA256).Hash.ToLowerInvariant(), $_.Name
            }
        # LF endings keep the file usable by sha256sum as well as Windows tools.
        [IO.File]::WriteAllText((Join-Path $dist 'SHA256SUMS.txt'), (($lines -join "`n") + "`n"), [Text.Encoding]::ASCII)

        Write-Host "Installer: $(Join-Path $dist "verline-$version-windows-x64-setup.exe")"
        Write-Host "VST3: $stage"
        Write-Host "Standalone: $(Join-Path $dist 'verline.exe')"
        Write-Host "Checksums: $(Join-Path $dist 'SHA256SUMS.txt')"
    } else {
        $artifacts = Join-Path $buildPath 'Verline_artefacts/Release'
        Write-Host "VST3: $artifacts/VST3/verline.vst3"
        Write-Host "Standalone: $artifacts/Standalone/verline.exe"
    }
} finally {
    if ($Toolchain -eq 'MinGW') {
        $env:PATH = $originalPath
        $env:CXXFLAGS = $originalCxxFlags
        $env:SIGHTLINE_MANIFEST_RC = $originalManifestRc
    }
}
