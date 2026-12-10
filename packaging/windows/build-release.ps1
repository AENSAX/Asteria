[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)][string]$QtDirectory,
    [Parameter(Mandatory = $true)][string]$RuntimeDirectory,
    [Parameter(Mandatory = $true)][string]$QtDocumentationDirectory,
    [string]$BuildDirectory
)

$ErrorActionPreference = 'Stop'
$projectRoot = [IO.Path]::GetFullPath((Join-Path $PSScriptRoot '../..'))
$versionMatch = [regex]::Match((Get-Content -LiteralPath (Join-Path $projectRoot 'CMakeLists.txt') -Raw),
    'project\(Asteria\s+VERSION\s+(\d+\.\d+\.\d+)')
if (-not $versionMatch.Success) { throw '无法读取项目版本' }
$version = $versionMatch.Groups[1].Value
if (-not $BuildDirectory) { $BuildDirectory = Join-Path $projectRoot 'build/Release' }
$build = (Resolve-Path -LiteralPath $BuildDirectory).Path
$qt = (Resolve-Path -LiteralPath $QtDirectory).Path
$runtime = (Resolve-Path -LiteralPath $RuntimeDirectory).Path
$docs = (Resolve-Path -LiteralPath $QtDocumentationDirectory).Path
$output = Join-Path $projectRoot 'dist'
$payload = Join-Path $output "Asteria-$version-windows-x64"
$archive = "$payload.zip"
if ((Test-Path -LiteralPath $payload) -or (Test-Path -LiteralPath $archive)) {
    throw "发布目标已存在，请使用新版本或显式处理旧产物：$payload"
}
foreach ($root in @($build, $qt, $runtime, $docs)) {
    if ((Get-Item -LiteralPath $root).Attributes -band [IO.FileAttributes]::ReparsePoint) {
        throw "输入根目录不能为重解析点：$root"
    }
}
foreach ($name in @('Asteria.exe', 'AsteriaMcp.exe')) {
    if (-not (Test-Path -LiteralPath (Join-Path $build $name))) { throw "缺少构建产物：$name" }
}
New-Item -ItemType Directory -Path $payload | Out-Null
foreach ($name in @('Asteria.exe', 'AsteriaMcp.exe')) {
    Copy-Item -LiteralPath (Join-Path $build $name) -Destination $payload
}
foreach ($name in @('onnxruntime.dll','onnxruntime_providers_shared.dll','DirectML.dll')) {
    Copy-Item -LiteralPath (Join-Path $build $name) -Destination $payload
}
New-Item -ItemType Directory -Path (Join-Path $payload 'licenses') -Force | Out-Null
Copy-Item -LiteralPath (Join-Path $build 'licenses/ai') -Destination (Join-Path $payload 'licenses/ai') -Recurse
New-Item -ItemType Directory -Path (Join-Path $payload 'data') -Force | Out-Null
Copy-Item -LiteralPath (Join-Path $build 'data/ffdkj') -Destination (Join-Path $payload 'data/ffdkj') -Recurse
$deploy = Join-Path $qt 'bin/windeployqt.exe'
& $deploy --release --no-translations --no-compiler-runtime --skip-plugin-types qmltooling `
    --qmldir (Join-Path $projectRoot 'qml') --dir $payload `
    (Join-Path $payload 'Asteria.exe') (Join-Path $payload 'AsteriaMcp.exe')
if ($LASTEXITCODE -ne 0) { throw "Qt运行依赖部署失败：$LASTEXITCODE" }

# Only SQLite is used. These are individual files in the new, app-owned payload.
$sqlDrivers = Join-Path $payload 'sqldrivers'
foreach ($file in Get-ChildItem -LiteralPath $sqlDrivers -File) {
    if ($file.Name -ne 'qsqlite.dll') { Remove-Item -LiteralPath $file.FullName }
}
foreach ($file in Get-ChildItem -LiteralPath $runtime -Filter '*.dll' -File) {
    Copy-Item -LiteralPath $file.FullName -Destination $payload
}
foreach ($name in @('Qt6Widgets.dll', 'Qt6Network.dll', 'msvcp140.dll', 'vcruntime140.dll', 'sqldrivers/qsqlite.dll')) {
    if (-not (Test-Path -LiteralPath (Join-Path $payload $name))) { throw "运行依赖缺失：$name" }
}
@'
[Paths]
Prefix=.
Plugins=.
QmlImports=qml
'@ | Set-Content -LiteralPath (Join-Path $payload 'qt.conf') -Encoding ascii

