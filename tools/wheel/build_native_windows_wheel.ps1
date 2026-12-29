<#
.SYNOPSIS
    Build and verify a self-contained Windows py3-none-win_amd64 wheel for the
    single-boundary OpenXML-CPP native engine (bindings/python + openxml.dll +
    optional openxml_protocol_c.dll).

.DESCRIPTION
    Builds openxml and openxml_protocol_c using static CRT (/MT) and static
    vcpkg dependencies (x64-windows-static), stages bindings/python with the
    bundled DLLs under openxml/_native/, builds and retags the wheel to
    py3-none-win_amd64, and optionally verifies it in a clean temporary venv via
    tools/wheel/verify_native_windows_wheel.py.
#>
[CmdletBinding()]
param(
    [string]$OutputDir = "",
    [string]$BuildDir = "",
    [string]$VcpkgRoot = "",
    [string]$Python = "",
    [int]$Jobs = 0,
    [switch]$SkipCodegen,
    [switch]$SkipVerify,
    [switch]$SkipPytest,
    [switch]$KeepStage
)

Set-StrictMode -Version Latest
$ErrorActionPreference = "Stop"

function Invoke-Checked {
    param(
        [Parameter(Mandatory)][string]$Label,
        [Parameter(Mandatory)][scriptblock]$Command
    )
    Write-Host "==> $Label" -ForegroundColor Cyan
    & $Command
    if ($LASTEXITCODE -ne 0) {
        throw "$Label failed with exit code $LASTEXITCODE."
    }
}

$RepoRoot = (Resolve-Path (Join-Path $PSScriptRoot "..\..")).Path
if (-not $OutputDir) {
    $OutputDir = Join-Path $RepoRoot "dist"
}
$OutputDir = [System.IO.Path]::GetFullPath($OutputDir)

if (-not $BuildDir) {
    $BuildDir = Join-Path $RepoRoot "cmake-build-wheel-win64"
}
$BuildDir = [System.IO.Path]::GetFullPath($BuildDir)

# Read project version from CMakeLists.txt (SSOT).
$CMakeListsPath = Join-Path $RepoRoot "CMakeLists.txt"
$CMakeText = Get-Content -Path $CMakeListsPath -Raw -Encoding UTF8
$VersionMatch = [regex]::Match($CMakeText, 'project\(OpenXML-CPP\s+VERSION\s+([0-9]+\.[0-9]+\.[0-9]+)')
if (-not $VersionMatch.Success) {
    throw "Could not parse VERSION from $CMakeListsPath"
}
$Version = $VersionMatch.Groups[1].Value

# Force English MSVC diagnostics for Ninja /showIncludes stability.
$env:VSLANG = "1033"

if (-not $Python) {
    $pyCmd = Get-Command python -ErrorAction SilentlyContinue
    if ($pyCmd) {
        $Python = $pyCmd.Source
    } else {
        $venvPy = Join-Path $RepoRoot ".venv\Scripts\python.exe"
        if (Test-Path $venvPy) {
            $Python = $venvPy
        } else {
            throw "python not found; pass -Python <path>."
        }
    }
}

# Resolve vcpkg root.
$VcpkgCandidates = @()
if ($VcpkgRoot) { $VcpkgCandidates += $VcpkgRoot }
if ($env:VCPKG_ROOT) { $VcpkgCandidates += $env:VCPKG_ROOT }
$VcpkgCandidates += @(
    "U:\vcpkg",
    (Join-Path $env:USERPROFILE ".vcpkg-clion\vcpkg"),
    "C:\vcpkg"
)
$ResolvedVcpkg = $null
foreach ($cand in $VcpkgCandidates) {
    if ($cand) {
        $probe = [System.IO.Path]::Combine($cand, "scripts\buildsystems\vcpkg.cmake")
        if (Test-Path -LiteralPath $probe -ErrorAction SilentlyContinue) {
            $ResolvedVcpkg = (Resolve-Path -LiteralPath $cand).Path
            break
        }
    }
}
if (-not $ResolvedVcpkg) {
    throw "vcpkg toolchain not found. Checked: $($VcpkgCandidates -join ', '). Pass -VcpkgRoot <path>."
}
$ToolchainFile = Join-Path $ResolvedVcpkg "scripts\buildsystems\vcpkg.cmake"

