#requires -Version 5.1
<#
.SYNOPSIS
    拉取 YOLO 绿色运行包（YOLO_CPU / YOLO_GPU）并部署到 exe 的 tools 目录。

.DESCRIPTION
    绿色包体积较大，不纳入 git 仓库。本脚本支持两种方式：
      1. 从 URL 下载 zip（curl 断点续传），自动解压、校验；
      2. 直接使用本地已下载的 zip（-ArchivePath）。

    zip 结构两种均可：
      a) 顶层为 YOLO_CPU/ 目录；
      b) 压缩包根目录直接是 python/、scripts/、models/。

.EXAMPLE
    .\Get-GreenEnv.ps1 -Package CPU -Url "https://example.com/YOLO_CPU.zip"

.EXAMPLE
    .\Get-GreenEnv.ps1 -Package CPU -ArchivePath "D:\download\YOLO_CPU.zip"

.EXAMPLE
    .\Get-GreenEnv.ps1 -Package All        # 使用脚本内置的默认下载地址

.EXAMPLE
    .\Get-GreenEnv.ps1 -SyncScripts        # 只从 GitHub 仓库同步自写 Python 脚本
#>
[CmdletBinding()]
param(
    [ValidateSet('CPU', 'GPU', 'All')]
    [string]$Package = 'CPU',

    # 下载地址；留空则使用下方 $Packages 中配置的默认地址
    [string]$Url = '',

    # 本地 zip 路径，指定后跳过下载
    [string]$ArchivePath = '',

    # 部署目录，留空则默认为 <YOLO>/x64/Release/tools
    [string]$DestDir = '',

    # 已存在有效绿色包时也强制重新部署
    [switch]$Force,

    # 从 GitHub 开源仓库同步自写 Python 脚本到绿色包 scripts（不下载第三方环境）
    [switch]$SyncScripts,

    # 脚本来源仓库与分支，fork 后可改
    [string]$Repo = 'lingkongkey/YOLO',
    [string]$Branch = 'main'
)

$ErrorActionPreference = 'Stop'

if ([string]::IsNullOrWhiteSpace($DestDir)) {
    $DestDir = Join-Path $PSScriptRoot 'x64\Release\tools'
}

# 默认下载地址与可选 SHA256 校验值，发布绿色包后填在这里即可免参数使用
$Packages = @{
    CPU = @{ Dir = 'YOLO_CPU'; Url = ''; Sha256 = '' }
    GPU = @{ Dir = 'YOLO_GPU'; Url = ''; Sha256 = '' }
}

function Test-GreenEnv([string]$Path) {
    return (Test-Path (Join-Path $Path 'python\python.exe')) -and
           (Test-Path (Join-Path $Path 'scripts\train.py'))
}

function Resolve-PackageUrlFromRelease([string]$AssetName) {
    # 从开源仓库最新 Release 中查找绿色包资产，例如 YOLO_CPU.zip
    try {
        [Net.ServicePointManager]::SecurityProtocol = [Net.SecurityProtocolType]::Tls12
        $api  = "https://api.github.com/repos/$Repo/releases/latest"
        $rel  = Invoke-RestMethod -Uri $api -Headers @{ 'User-Agent' = 'YOLO-Get-GreenEnv' } -TimeoutSec 30
        $item = @($rel.assets) | Where-Object { $_.name -eq $AssetName } | Select-Object -First 1
        if ($null -ne $item) { return $item.browser_download_url }
    }
    catch {
        Write-Warning "读取 $Repo 最新 Release 失败：$($_.Exception.Message)"
    }
    return ''
}

