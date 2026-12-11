#Requires -Version 5.1
<#
.SYNOPSIS
    Coilroom.vst3 build ciktisini sistem VST3 klasorune symlink ile baglar (tek seferlik).

.DESCRIPTION
    COPY_PLUGIN_AFTER_BUILD kapali (admin ister, build'i kirar). Onun yerine bu script bir
    kez calistirilir:

        C:\Program Files\Common Files\VST3\Coilroom.vst3  ->  build\vs2026\Coilroom_artefacts\<Config>\VST3\Coilroom.vst3

    Sonraki her build dogrudan DAW'in gordugu yere yazilmis olur; tekrar kopyalamak gerekmez.
    Symlink olusturmak admin yetkisi ister (Program Files + SeCreateSymbolicLinkPrivilege).

    - Dogru yere bagli bir link zaten varsa hicbir sey yapmaz.
    - Baska yere bagli bir link varsa yalnizca link'i degistirir (hedefindeki dosyalara dokunmaz).
    - Orada gercek bir klasor varsa (elle kopyalanmis eski plugin) -Force olmadan durur; -Force ile
      klasoru SILMEZ, "Coilroom.vst3.backup-<tarih>" adiyla kenara alir.

.PARAMETER Configuration
    Baglanacak build: Release (varsayilan) veya Debug.

.PARAMETER Remove
    Link'i kaldirir (sadece link'i; build ciktisina dokunmaz).

.PARAMETER Force
    Hedefte gercek bir klasor varsa onu yedek adla kenara alip link'i olusturur.

.PARAMETER VstDirectory
    Sistem VST3 klasoru. Varsayilan: C:\Program Files\Common Files\VST3

.EXAMPLE
    # Yonetici olarak acilmis PowerShell'de, repo kokunden:
    .\scripts\link-vst3.ps1
    .\scripts\link-vst3.ps1 -Configuration Debug
    .\scripts\link-vst3.ps1 -Remove
#>
[CmdletBinding()]
param(
    [ValidateSet('Release', 'Debug')]
    [string] $Configuration = 'Release',
    [switch] $Remove,
    [switch] $Force,
    [string] $VstDirectory = (Join-Path $env:CommonProgramFiles 'VST3')
)

$ErrorActionPreference = 'Stop'

$repoRoot = Split-Path -Parent $PSScriptRoot
$source   = Join-Path $repoRoot "build\vs2026\Coilroom_artefacts\$Configuration\VST3\Coilroom.vst3"
$link     = Join-Path $VstDirectory 'Coilroom.vst3'

# Hata: mesaj + cikis kodu 1 (Write-Error, -File ile calisinca 0 donebiliyor).
function Stop-WithError([string] $message) {
    [Console]::Error.WriteLine("HATA: $message")
    exit 1
}

function Test-IsAdmin {
    $identity = [Security.Principal.WindowsIdentity]::GetCurrent()
    (New-Object Security.Principal.WindowsPrincipal $identity).IsInRole([Security.Principal.WindowsBuiltInRole]::Administrator)
}

# Windows PowerShell 5.1'de .Target (dizi), PowerShell 7'de .LinkTarget.
function Get-LinkTarget([System.IO.FileSystemInfo] $item) {
    if ($item.PSObject.Properties['LinkTarget'] -and $item.LinkTarget) { return [string] $item.LinkTarget }
    if ($item.PSObject.Properties['Target'] -and $item.Target) { return [string] @($item.Target)[0] }
    return $null
}

function Test-IsLink([System.IO.FileSystemInfo] $item) {
    ($item.Attributes -band [IO.FileAttributes]::ReparsePoint) -ne 0
}

function Remove-Link([string] $path) {
    # Sadece link'in kendisini sil (hedef klasorun icerigine dokunmaz).
    [IO.Directory]::Delete($path)
}

$existing = Get-Item -LiteralPath $link -Force -ErrorAction SilentlyContinue

if ($Remove) {
    if ($null -eq $existing) { Write-Host "Link yok: $link"; exit 0 }
    if (-not (Test-IsLink $existing)) {
        Stop-WithError "$link bir link degil (gercek klasor). Elle kaldirin; script gercek klasoru silmez."
    }
    if (-not (Test-IsAdmin)) { Stop-WithError "Link'i kaldirmak icin PowerShell'i 'Yonetici olarak calistir' ile acin." }
    Remove-Link $link
    Write-Host "Link kaldirildi: $link"
    exit 0
}

if (-not (Test-Path -LiteralPath $source -PathType Container)) {
    Stop-WithError "Build ciktisi bulunamadi: $source`nOnce build alin: cmake --build --preset $($Configuration.ToLower())"
}

$sourceFull = (Resolve-Path -LiteralPath $source).Path

if ($null -ne $existing -and (Test-IsLink $existing)) {
    $target = Get-LinkTarget $existing
    if ($target -and ([IO.Path]::GetFullPath($target).TrimEnd('\') -eq $sourceFull.TrimEnd('\'))) {
        Write-Host "Zaten bagli: $link -> $sourceFull"
        exit 0
    }
}

if (-not (Test-IsAdmin)) {
    Stop-WithError "Symlink olusturmak admin yetkisi ister. PowerShell'i 'Yonetici olarak calistir' ile acip tekrar calistirin."
}

if ($null -ne $existing) {
    if (Test-IsLink $existing) {
        Write-Host "Eski link degistiriliyor (hedef: $(Get-LinkTarget $existing))"
        Remove-Link $link
    }
    elseif ($Force) {
        $backup = "$link.backup-$(Get-Date -Format 'yyyyMMdd-HHmmss')"
        Rename-Item -LiteralPath $link -NewName (Split-Path -Leaf $backup)
        Write-Host "Mevcut klasor kenara alindi: $backup"
    }
    else {
        Stop-WithError "$link gercek bir klasor (muhtemelen elle kopyalanmis plugin). Kenara alinip link kurulsun istiyorsaniz -Force ile calistirin."
    }
}

if (-not (Test-Path -LiteralPath $VstDirectory)) {
    New-Item -ItemType Directory -Path $VstDirectory | Out-Null
}

New-Item -ItemType SymbolicLink -Path $link -Target $sourceFull | Out-Null
Write-Host "Baglandi: $link -> $sourceFull"

# Isim degisikligi: eski MultiFX.vst3 link'i ayni plugin'i (ayni kimlikle)
# ikinci kez gosterir. Sadece link ise kaldirilir; gercek klasore dokunulmaz.
$legacyLink = Join-Path $VstDirectory 'MultiFX.vst3'
$legacy = Get-Item -LiteralPath $legacyLink -Force -ErrorAction SilentlyContinue
if ($null -ne $legacy) {
    if (Test-IsLink $legacy) {
        Remove-Link $legacyLink
        Write-Host "Eski link kaldirildi: $legacyLink"
    }
    else {
        Write-Host "UYARI: $legacyLink gercek bir klasor (eski kopya). DAW'da plugin iki kez gorunmesin diye elle silin."
    }
}
Write-Host "DAW'da plugin listesini yeniden tarayin (rescan)."
