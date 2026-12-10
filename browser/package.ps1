#Requires -Version 7.0
[CmdletBinding()]
param()

$ErrorActionPreference = 'Stop'
$projectRoot = [IO.Path]::GetFullPath((Join-Path $PSScriptRoot '..'))
$source = (Resolve-Path -LiteralPath (Join-Path $PSScriptRoot 'companion')).Path
$manifest = Get-Content -LiteralPath (Join-Path $source 'manifest.json') -Raw -Encoding utf8 | ConvertFrom-Json
if ($manifest.name -ne 'Asteria Companion' -or $manifest.manifest_version -ne 3 -or $manifest.version -notmatch '^\d+\.\d+\.\d+(\.\d+)?$') {
    throw '扩展身份或版本无效'
}
foreach ($item in @((Get-Item -LiteralPath $source)) + @(Get-ChildItem -LiteralPath $source -Recurse -Force)) {
    if ($item.Attributes -band [IO.FileAttributes]::ReparsePoint) { throw "扩展目录不能包含重解析点：$($item.FullName)" }
}
$outputDirectory = Join-Path $projectRoot 'dist'
New-Item -ItemType Directory -Path $outputDirectory -Force | Out-Null
$output = Join-Path $outputDirectory "Asteria-Companion-$($manifest.version).zip"
Compress-Archive -Path (Join-Path $source '*') -DestinationPath $output -Force
$hash = (Get-FileHash -LiteralPath $output -Algorithm SHA256).Hash.ToLowerInvariant()
"$hash  $([IO.Path]::GetFileName($output))" | Set-Content -LiteralPath "$output.sha256" -Encoding ascii
Get-Item -LiteralPath $output | Select-Object FullName, Length