# Prefer CLion-bundled CMake/Ninja when available (matches local VS 18 environment).
$ClionCmakeDir = Join-Path $env:LOCALAPPDATA "Programs\CLion\bin\cmake\win\x64\bin"
$ClionNinja = Join-Path $env:LOCALAPPDATA "Programs\CLion\bin\ninja\win\x64\ninja.exe"
if (Test-Path (Join-Path $ClionCmakeDir "cmake.exe")) {
    $env:PATH = "$ClionCmakeDir;$env:PATH"
}
$NinjaExe = $null
if (Test-Path $ClionNinja) {
    $NinjaDir = Split-Path -Parent $ClionNinja
    $env:PATH = "$NinjaDir;$env:PATH"
    $NinjaExe = $ClionNinja
} else {
    $ninjaCmd = Get-Command ninja -ErrorAction SilentlyContinue
    if ($ninjaCmd) { $NinjaExe = $ninjaCmd.Source }
}
if (-not $NinjaExe) {
    throw "ninja.exe not found (checked CLion bundle and PATH)."
}

# Initialize MSVC x64 developer environment via temporary .bat / vcvars64.bat.
if (-not (Get-Command cl.exe -ErrorAction SilentlyContinue) -or -not $env:INCLUDE) {
    $VsWhere = Join-Path ${env:ProgramFiles(x86)} "Microsoft Visual Studio\Installer\vswhere.exe"
    $VsPath = $null
    if (Test-Path $VsWhere) {
        $VsPath = (& $VsWhere -latest -prerelease -products '*' `
            -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 `
            -property installationPath | Select-Object -First 1)
    }
    if (-not $VsPath -and (Test-Path "C:\Program Files\Microsoft Visual Studio\18\Insiders")) {
        $VsPath = "C:\Program Files\Microsoft Visual Studio\18\Insiders"
    }
    if (-not $VsPath) {
        throw "Visual Studio with MSVC x64 tools was not found."
    }
    $VcVars = Join-Path $VsPath "VC\Auxiliary\Build\vcvars64.bat"
    if (-not (Test-Path $VcVars)) {
        throw "vcvars64.bat not found under $VsPath"
    }
    $TempBat = Join-Path ([System.IO.Path]::GetTempPath()) ("ox-vcvars-" + [System.Guid]::NewGuid().ToString("N") + ".bat")
    try {
        Set-Content -Path $TempBat -Value "@echo off`r`ncall `"$VcVars`" >nul 2>&1`r`nif errorlevel 1 exit /b 1`r`nset" -Encoding ASCII
        Write-Host "==> Initializing MSVC x64 via $VcVars" -ForegroundColor Cyan
        $envLines = cmd /c "`"$TempBat`""
        if ($LASTEXITCODE -ne 0) { throw "vcvars64.bat failed." }
        foreach ($line in $envLines) {
            if ($line -match '^([^=]+)=(.*)$') {
                Set-Item -Path "Env:$($Matches[1])" -Value $Matches[2]
            }
        }
    } finally {
        if (Test-Path $TempBat) { Remove-Item -Path $TempBat -Force -ErrorAction SilentlyContinue }
    }
    if (-not $env:INCLUDE) {
        throw "INCLUDE is empty after initializing MSVC developer environment."
    }
}
$env:VSLANG = "1033"

Write-Host "==> Native Windows wheel build configuration:" -ForegroundColor Green
Write-Host "    Version    : $Version"
Write-Host "    RepoRoot   : $RepoRoot"
Write-Host "    BuildDir   : $BuildDir"
Write-Host "    OutputDir  : $OutputDir"
Write-Host "    Python     : $Python"
Write-Host "    vcpkg      : $ResolvedVcpkg"
Write-Host "    Ninja      : $NinjaExe"

# Verify IDL generated outputs and codegen presence.
Invoke-Checked "Checking IDL products (tools/idl_compiler.py --check)" {
    & $Python -B (Join-Path $RepoRoot "tools\idl_compiler.py") --check
}

