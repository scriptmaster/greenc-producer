[CmdletBinding()]
param(
    [Parameter(Mandatory)][string]$Thumbprint,
    [Parameter(Mandatory)][string]$TimestampUrl,
    [Parameter(Mandatory)][string]$Version,
    [Parameter(Mandatory)][string]$Output,
    [string]$Executable = (Join-Path $PSScriptRoot '../greenc_producer.exe'),
    [string]$SignTool
)

$ErrorActionPreference = 'Stop'
$Thumbprint = ($Thumbprint -replace '\s', '').ToUpperInvariant()
if ($Thumbprint -notmatch '^[0-9A-F]{40}$') { throw 'Use the SHA-1 thumbprint of the code-signing certificate.' }
$cert = Get-ChildItem Cert:\CurrentUser\My -CodeSigningCert | Where-Object Thumbprint -EQ $Thumbprint
if (!$cert -or !$cert.HasPrivateKey -or $cert.NotAfter -le (Get-Date)) { throw 'The requested code-signing key is unavailable or expired.' }
$timestamp = [uri]$TimestampUrl
if (!$timestamp.IsAbsoluteUri -or $timestamp.Scheme -ne 'https') { throw 'Use an HTTPS RFC 3161 timestamp URL from the certificate provider.' }

if (!$SignTool) {
    $sdk = Join-Path ${env:ProgramFiles(x86)} 'Windows Kits/10/bin'
    $SignTool = Get-ChildItem -LiteralPath $sdk -Directory | Where-Object Name -Match '^\d+\.\d+\.\d+\.\d+$' |
        Sort-Object { [version]$_.Name } -Descending | ForEach-Object { Join-Path $_.FullName 'x64/signtool.exe' } |
        Where-Object { Test-Path -LiteralPath $_ -PathType Leaf } | Select-Object -First 1
    if (!$SignTool) { throw 'Install the Windows SDK or pass -SignTool.' }
}

function Set-TrustedSignature([string]$File) {
    & $SignTool sign /sha1 $Thumbprint /fd SHA256 /tr $TimestampUrl /td SHA256 $File
    if ($LASTEXITCODE -ne 0) { throw "SignTool could not sign $File." }
    & $SignTool verify /pa /tw /v $File
    $signature = Get-AuthenticodeSignature -LiteralPath $File
    if ($LASTEXITCODE -ne 0 -or $signature.Status -ne 'Valid' -or !$signature.TimeStamperCertificate) {
        throw "The signature on $File is not trusted and timestamped."
    }
}

$source = Get-Item -LiteralPath $Executable
$outputFile = [IO.Path]::GetFullPath($Output)
New-Item -ItemType Directory -Path (Split-Path -Parent $outputFile) -Force | Out-Null
$workRoot = New-Item -ItemType Directory -Path (Join-Path $PSScriptRoot '../build/signing-work') -Force
$work = New-Item -ItemType Directory -Path (Join-Path $workRoot.FullName ([guid]::NewGuid().ToString('N')))
$binary = Join-Path $work.FullName 'greenc_producer.exe'
$package = Join-Path $work.FullName 'GreenC-Producer.msi'
Copy-Item -LiteralPath $source.FullName -Destination $binary
Set-TrustedSignature $binary
& (Join-Path $PSScriptRoot 'build-installer.ps1') -Executable $binary -Version $Version -Output $package
Set-TrustedSignature $package
Copy-Item -LiteralPath $package -Destination $outputFile -Force
Get-FileHash -LiteralPath $outputFile -Algorithm SHA256
