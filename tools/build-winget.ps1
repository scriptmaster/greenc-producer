[CmdletBinding()]
param(
    [Parameter(Mandatory)][string]$Installer,
    [Parameter(Mandatory)][string]$Output,
    [string]$Version = '1.1.0',
    [switch]$AllowUnsigned
)

$ErrorActionPreference = 'Stop'
if ($Version -notmatch '^\d+\.\d+\.\d+$') { throw 'Use the three-part MSI version.' }
$InstallerUrl = "https://producer.in.msheriff.com/downloads/$Version/GreenC-Producer.msi"
$schemaVersion = '1.28.0'

$file = Get-Item -LiteralPath $Installer
$signature = Get-AuthenticodeSignature -LiteralPath $file.FullName
if ($signature.Status -ne 'Valid' -and !($AllowUnsigned -and $signature.Status -eq 'NotSigned')) {
    throw 'Use a trusted signature, or pass -AllowUnsigned for an explicitly unsigned MSI.'
}

$msi = New-Object -ComObject WindowsInstaller.Installer
$db = $msi.GetType().InvokeMember('OpenDatabase', 'InvokeMethod', $null, $msi, @($file.FullName, 0))
function Read-MsiProperty([string]$Name) {
    $sql = 'SELECT `Value` FROM `Property` WHERE `Property` = ''' + $Name + ''''
    $view = $db.GetType().InvokeMember('OpenView', 'InvokeMethod', $null, $db, @($sql))
    try {
        [void]$view.GetType().InvokeMember('Execute', 'InvokeMethod', $null, $view, $null)
        $record = $view.GetType().InvokeMember('Fetch', 'InvokeMethod', $null, $view, $null)
        if (!$record) { throw "Installer property $Name is missing." }
        return $record.GetType().InvokeMember('StringData', 'GetProperty', $null, $record, @(1))
    } finally { [void]$view.GetType().InvokeMember('Close', 'InvokeMethod', $null, $view, $null) }
}

if ((Read-MsiProperty 'ProductVersion') -ne $Version -or (Read-MsiProperty 'ProductName') -ne 'GreenC Producer') {
    throw 'The installer name or version does not match the release.'
}
$productCode = Read-MsiProperty 'ProductCode'
[void][guid]::Parse($productCode)

$sha = (Get-FileHash -LiteralPath $file.FullName -Algorithm SHA256).Hash
$versionManifest = @"
# yaml-language-server: `$schema=https://aka.ms/winget-manifest.version.$schemaVersion.schema.json
PackageIdentifier: GreenC.Producer
PackageVersion: $Version
DefaultLocale: en-US
ManifestType: version
ManifestVersion: $schemaVersion
"@
$localeManifest = @"
# yaml-language-server: `$schema=https://aka.ms/winget-manifest.defaultLocale.$schemaVersion.schema.json
PackageIdentifier: GreenC.Producer
PackageVersion: $Version
PackageLocale: en-US
Publisher: GreenC
PublisherUrl: https://msheriff.in/
PublisherSupportUrl: https://producer.in.msheriff.com/#install
PrivacyUrl: https://producer.in.msheriff.com/privacy.html
PackageName: GreenC Producer
PackageUrl: https://producer.in.msheriff.com/
License: Proprietary
ShortDescription: Native Windows editor for video, music, and live DJ sets.
Tags:
- audio
- dj
- video-editor
ManifestType: defaultLocale
ManifestVersion: $schemaVersion
"@
$installerManifest = @"
# yaml-language-server: `$schema=https://aka.ms/winget-manifest.installer.$schemaVersion.schema.json
PackageIdentifier: GreenC.Producer
PackageVersion: $Version
InstallerType: msi
Scope: user
ProductCode: '$productCode'
Installers:
- Architecture: x64
  InstallerUrl: $InstallerUrl
  InstallerSha256: $sha
ManifestType: installer
ManifestVersion: $schemaVersion
"@
$outputDir = New-Item -ItemType Directory -Path $Output -Force
$utf8 = [Text.UTF8Encoding]::new($false)
[IO.File]::WriteAllText((Join-Path $outputDir.FullName 'GreenC.Producer.yaml'), $versionManifest + "`n", $utf8)
[IO.File]::WriteAllText((Join-Path $outputDir.FullName 'GreenC.Producer.locale.en-US.yaml'), $localeManifest + "`n", $utf8)
[IO.File]::WriteAllText((Join-Path $outputDir.FullName 'GreenC.Producer.installer.yaml'), $installerManifest + "`n", $utf8)
Get-Item -LiteralPath $outputDir.FullName