$GeneratedDir = Join-Path $RepoRoot "generated\gen_include"
if (-not $SkipCodegen -and -not (Test-Path $GeneratedDir)) {
    Push-Location (Join-Path $RepoRoot "tools")
    try {
        Invoke-Checked "Generating OOXML code (tools/codegen)" {
            & $Python -m codegen --data-dir ../data --output-dir ../generated
        }
    } finally {
        Pop-Location
    }
} elseif (-not (Test-Path $GeneratedDir)) {
    throw "$GeneratedDir does not exist and -SkipCodegen was specified."
}

# Configure and build single-boundary static-CRT DLLs.
$CmakeArgs = @(
    "-S", $RepoRoot,
    "-B", $BuildDir,
    "-G", "Ninja",
    "-DCMAKE_BUILD_TYPE=Release",
    "-DCMAKE_MAKE_PROGRAM=$($NinjaExe.Replace('\', '/'))",
    "-DCMAKE_TOOLCHAIN_FILE=$($ToolchainFile.Replace('\', '/'))",
    "-DVCPKG_TARGET_TRIPLET=x64-windows-static",
    "-DCMAKE_MSVC_RUNTIME_LIBRARY=MultiThreaded",
    "-DOPENXML_SINGLE_BOUNDARY=ON",
    "-DOPENXML_BUILD_SHARED=ON",
    "-DOPENXML_BUILD_PROTOCOL=ON",
    "-DOPENXML_PYTHON_WHEEL=ON",
    "-DOPENXML_UNITY_BUILD=ON",
    "-DOPENXML_BUILD_TESTS=OFF"
)
Invoke-Checked "Configuring single-boundary static-CRT CMake build" {
    & cmake @CmakeArgs
}

$BuildCmd = @("--build", $BuildDir, "--target", "openxml", "openxml_protocol_c")
if ($Jobs -gt 0) {
    $BuildCmd += @("--parallel", "$Jobs")
} else {
    $BuildCmd += "--parallel"
}
Invoke-Checked "Building openxml.dll and openxml_protocol_c.dll" {
    & cmake @BuildCmd
}

$CoreDll = Join-Path $BuildDir "engine\openxml.dll"
$ProtoDll = Join-Path $BuildDir "engine\openxml_protocol_c.dll"
if (-not (Test-Path $CoreDll)) { throw "Missing built DLL: $CoreDll" }
if (-not (Test-Path $ProtoDll)) { throw "Missing built DLL: $ProtoDll" }

# Stage bindings/python into a clean temporary directory.
$StageRoot = Join-Path ([System.IO.Path]::GetTempPath()) ("openxml-native-win-wheel-" + [System.Guid]::NewGuid().ToString("N"))
$PkgStage = Join-Path $StageRoot "pkg-stage"
$RawDir = Join-Path $StageRoot "raw"
New-Item -ItemType Directory -Path $PkgStage, $RawDir, $OutputDir -Force | Out-Null

