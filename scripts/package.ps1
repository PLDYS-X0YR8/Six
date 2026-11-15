# SixEngine 发布包打包脚本
# 产出 Engine.zip: Engine.dll / Engine.lib / Editor.exe / builtins / src / vendor(仅公开头文件依赖)
#
# 用法:
#   .\package.ps1                      # 默认 Debug x64
#   .\package.ps1 -Config Release
#   .\package.ps1 -OutDir D:\somewhere
param(
    [string]$Config = 'Debug',
    [string]$Platform = 'x64',
    [string]$OutDir = ''
)

$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $MyInvocation.MyCommand.Path
if (-not $OutDir) { $OutDir = Join-Path $root "out\package\$Config" }

$engineOut = Join-Path $root "Engine\out\$Platform\$Config"
$editorExe = Join-Path $root "Editor\out\$Platform\$Config\Editor.exe"

Write-Host "=== 1. check inputs ===" -ForegroundColor Cyan
foreach ($f in @(
    (Join-Path $engineOut 'Engine.dll'),
    (Join-Path $engineOut 'Engine.lib'),
    $editorExe,
    (Join-Path $root 'Engine\builtins\Shader\DefaultShader.vert'),
    (Join-Path $root 'Engine\builtins\Texture\DefaultTexture.png'))) {
    if (-not (Test-Path $f)) { Write-Error "missing: $f" }
    Write-Host "  ok  $f"
}

Write-Host "=== 2. stage ===" -ForegroundColor Cyan
if (Test-Path $OutDir) { Remove-Item $OutDir -Recurse -Force }
New-Item -ItemType Directory -Path $OutDir -Force | Out-Null

Copy-Item (Join-Path $engineOut 'Engine.dll') $OutDir -Force
Copy-Item (Join-Path $engineOut 'Engine.lib') $OutDir -Force
Copy-Item $editorExe $OutDir -Force

# 内置资源: 运行时从 Engine.dll 同级的 builtins/ 加载, 缺了材质会全黑
Copy-Item (Join-Path $root 'Engine\builtins') $OutDir -Recurse -Force

# 引擎源码: 只为方便阅读(外部项目不要把这里的 .cpp 编进自己的工程)
Copy-Item (Join-Path $root 'Engine\src') $OutDir -Recurse -Force

# ★ vendor: 引擎公开头文件依赖的第三方头文件。
#   少了它们, 外部项目 include <SixEngine.h> 会直接 C1083 找不到 glm/glm.hpp。
#   ★ 包内路径必须和仓库里完全一致, README 的 include 路径才能照抄:
#       vendor/glm/glm/glm.hpp
#       vendor/GLFW/glfw3.h
#       vendor/glad/include/glad/glad.h
#       vendor/stb_image/stb_image.h
#       vendor/json/json.hpp
#       vendor/assimp/include/assimp/Importer.hpp
#   这里只带公开头文件, 不带 lib / 源码 / 文档。
$vendorOut = Join-Path $OutDir 'vendor'
New-Item -ItemType Directory -Path $vendorOut -Force | Out-Null
$vendorRel = @(
    'glm\glm',
    'GLFW',
    'glad\include',
    'stb_image',
    'json',
    'assimp\include'
)
foreach ($rel in $vendorRel) {
    $src = Join-Path $root ("vendor\" + $rel)
    if (-not (Test-Path $src)) { Write-Host "  skip (missing): $rel" -ForegroundColor Yellow; continue }
    $dst = Join-Path $vendorOut $rel
    New-Item -ItemType Directory -Path $dst -Force | Out-Null
    Copy-Item (Join-Path $src '*') $dst -Recurse -Force
    Write-Host "  vendor/$rel"
}

Write-Host "=== 3. zip ===" -ForegroundColor Cyan
$zip = Join-Path $root "Engine\out\$Platform\$Config\Engine.zip"
if (Test-Path $zip) { Remove-Item $zip -Force }
Compress-Archive -Path (Join-Path $OutDir '*') -DestinationPath $zip -CompressionLevel Optimal
$mb = [math]::Round((Get-Item $zip).Length / 1MB, 2)
Write-Host "  $zip  ($mb MB)"

Write-Host "=== 4. verify content ===" -ForegroundColor Cyan
Add-Type -AssemblyName System.IO.Compression.FileSystem
$z = [System.IO.Compression.ZipFile]::OpenRead($zip)
$names = $z.Entries | ForEach-Object { $_.FullName }
$z.Dispose()
foreach ($must in @('Engine.dll', 'Engine.lib', 'Editor.exe',
        'builtins/Shader/DefaultShader.vert', 'builtins/Texture/DefaultTexture.png',
        'vendor/glm/glm/glm.hpp', 'vendor/GLFW/glfw3.h',
        'vendor/glad/include/glad/glad.h', 'vendor/stb_image/stb_image.h',
        'vendor/json/json.hpp',
        'vendor/assimp/include/assimp/Importer.hpp', 'src/SixEngine.h')) {
    $hit = $names | Where-Object { $_ -like "*$must*" } | Select-Object -First 1
    if ($hit) { Write-Host "  OK      $must" }
    else { Write-Host "  MISSING $must" -ForegroundColor Red }
}
Write-Host "`n=== package done ===" -ForegroundColor Green
