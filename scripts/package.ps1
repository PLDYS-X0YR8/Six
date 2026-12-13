param(
    [string]$Config = "Debug",
    [string]$Platform = "x64",
    [string]$OutDir = ""
)

$ErrorActionPreference = "Stop"
$root = Resolve-Path (Join-Path $PSScriptRoot "..")

if (-not $OutDir) { 
    $OutDir = Join-Path $root "out\package\$Config" 
}

$engineOut = Join-Path $root "Engine\out\$Platform\$Config"
$editorExe = Join-Path $root "Editor\out\$Platform\$Config\Editor.exe"

Write-Host "=== 1. check inputs ===" -ForegroundColor Cyan
$missing = $false
foreach ($f in @(
    (Join-Path $engineOut "Engine.dll"),
    (Join-Path $engineOut "Engine.lib"),
    $editorExe,
    (Join-Path $root "Engine\builtins\Shader\DefaultShader.vert"),
    (Join-Path $root "Engine\builtins\Texture\DefaultTexture.png"))) {
    if (-not (Test-Path $f)) { 
        Write-Host "  missing: $f" -ForegroundColor Red
        $missing = $true
    } else {
        Write-Host "  ok  $f"
    }
}
if ($missing) { exit 1 }

Write-Host "=== 2. stage ===" -ForegroundColor Cyan
if (Test-Path $OutDir) { Remove-Item $OutDir -Recurse -Force }
New-Item -ItemType Directory -Path $OutDir -Force | Out-Null

Copy-Item (Join-Path $engineOut "Engine.dll") $OutDir -Force
Copy-Item (Join-Path $engineOut "Engine.lib") $OutDir -Force
Copy-Item $editorExe $OutDir -Force

Copy-Item (Join-Path $root "Engine\builtins") $OutDir -Recurse -Force
Copy-Item (Join-Path $root "Engine\src") $OutDir -Recurse -Force

$vendorOut = Join-Path $OutDir "vendor"
New-Item -ItemType Directory -Path $vendorOut -Force | Out-Null
$vendorRel = @(
    "glm\glm",
    "GLFW",
    "glad\include",
    "stb_image",
    "json",
    "assimp\include"
)
foreach ($rel in $vendorRel) {
    $src = Join-Path $root ("vendor\" + $rel)
    if (-not (Test-Path $src)) { continue }
    $dst = Join-Path $vendorOut $rel
    New-Item -ItemType Directory -Path $dst -Force | Out-Null
    Copy-Item (Join-Path $src "*") $dst -Recurse -Force
    Write-Host "  vendor/$rel"
}

Write-Host "=== 3. zip ===" -ForegroundColor Cyan
$zip = Join-Path $root "Engine\out\$Platform\$Config\Engine.zip"
if (Test-Path $zip) { Remove-Item $zip -Force }
Compress-Archive -Path (Join-Path $OutDir "*") -DestinationPath $zip -CompressionLevel Optimal
$mb = [math]::Round((Get-Item $zip).Length / 1MB, 2)
Write-Host "  $zip  ($mb MB)"

Write-Host "=== 4. verify content ===" -ForegroundColor Cyan
Add-Type -AssemblyName System.IO.Compression.FileSystem
$z = [System.IO.Compression.ZipFile]::OpenRead($zip)
$names = $z.Entries | ForEach-Object { $_.FullName -replace '\\', '/' }
$z.Dispose()

$verifyList = @(
    "Engine.dll", "Engine.lib", "Editor.exe",
    "builtins/Shader/DefaultShader.vert", "builtins/Texture/DefaultTexture.png",
    "vendor/glm/glm/glm.hpp", "vendor/GLFW/glfw3.h",
    "vendor/glad/include/glad/glad.h", "vendor/stb_image/stb_image.h",
    "vendor/json/json.hpp",
    "vendor/assimp/include/assimp/Importer.hpp", "src/SixEngine.h"
)
foreach ($must in $verifyList) {
    $hit = $names | Where-Object { $_ -like "*$must*" } | Select-Object -First 1
    if ($hit) { Write-Host "  OK      $must" }
    else { Write-Host "  MISSING $must" -ForegroundColor Red }
}
Write-Host "`n=== package done ===" -ForegroundColor Green