$licenses = Join-Path $payload 'licenses/qt-docs'
New-Item -ItemType Directory -Path (Join-Path $licenses 'qtdoc') -Force | Out-Null
foreach ($name in @('lgpl.html', 'gpl.html', 'licenses-used-in-qt.html')) {
    Copy-Item -LiteralPath (Join-Path $docs "qtdoc/$name") -Destination (Join-Path $licenses 'qtdoc')
}
foreach ($file in Get-ChildItem -LiteralPath $docs -Recurse -File -Filter '*attribution*.html') {
    if ($file.Attributes -band [IO.FileAttributes]::ReparsePoint) { throw '许可证文件不能为重解析点' }
    $relative = [IO.Path]::GetRelativePath($docs, $file.FullName)
    $destination = Join-Path $licenses $relative
    New-Item -ItemType Directory -Path ([IO.Path]::GetDirectoryName($destination)) -Force | Out-Null
    Copy-Item -LiteralPath $file.FullName -Destination $destination
}
@"
Asteria $version (Windows x64)

解压整个目录，运行 Asteria.exe。保留同目录DLL、QML与插件。
安装升级保留收藏库和设置；卸载默认保留，可选择删除并再次确认。
默认数据：%LOCALAPPDATA%\Asteria\Asteria\library
外观/窗口/AI设置：Qt应用配置目录中的 appearance.json / window.json / ai.json
可用 Asteria.exe --library "其他目录" 打开独立收藏库。

本版左侧标签列表在未选中文件时显示最新创建的标签优先。
包含本地AI图片打标、中文标签、批量追加/覆盖，以及最新代码整理和性能优化。
设置 → 人工智能：选择PixAI/WD模型及下载位置，启用后按需下载模型，本机推理。
中文标签开关仅影响后续生成，命中词典保存中文，未命中保留原文。
模型权重独立下载，不包含在本包；已有模型目录与设置在升级时保留。
图标关闭收起到托盘，右键托盘“退出”真正结束；升级前请退出程序。
当前仅打开格式5收藏库；其他旧格式拒绝打开并原样保留，不自动升级。请勿用旧版程序打开当前库。
勿用旧版EXE重新打开已升级的库。

AsteriaMcp.exe 为stdio桥接，可作为MCP客户端的command；默认连接同一收藏库。
桥接按需启动同目录桌面程序，关闭桥接不退出桌面。
浏览器扩展 Asteria Companion 单独提供，不随桌面包自动安装。

本包不含用户收藏、个人配置、字体或开发产物。
Qt授权文本见 licenses/qt-docs；本地AI运行库授权见 licenses/ai，中文词典许可/版本见 data/ffdkj。
保留这两个运行依赖及data目录；Qt资料来源为本地对应版本官方文档。
组件授权说明：https://doc.qt.io/qt-6.5/licenses-used-in-qt.html
"@ | Set-Content -LiteralPath (Join-Path $payload '使用说明.txt') -Encoding utf8
@"
Asteria $version
Platform: windows-x64
Collection format: 5
Qt: $((Get-Item -LiteralPath (Join-Path $qt 'bin/Qt6Core.dll')).VersionInfo.ProductVersion)
Built UTC: $((Get-Item -LiteralPath (Join-Path $build 'Asteria.exe')).LastWriteTimeUtc.ToString('o'))
"@ | Set-Content -LiteralPath (Join-Path $payload 'BUILD.txt') -Encoding utf8

