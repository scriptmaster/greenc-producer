[CmdletBinding()]
param(
    [Parameter(Mandatory)][string]$PackageName,
    [Parameter(Mandatory)][string]$Publisher,
    [Parameter(Mandatory)][string]$PublisherDisplayName,
    [Parameter(Mandatory)][string]$Output,
    [string]$Executable = (Join-Path $PSScriptRoot '../greenc_producer.exe'),
    [string]$Version = '1.1.0.0',
    [string]$MakeAppx
)

$ErrorActionPreference = 'Stop'
if ($PackageName -notmatch '^[a-zA-Z0-9.-]{3,50}$') { throw 'Use the Package/Identity/Name from Partner Center.' }
if ($Version -notmatch '^[1-9]\d*\.\d+\.\d+\.0$' -or @($Version.Split('.') | Where-Object { [uint64]$_ -gt 65535 }).Count) {
    throw 'Use a four-part package version with a nonzero major version and zero revision.'
}
[void][Security.Cryptography.X509Certificates.X500DistinguishedName]::new($Publisher)

if (!$MakeAppx) {
    $sdk = Join-Path ${env:ProgramFiles(x86)} 'Windows Kits/10/bin'
    $MakeAppx = Get-ChildItem -LiteralPath $sdk -Directory | Where-Object Name -Match '^\d+\.\d+\.\d+\.\d+$' |
        Sort-Object { [version]$_.Name } -Descending | ForEach-Object { Join-Path $_.FullName 'x64/makeappx.exe' } |
        Where-Object { Test-Path -LiteralPath $_ -PathType Leaf } | Select-Object -First 1
    if (!$MakeAppx) { throw 'Install the Windows SDK or pass -MakeAppx.' }
}

$source = Get-Item -LiteralPath $Executable
$outputFile = [IO.Path]::GetFullPath($Output)
New-Item -ItemType Directory -Path (Split-Path -Parent $outputFile) -Force | Out-Null
$workRoot = New-Item -ItemType Directory -Path (Join-Path $PSScriptRoot '../build/store-work') -Force
$work = New-Item -ItemType Directory -Path (Join-Path $workRoot.FullName ([guid]::NewGuid().ToString('N')))
$payload = New-Item -ItemType Directory -Path (Join-Path $work.FullName 'payload')
$logos = New-Item -ItemType Directory -Path (Join-Path $payload.FullName 'Logos')
Copy-Item -LiteralPath $source.FullName -Destination (Join-Path $payload.FullName 'greenc_producer.exe')

$icon = (Resolve-Path -LiteralPath (Join-Path $PSScriptRoot '../assets/producer-icon.png')).Path
foreach ($size in 44,50,150) {
    & magick $icon -resize "${size}x${size}" -background none -gravity center -extent "${size}x${size}" `
        -strip (Join-Path $logos.FullName "Producer-$size.png")
    if ($LASTEXITCODE -ne 0) { throw "Could not prepare the ${size}px app logo." }
}

$publisherAttr = [Security.SecurityElement]::Escape($Publisher)
$publisherText = [Security.SecurityElement]::Escape($PublisherDisplayName)
$manifest = @"
<?xml version="1.0" encoding="utf-8"?>
<Package xmlns="http://schemas.microsoft.com/appx/manifest/foundation/windows10"
         xmlns:uap="http://schemas.microsoft.com/appx/manifest/uap/windows10"
         xmlns:rescap="http://schemas.microsoft.com/appx/manifest/foundation/windows10/restrictedcapabilities"
         IgnorableNamespaces="uap rescap">
  <Identity Name="$PackageName" Publisher="$publisherAttr" Version="$Version" ProcessorArchitecture="x64" />
  <Properties>
    <DisplayName>GreenC Producer</DisplayName>
    <PublisherDisplayName>$publisherText</PublisherDisplayName>
    <Logo>Logos\Producer-50.png</Logo>
  </Properties>
  <Dependencies>
    <TargetDeviceFamily Name="Windows.Desktop" MinVersion="10.0.17763.0" MaxVersionTested="10.0.22621.0" />
  </Dependencies>
  <Resources><Resource Language="en-us" /></Resources>
  <Applications>
    <Application Id="Producer" Executable="greenc_producer.exe" EntryPoint="Windows.FullTrustApplication">
      <uap:VisualElements DisplayName="GreenC Producer" BackgroundColor="transparent"
                          Description="Edit video and audio, compose in the piano roll, and perform live with two decks."
                          Square150x150Logo="Logos\Producer-150.png" Square44x44Logo="Logos\Producer-44.png" />
    </Application>
  </Applications>
  <Capabilities><rescap:Capability Name="runFullTrust" /></Capabilities>
</Package>
"@
[IO.File]::WriteAllText((Join-Path $payload.FullName 'AppxManifest.xml'), $manifest, [Text.UTF8Encoding]::new($false))

$package = Join-Path $work.FullName 'GreenC-Producer.msix'
& $MakeAppx pack /d $payload.FullName /p $package
if ($LASTEXITCODE -ne 0) { throw 'Windows SDK package validation failed.' }

$unpacked = Join-Path $work.FullName 'verified'
& $MakeAppx unpack /p $package /d $unpacked
if ($LASTEXITCODE -ne 0 -or (Get-FileHash -LiteralPath (Join-Path $unpacked 'greenc_producer.exe')).Hash -ne
    (Get-FileHash -LiteralPath $source.FullName).Hash) { throw 'The packaged executable failed verification.' }

Copy-Item -LiteralPath $package -Destination $outputFile -Force
Get-Item -LiteralPath $outputFile | Select-Object FullName,Length