function Sync-Scripts {
    $dest = Join-Path $DestDir 'YOLO_CPU\scripts'
    if (-not (Test-Path $dest)) {
        throw "脚本目录不存在：$dest，请先部署 CPU 绿色包。"
    }

    [Net.ServicePointManager]::SecurityProtocol = [Net.SecurityProtocolType]::Tls12
    $rawBase = "https://raw.githubusercontent.com/$Repo/$Branch/YOLO/scripts"
    $files = $null

    # 优先用 GitHub API 列出 scripts 下的全部 .py，仓库新增脚本也能自动同步
    try {
        $api  = "https://api.github.com/repos/$Repo/contents/YOLO/scripts?ref=$Branch"
        $resp = Invoke-RestMethod -Uri $api -Headers @{ 'User-Agent' = 'YOLO-Get-GreenEnv' } -TimeoutSec 30
        $files = @($resp) | Where-Object { $_.name -like '*.py' } |
                 ForEach-Object { @{ Name = $_.name; Url = $_.download_url } }
    }
    catch {
        Write-Warning "获取脚本清单失败，改用内置清单：$($_.Exception.Message)"
    }

    if (-not $files) {
        $names = @('ai_annotate.py', 'auto_annotate.py', 'export_model.py', 'export_ncnn.py',
                   'infer_ui.py', 'keyolo_tar.py', 'pack_dataset.py', 'screenshot.py',
                   'tar_dataset.py', 'test.py', 'train.py')
        $files = $names | ForEach-Object { @{ Name = $_; Url = "$rawBase/$_" } }
    }

    foreach ($f in $files) {
        $ok = $false
        for ($i = 1; $i -le 4 -and -not $ok; $i++) {
            & curl.exe -L -fsS --connect-timeout 30 -o (Join-Path $dest $f.Name) $f.Url
            if ($LASTEXITCODE -eq 0) { $ok = $true; break }
            Start-Sleep -Seconds 2
        }
        if (-not $ok) { throw "脚本下载失败：$($f.Name)" }
        Write-Host "[脚本] $($f.Name)"
    }

    # 清掉旧字节码缓存，确保下次运行使用新脚本
    $cache = Join-Path $dest '__pycache__'
    if (Test-Path $cache) { Remove-Item $cache -Recurse -Force }
    Write-Host "[完成] 自写脚本已同步到 $dest"
}

function Install-GreenPackage([string]$Name) {
    $info   = $Packages[$Name]
    $target = Join-Path $DestDir $info.Dir

    if ((Test-GreenEnv $target) -and -not $Force) {
        Write-Host "[跳过] $Name 绿色包已存在：$target"
        return
    }

    $zip = $ArchivePath
    if ([string]::IsNullOrWhiteSpace($zip)) {
        $u = $Url
        if ([string]::IsNullOrWhiteSpace($u)) { $u = $info.Url }
        if ([string]::IsNullOrWhiteSpace($u)) {
            $assetName = $info.Dir + '.zip'
            Write-Host "[查找] $Repo 最新 Release 中的 $assetName"
            $u = Resolve-PackageUrlFromRelease $assetName
        }
        if ([string]::IsNullOrWhiteSpace($u)) {
            throw "未找到 $Name 绿色包下载地址：脚本未配置，且 $Repo 最新 Release 中没有 $($info.Dir).zip。请先把绿色包 zip 上传到该仓库 Release，或用 -Url / -ArchivePath 指定。"
        }

        $zip = Join-Path $env:TEMP ($info.Dir + '.zip')
        Write-Host "[下载] $u"
        & curl.exe -L -C - --retry 3 --connect-timeout 30 -o $zip $u
        if ($LASTEXITCODE -ne 0) { throw "下载失败，curl 退出码 $LASTEXITCODE" }
    }
    elseif (-not (Test-Path $zip)) {
        throw "找不到压缩包：$zip"
    }

    if (-not [string]::IsNullOrWhiteSpace($info.Sha256)) {
        $hash = (Get-FileHash $zip -Algorithm SHA256).Hash
        if ($hash -ne $info.Sha256) { throw "SHA256 校验失败：$hash，期望 $($info.Sha256)" }
        Write-Host '[校验] SHA256 通过'
    }

    $extract = Join-Path $env:TEMP ($info.Dir + '_extract')
    if (Test-Path $extract) { Remove-Item $extract -Recurse -Force }
    Write-Host "[解压] $zip"
    Expand-Archive -Path $zip -DestinationPath $extract -Force

    # 兼容“顶层带目录”和“根目录即包内容”两种打包方式
    $root = $extract
    if (Test-Path (Join-Path $extract $info.Dir)) { $root = Join-Path $extract $info.Dir }

    if (-not (Test-GreenEnv $root)) {
        throw "压缩包结构不正确：未找到 python\python.exe 或 scripts\train.py"
    }

    if (Test-Path $target) { Remove-Item $target -Recurse -Force }
    New-Item -ItemType Directory -Force -Path $DestDir | Out-Null
    Move-Item $root $target
    Remove-Item $extract -Recurse -Force -ErrorAction SilentlyContinue

    if (-not (Test-GreenEnv $target)) { throw "部署后校验失败：$target" }
    Write-Host "[完成] $Name 绿色包已部署到 $target"
}

# 只给 -SyncScripts 时不同步绿色包，仅更新自写脚本
if ($SyncScripts -and -not $PSBoundParameters.ContainsKey('Package')) {
    Sync-Scripts
    Write-Host '全部完成。'
    return
}

$names = if ($Package -eq 'All') { @('CPU', 'GPU') } else { @($Package) }
foreach ($n in $names) { Install-GreenPackage $n }
if ($SyncScripts) { Sync-Scripts }
Write-Host '全部完成。'
