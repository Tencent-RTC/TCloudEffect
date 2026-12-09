# 构建 TRTCEffectDemo（x64 / MFC）。
#
#   .\build.ps1
#   .\build.ps1 -Configuration Debug
#
# 依赖：Visual Studio 2019+（含 C++ 桌面开发 + MFC 组件）+ Windows 10 SDK。

param(
    [string]$Configuration = "Release"
)

$ErrorActionPreference = "Stop"
$root = Split-Path -Parent $PSScriptRoot
$solution = Join-Path $root "TRTCEffectDemo.sln"

if (-not (Test-Path $solution)) { throw "找不到解决方案：$solution" }

$vswhere = Join-Path ${env:ProgramFiles(x86)} "Microsoft Visual Studio\Installer\vswhere.exe"
if (-not (Test-Path $vswhere)) { throw "未找到 vswhere.exe，请先安装 Visual Studio。" }

$install = & $vswhere -latest -products * -requires Microsoft.Component.MSBuild -property installationPath
if (-not $install) { throw "未找到带 MSBuild 的 Visual Studio 安装。" }

$msbuild = Join-Path $install "MSBuild\Current\Bin\MSBuild.exe"
if (-not (Test-Path $msbuild)) { $msbuild = Join-Path $install "MSBuild\15.0\Bin\MSBuild.exe" }
if (-not (Test-Path $msbuild)) { throw "未找到 MSBuild.exe。" }

# MFC 是必须的：UseOfMfc=Dynamic 需要 atlmfc 的头文件与库。
$mfcHeader = Get-ChildItem (Join-Path $install "VC\Tools\MSVC") -Directory -ErrorAction SilentlyContinue |
    ForEach-Object { Join-Path $_.FullName "atlmfc\include\afxwin.h" } |
    Where-Object { Test-Path $_ } |
    Select-Object -First 1
if (-not $mfcHeader) {
    Write-Host ""
    Write-Host "缺少 MFC 组件，无法构建。" -ForegroundColor Yellow
    Write-Host "处理方式：打开 Visual Studio Installer → 修改 → 单个组件，勾选"
    Write-Host "  「适用于最新 v142 生成工具的 C++ MFC (x86 和 x64)」"
    Write-Host "或命令行："
    Write-Host ("  `"{0}`" modify --installPath `"{1}`" --add Microsoft.VisualStudio.Component.VC.ATLMFC --quiet" -f `
        (Join-Path ${env:ProgramFiles(x86)} "Microsoft Visual Studio\Installer\vs_installer.exe"), $install)
    Write-Host ""
    exit 1
}

# SDK 就绪检查：缺文件时直接给出处理方式，而不是让编译报一堆找不到头文件。
$trtcPaths = @("sdk\trtc\include\TRTC\ITRTCCloud.h", "sdk\trtc\lib\liteav.lib")
$effectPaths = @("sdk\tcloud_effect\include\tcloud_effect.hpp", "sdk\tcloud_effect\lib\tcloud_effect_static.lib")
$missingTrtc = @($trtcPaths | Where-Object { -not (Test-Path (Join-Path $root $_)) })
$missingEffect = @($effectPaths | Where-Object { -not (Test-Path (Join-Path $root $_)) })

if ($missingTrtc.Count -gt 0) {
    throw ("缺少 TRTC Windows SDK：`n  " + ($missingTrtc -join "`n  ") +
        "`n请人工把 SDK\CPlusPlus\Win64\ 下的 include\ 与 lib\ 复制到 sdk\trtc\（本脚本不负责获取）。")
}
if ($missingEffect.Count -gt 0) {
    throw ("缺少云特效 SDK：`n  " + ($missingEffect -join "`n  ") +
        "`nSDK 随本包附带，应位于 demo\sdk\tcloud_effect\；若已缺失，请重新获取完整包（见 sdk\DOWNLOAD.md）。")
}

Write-Host "构建 $Configuration|x64 ..."
& $msbuild $solution /p:Configuration=$Configuration /p:Platform=x64 /m /v:m /nologo
if ($LASTEXITCODE -ne 0) { throw "构建失败（exit=$LASTEXITCODE）" }

$outDir = Join-Path $root "x64\$Configuration"
Write-Host ""
Write-Host "产物：$outDir"
$required = @("TRTCEffectDemo.exe", "liteav.dll", "liteav_screen.dll",
              "txffmpeg.dll", "txsoundtouch.dll", "demo.ini")
$missing = @()
foreach ($name in $required) {
    if (-not (Test-Path (Join-Path $outDir $name))) { $missing += $name }
}
Get-ChildItem $outDir -File -ErrorAction SilentlyContinue |
    Select-Object Name, @{n = "MB"; e = { "{0:N1}" -f ($_.Length / 1MB) } } |
    Format-Table -AutoSize

if ($missing.Count -gt 0) {
    Write-Host ("运行时缺少：" + ($missing -join ", ")) -ForegroundColor Yellow
    Write-Host "请检查 Post-Build 事件是否执行，或手动从 sdk 目录拷贝。"
    exit 1
}

Write-Host "完成。请编辑 $outDir\demo.ini 后运行 TRTCEffectDemo.exe。" -ForegroundColor Green
