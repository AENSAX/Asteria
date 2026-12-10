[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)]
    [string]$Compiler,
    [string]$PayloadDirectory
)

$ErrorActionPreference = 'Stop'
$projectRoot = [IO.Path]::GetFullPath((Join-Path $PSScriptRoot '../..'))
$cmake = Get-Content -LiteralPath (Join-Path $projectRoot 'CMakeLists.txt') -Raw
$match = [regex]::Match($cmake, 'project\(Asteria\s+VERSION\s+(\d+\.\d+\.\d+)')
if (-not $match.Success) { throw '无法从 CMakeLists.txt 读取版本' }
$version = $match.Groups[1].Value
if (-not $PayloadDirectory) {
    $PayloadDirectory = Join-Path $projectRoot "dist/Asteria-$version-windows-x64"
}
$payload = (Resolve-Path -LiteralPath $PayloadDirectory).Path
$compilerPath = (Resolve-Path -LiteralPath $Compiler).Path
$manifest = Get-Content -LiteralPath (Join-Path $payload 'manifest.json') -Raw -Encoding utf8 | ConvertFrom-Json
if ($manifest.version -ne $version -or $manifest.platform -ne 'windows-x64') {
    throw '发布目录的版本或平台不匹配'
}
foreach ($entry in $manifest.files) {
    $path = [IO.Path]::GetFullPath((Join-Path $payload $entry.path))
    if (-not $path.StartsWith($payload.TrimEnd('\') + '\', [StringComparison]::OrdinalIgnoreCase)) {
        throw '清单包含目录外文件'
    }
    $file = Get-Item -LiteralPath $path
    if ($file.Length -ne $entry.bytes -or (Get-FileHash -LiteralPath $path -Algorithm SHA256).Hash -ne $entry.sha256) {
        throw "文件与清单不匹配：$($entry.path)"
    }
}
$allowed = @($manifest.files.path) + 'manifest.json'
foreach ($file in Get-ChildItem -LiteralPath $payload -Recurse -File) {
    $relative = [IO.Path]::GetRelativePath($payload, $file.FullName).Replace('\', '/')
    if ($relative -notin $allowed) { throw "发布目录含清单之外的文件：$relative" }
    if ($file.Extension -in @('.pdb', '.lib', '.exp', '.sqlite3') -or $file.Name -eq 'appearance.json') {
        throw "发布目录含开发产物或用户数据：$relative"
    }
}
$output = Join-Path $projectRoot 'dist'
& $compilerPath "/DProjectRoot=$projectRoot" "/DAppVersion=$version" "/DPayloadDir=$payload" "/DOutputDir=$output" (Join-Path $PSScriptRoot 'Asteria.iss')
if ($LASTEXITCODE -ne 0) { throw "安装器编译失败：$LASTEXITCODE" }
$installer = Join-Path $output "Asteria-$version-windows-x64-setup.exe"
$hash = (Get-FileHash -LiteralPath $installer -Algorithm SHA256).Hash.ToLowerInvariant()
"$hash  $([IO.Path]::GetFileName($installer))" | Set-Content -LiteralPath "$installer.sha256" -Encoding ascii
Get-Item -LiteralPath $installer | Select-Object FullName, Length