try {
    Write-Host "==> Staging bindings/python with bundled DLLs..." -ForegroundColor Cyan
    Copy-Item -Path (Join-Path $RepoRoot "bindings\python\*") -Destination $PkgStage -Recurse -Force
    foreach ($drop in @("tests", "build", ".pytest_cache")) {
        $p = Join-Path $PkgStage $drop
        if (Test-Path $p) { Remove-Item -Path $p -Recurse -Force }
    }
    Get-ChildItem -Path $PkgStage -Filter "*.egg-info" -Directory -ErrorAction SilentlyContinue |
        Remove-Item -Recurse -Force
    Get-ChildItem -Path $PkgStage -Recurse -Directory -Filter "__pycache__" -ErrorAction SilentlyContinue |
        Remove-Item -Recurse -Force

    $NativeDir = Join-Path $PkgStage "openxml\_native"
    New-Item -ItemType Directory -Path $NativeDir -Force | Out-Null
    Copy-Item -Path $CoreDll -Destination (Join-Path $NativeDir "openxml.dll") -Force
    Copy-Item -Path $ProtoDll -Destination (Join-Path $NativeDir "openxml_protocol_c.dll") -Force

    foreach ($notice in @("LICENSE", "LICENSE-AGPL-3.0", "THIRD_PARTY_NOTICES.md")) {
        $src = Join-Path $RepoRoot $notice
        if (Test-Path $src) {
            Copy-Item -Path $src -Destination (Join-Path $PkgStage (Split-Path -Leaf $src)) -Force
        }
    }

    $BuildArgs = @("-m", "pip", "wheel", "--no-deps", "--wheel-dir", $RawDir, $PkgStage)
    Invoke-Checked "Building wheel from staged package" {
        & $Python @BuildArgs
    }

    $RawWheels = @(Get-ChildItem -Path $RawDir -Filter "*.whl" | Sort-Object Name)
    if ($RawWheels.Count -ne 1) {
        throw "Expected exactly 1 raw wheel in $RawDir, found $($RawWheels.Count)."
    }
    $RawWheel = $RawWheels[0].FullName

    $RawParts = $RawWheels[0].BaseName.Split("-")
    $DistVer = ($RawParts[0..1] -join "-")
    $FinalWheel = Join-Path $OutputDir "$DistVer-py3-none-win_amd64.whl"
    if (Test-Path $FinalWheel) { Remove-Item -Path $FinalWheel -Force }

    $RetagPy = @'
import base64, csv, hashlib, io, sys, zipfile
from pathlib import Path

src = Path(sys.argv[1])
dst = Path(sys.argv[2])
new_tag = "py3-none-win_amd64"

with zipfile.ZipFile(src, "r") as zin, zipfile.ZipFile(dst, "w", compression=zipfile.ZIP_DEFLATED) as zout:
    record_name = None
    rows = []
    for info in zin.infolist():
        if info.filename.endswith(".dist-info/RECORD"):
            record_name = info.filename
            continue
        data = zin.read(info.filename)
        if info.filename.endswith(".dist-info/WHEEL"):
            lines = []
            for line in data.decode("utf-8").splitlines():
                if line.startswith("Root-Is-Purelib:"):
                    lines.append("Root-Is-Purelib: false")
                elif line.startswith("Tag:"):
                    lines.append(f"Tag: {new_tag}")
                else:
                    lines.append(line)
            data = ("\n".join(lines) + "\n").encode("utf-8")
        zout.writestr(info, data)
        digest = base64.urlsafe_b64encode(hashlib.sha256(data).digest()).rstrip(b"=").decode("ascii")
        rows.append((info.filename, f"sha256={digest}", str(len(data))))
    if record_name is None:
        raise SystemExit("Error: wheel missing .dist-info/RECORD")
    buf = io.StringIO()
    writer = csv.writer(buf, lineterminator="\n")
    writer.writerows(rows)
    writer.writerow((record_name, "", ""))
    zout.writestr(record_name, buf.getvalue().encode("utf-8"))
'@
    Invoke-Checked "Retagging wheel to py3-none-win_amd64" {
        & $Python -c $RetagPy $RawWheel $FinalWheel
    }

    $Item = Get-Item $FinalWheel
    $Hash = (Get-FileHash -Path $FinalWheel -Algorithm SHA256).Hash.ToLowerInvariant()
    Write-Host "==> Built wheel: $($Item.FullName)" -ForegroundColor Green
    Write-Host "    Size       : $([math]::Round($Item.Length / 1MB, 2)) MB ($($Item.Length) bytes)"
    Write-Host "    SHA-256    : $Hash"

    if (-not $SkipVerify) {
        $VerifyArgs = @((Join-Path $PSScriptRoot "verify_native_windows_wheel.py"), $FinalWheel)
        if ($SkipPytest) { $VerifyArgs += "--skip-pytest" }
        Invoke-Checked "Verifying native Windows wheel" {
            & $Python -B @VerifyArgs
        }
    }
} finally {
    if (-not $KeepStage -and (Test-Path $StageRoot)) {
        Remove-Item -Path $StageRoot -Recurse -Force -ErrorAction SilentlyContinue
    } elseif ($KeepStage) {
        Write-Host "==> Kept staging directory: $StageRoot" -ForegroundColor Yellow
    }
}