function Get-PeImports([string]$Path) {
    $bytes = [IO.File]::ReadAllBytes($Path)
    $pe = [BitConverter]::ToInt32($bytes, 0x3c)
    if ([BitConverter]::ToUInt32($bytes, $pe) -ne 0x4550 -or [BitConverter]::ToUInt16($bytes, $pe + 4) -ne 0x8664) {
        throw "不是有效x64 PE：$Path"
    }
    $optional = $pe + 24
    if ([BitConverter]::ToUInt16($bytes, $optional) -ne 0x20b) { throw "非PE32+：$Path" }
    $sectionCount = [BitConverter]::ToUInt16($bytes, $pe + 6)
    $sectionTable = $optional + [BitConverter]::ToUInt16($bytes, $pe + 20)
    $mapRva = {
        param([uint32]$rva)
        for ($i = 0; $i -lt $sectionCount; ++$i) {
            $section = $sectionTable + $i * 40
            $address = [BitConverter]::ToUInt32($bytes, $section + 12)
            $size = [Math]::Max([BitConverter]::ToUInt32($bytes, $section + 8), [BitConverter]::ToUInt32($bytes, $section + 16))
            if ($rva -ge $address -and $rva -lt $address + $size) {
                return [int]($rva - $address + [BitConverter]::ToUInt32($bytes, $section + 20))
            }
        }
        throw "无法映射PE RVA：$Path"
    }
    $importRva = [BitConverter]::ToUInt32($bytes, $optional + 120)
    if ($importRva -eq 0) { return }
    $descriptor = & $mapRva $importRva
    while ($true) {
        $nameRva = [BitConverter]::ToUInt32($bytes, $descriptor + 12)
        if ($nameRva -eq 0) { break }
        $nameOffset = & $mapRva $nameRva
        $end = $nameOffset
        while ($bytes[$end] -ne 0) { ++$end }
        [Text.Encoding]::ASCII.GetString($bytes, $nameOffset, $end - $nameOffset)
        $descriptor += 20
    }
}

$files = @(Get-ChildItem -LiteralPath $payload -Recurse -File)
foreach ($file in $files) {
    if ($file.Attributes -band [IO.FileAttributes]::ReparsePoint) { throw '发布目录不能包含重解析点' }
    if ($file.Extension -in @('.pdb', '.lib', '.exp', '.sqlite3', '.db', '.ttf', '.otf') -or
        $file.Name -in @('appearance.json', 'window.json')) { throw "包含非发布文件：$($file.FullName)" }
    if ($file.Extension -notin @('.exe', '.dll')) { continue }
    foreach ($dependency in Get-PeImports $file.FullName) {
        if ($dependency -match '^(api-ms-|ext-ms-)') { continue }
        $present = (Test-Path -LiteralPath (Join-Path $payload $dependency)) -or
            (Test-Path -LiteralPath (Join-Path $file.DirectoryName $dependency))
        if (-not $present -and $dependency -notmatch '^(Qt6|msvcp|vcruntime|concrt|vccorlib)') {
            $present = Test-Path -LiteralPath (Join-Path ([Environment]::SystemDirectory) $dependency)
        }
        if (-not $present) { throw "缺失PE依赖：$($file.Name) -> $dependency" }
    }
}
$entries = foreach ($file in $files | Sort-Object FullName) {
    [ordered]@{path = [IO.Path]::GetRelativePath($payload, $file.FullName).Replace('\', '/'); bytes = $file.Length
        sha256 = (Get-FileHash -LiteralPath $file.FullName -Algorithm SHA256).Hash.ToLowerInvariant()}
}
[ordered]@{name = 'Asteria'; version = $version; platform = 'windows-x64'; files = @($entries)} |
    ConvertTo-Json -Depth 5 | Set-Content -LiteralPath (Join-Path $payload 'manifest.json') -Encoding utf8
[IO.Compression.ZipFile]::CreateFromDirectory($payload, $archive, [IO.Compression.CompressionLevel]::Optimal, $false)
$hash = (Get-FileHash -LiteralPath $archive -Algorithm SHA256).Hash.ToLowerInvariant()
"$hash  $([IO.Path]::GetFileName($archive))" | Set-Content -LiteralPath "$archive.sha256" -Encoding ascii
Get-Item -LiteralPath $archive | Select-Object FullName, Length
