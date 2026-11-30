#Requires -Version 7.0
<#
.SYNOPSIS
    按 code/scripts 下的 JSON 配置构建 MineLink CLI。

.DESCRIPTION
    build-info.json（入库）：Common.rootDir 为相对本脚本目录的源码根目录，
    Common.generator 为 CMake 生成器，Common.defines 为附带的 -D 缓存变量；
    Minelink_CLI 条目给出构建目录、构建类型与目标。
    local-info.json（本机配置、不入库）：ninja、c-compiler、cpp-compiler 的绝对路径。
    并行度取本机逻辑 CPU 数。

.EXAMPLE
    pwsh -File code/scripts/BuildMinelink.ps1
#>

Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'

$buildInfoPath = Join-Path $PSScriptRoot 'build-info.json'
$localInfoPath = Join-Path $PSScriptRoot 'local-info.json'
$entryName = 'Minelink_CLI'

function Get-JsonFile {
    param([string]$Path)

    if (-not (Test-Path -LiteralPath $Path -PathType Leaf)) {
        throw "配置文件不存在: $Path"
    }

    return Get-Content -LiteralPath $Path -Raw | ConvertFrom-Json -AsHashtable
}

function Get-ConfigValue {
    param(
        [System.Collections.IDictionary]$Config,
        [string]$Key,
        [string]$Location
    )

    if (-not $Config.ContainsKey($Key) -or [string]::IsNullOrWhiteSpace([string]$Config[$Key])) {
        throw "$Location 缺少配置项: $Key"
    }

    return [string]$Config[$Key]
}

function Resolve-ConfigPath {
    param([string]$BaseDir, [string]$Path)

    if ([System.IO.Path]::IsPathRooted($Path)) {
        return [System.IO.Path]::GetFullPath($Path)
    }

    return [System.IO.Path]::GetFullPath((Join-Path $BaseDir $Path))
}

$buildInfo = Get-JsonFile $buildInfoPath
$localInfo = Get-JsonFile $localInfoPath

foreach ($section in 'Common', $entryName) {
    if (-not $buildInfo.ContainsKey($section)) {
        throw "build-info.json 缺少 $section 节"
    }
}

$common = $buildInfo['Common']
$entry = $buildInfo[$entryName]

$rootDir = Resolve-ConfigPath $PSScriptRoot (Get-ConfigValue $common 'rootDir' 'build-info.json 的 Common')
if (-not (Test-Path -LiteralPath $rootDir -PathType Container)) {
    throw "rootDir 不存在: $rootDir"
}

$buildDir = Resolve-ConfigPath $rootDir (Get-ConfigValue $entry 'buildDir' "build-info.json 的 $entryName")
$config = Get-ConfigValue $entry 'config' "build-info.json 的 $entryName"
$target = Get-ConfigValue $entry 'target' "build-info.json 的 $entryName"
$generator = Get-ConfigValue $common 'generator' 'build-info.json 的 Common'

$makeProgram = Get-ConfigValue $localInfo 'ninja' 'local-info.json'
$cCompiler = Get-ConfigValue $localInfo 'c-compiler' 'local-info.json'
$cppCompiler = Get-ConfigValue $localInfo 'cpp-compiler' 'local-info.json'

foreach ($tool in @(
    [pscustomobject]@{ Key = 'ninja'; Path = $makeProgram }
    [pscustomobject]@{ Key = 'c-compiler'; Path = $cCompiler }
    [pscustomobject]@{ Key = 'cpp-compiler'; Path = $cppCompiler }
)) {
    if (-not (Test-Path -LiteralPath $tool.Path -PathType Leaf)) {
        throw "local-info.json 中的 $($tool.Key) 不存在: $($tool.Path)"
    }
}

$defineArgs = @()
if ($common.ContainsKey('defines')) {
    $defines = $common['defines']
    foreach ($key in $defines.Keys) {
        $defineArgs += "-D$key=$($defines[$key])"
    }
}

$configureArgs = @(
    '-S', $rootDir
    '-B', $buildDir
    '-G', $generator
    "-DCMAKE_BUILD_TYPE=$config"
    "-DCMAKE_MAKE_PROGRAM=$makeProgram"
    "-DCMAKE_C_COMPILER=$cCompiler"
    "-DCMAKE_CXX_COMPILER=$cppCompiler"
) + $defineArgs

$jobs = [Environment]::ProcessorCount

Write-Host "[build] 配置 $entryName ($config) -> $buildDir"
& cmake @configureArgs
if ($LASTEXITCODE -ne 0) {
    throw "cmake 配置失败（退出码 $LASTEXITCODE）"
}

Write-Host "[build] 编译 $target（并行度 $jobs）"
& cmake --build $buildDir --target $target --parallel $jobs
if ($LASTEXITCODE -ne 0) {
    throw "cmake 编译失败（退出码 $LASTEXITCODE）"
}
