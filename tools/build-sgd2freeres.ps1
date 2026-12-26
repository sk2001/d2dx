# Builds the built-in resolution mod from the thirdparty/sgd2fr submodule and
# compresses it to build/sgd2freeres/SGD2FreeRes.dll.lzma, which d2dx.rc embeds.
# Run by d2dx.vcxproj before the resources are compiled.
param(
    # The compiled resources of D2DX, removed when the mod changes so that they are compiled again.
    [string] $ResFile
)

$ErrorActionPreference = 'Stop'

$root = Split-Path $PSScriptRoot -Parent
$mod = Join-Path $root 'thirdparty\sgd2fr'
$out = Join-Path $root 'build\sgd2freeres'
$lzma = Join-Path $out 'SGD2FreeRes.dll.lzma'

# Not Get-FileHash: Windows PowerShell started from PowerShell 7 does not find it.
function Get-Content64([string] $path) {
    if (Test-Path $path) { [Convert]::ToBase64String([IO.File]::ReadAllBytes($path)) }
}

function Invoke-Checked([string] $program) {
    & $program @args
    if ($LASTEXITCODE -ne 0) { throw "$program failed with exit code $LASTEXITCODE" }
}

foreach ($file in 'CMakeLists.txt', 'external\rapidjson\include', 'external\SlashGaming-Diablo-II-API\CMakeLists.txt',
        'external\Multi-JSON-Interface\Multi-JSON-Interface') {
    if (-not (Test-Path (Join-Path $mod $file))) {
        throw 'The sources of SGD2FreeRes are missing: run "git submodule update --init --recursive".'
    }
}

# The icon of the DLL is stored in Git LFS.
$icon = Join-Path $mod 'SlashGaming-Diablo-II-Free-Resolution\resource\slashgaming_game_loader.ico'
if ((Get-Item $icon).Length -lt 1kb) {
    Invoke-Checked git -C $mod lfs pull
}

$cmake = (Get-Command cmake -ErrorAction SilentlyContinue).Source
if (-not $cmake) {
    $vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
    $cmake = & $vswhere -latest -products * -find '**\CMake\bin\cmake.exe' | Select-Object -First 1
}
if (-not $cmake) { throw 'CMake was not found. Install the "C++ CMake tools" component of Visual Studio.' }

$nasm = @(
    $env:NASM_PATH
    (Get-Command nasm -ErrorAction SilentlyContinue).Source
    "$env:ProgramFiles\NASM\nasm.exe"
    "$env:LOCALAPPDATA\bin\NASM\nasm.exe"
) | Where-Object { $_ -and (Test-Path $_) } | Select-Object -First 1
if (-not $nasm) { throw 'NASM was not found. Install it (winget install NASM.NASM) or set NASM_PATH to nasm.exe.' }

New-Item -ItemType Directory -Force $out | Out-Null

# The include paths of SGD2MAPI can exceed the Windows limit of 260 characters,
# so the mod is built through a drive letter that stands for its folder.
$drive = 'X', 'Y', 'Z', 'W', 'V' | Where-Object { -not (Test-Path "${_}:\") } | Select-Object -First 1
if (-not $drive) { throw 'No free drive letter to build SGD2FreeRes through.' }
Invoke-Checked subst "${drive}:" $mod
try {
    # CMake refuses a build folder that was configured through another letter.
    $cache = "${drive}:\build\CMakeCache.txt"
    if ((Test-Path $cache) -and -not (Select-String -Path $cache -SimpleMatch "=${drive}:/" -Quiet)) {
        Remove-Item -Recurse -Force "${drive}:\build"
    }

    Invoke-Checked $cmake -S "${drive}:\" -B "${drive}:\build" -A Win32 "-DCMAKE_POLICY_VERSION_MINIMUM=3.5" "-DCMAKE_ASM_NASM_COMPILER=$nasm"
    Invoke-Checked $cmake --build "${drive}:\build" --config Release --target SGD2FreeRes --parallel

    Invoke-Checked $cmake -S (Join-Path $PSScriptRoot 'pack-lzma') -B (Join-Path $out 'pack-lzma') -A Win32
    Invoke-Checked $cmake --build (Join-Path $out 'pack-lzma') --config Release

    $before = Get-Content64 $lzma
    Invoke-Checked (Join-Path $out 'pack-lzma\Release\pack-lzma.exe') "${drive}:\build\Release\SGD2FreeRes.dll" $lzma
}
finally {
    subst "${drive}:" /d
}

if ($ResFile -and (Test-Path $ResFile) -and (Get-Content64 $lzma) -cne $before) {
    Remove-Item $ResFile
}
