[CmdletBinding()]
param(
    [string]$Executable = (Join-Path $PSScriptRoot '../greenc_producer.exe'),
    [string]$Output = (Join-Path $PSScriptRoot '../build/release/GreenC-Producer.msi'),
    [string]$Version = '1.0.0'
)

$ErrorActionPreference = 'Stop'
if ($Version -notmatch '^\d+\.\d+\.\d+$' -or ([version]$Version).Major -gt 255 -or
    ([version]$Version).Minor -gt 255 -or ([version]$Version).Build -gt 65535) {
    throw 'Use a three-part Windows Installer version.'
}

$source = Get-Item -LiteralPath $Executable
$outputFile = [IO.Path]::GetFullPath($Output)
$release = Split-Path -Parent $outputFile
New-Item -ItemType Directory -Path $release -Force | Out-Null
$stagingRoot = New-Item -ItemType Directory -Path (Join-Path $PSScriptRoot '../build/installer-work') -Force
$work = New-Item -ItemType Directory -Path (Join-Path $stagingRoot.FullName ([guid]::NewGuid().ToString('N')))
$package = Join-Path $work.FullName 'package.msi'

$sql = [Collections.Generic.List[string]]::new()

function Execute-Sql([string]$Query) {
    $sql.Add($Query.Replace('~', [string][char]96))
}
function Add-Row([string]$Table, [System.Collections.IDictionary]$Fields) {
    $names = ($Fields.Keys | ForEach-Object { "~$_~" }) -join ','
    $values = ($Fields.Values | ForEach-Object {
        if ($_ -is [string]) { "'" + $_.Replace("'", "''") + "'" } else { "$_" }
    }) -join ','
    Execute-Sql "INSERT INTO ~$Table~ ($names) VALUES ($values)"
}

Push-Location -LiteralPath $work.FullName
try {
    Copy-Item -LiteralPath $source.FullName -Destination payload.exe
    @('.OPTION EXPLICIT','.Set Cabinet=on','.Set Compress=on','.Set CompressionType=LZX',
      '.Set CompressionMemory=21','.Set CabinetNameTemplate=producer.cab','.Set DiskDirectoryTemplate=.',
      'payload.exe ProducerExe') | Set-Content -LiteralPath payload.ddf -Encoding ascii
    & makecab.exe /F payload.ddf | Out-Null
    if ($LASTEXITCODE -ne 0 -or !(Test-Path -LiteralPath producer.cab -PathType Leaf)) {
        throw 'Windows could not create the embedded cabinet.'
    }

    $schema = @{
        Property='~Property~ CHAR(72) NOT NULL, ~Value~ CHAR(0) NOT NULL LOCALIZABLE PRIMARY KEY ~Property~'
        Directory='~Directory~ CHAR(72) NOT NULL, ~Directory_Parent~ CHAR(72), ~DefaultDir~ CHAR(255) NOT NULL LOCALIZABLE PRIMARY KEY ~Directory~'
        Component='~Component~ CHAR(72) NOT NULL, ~ComponentId~ CHAR(38), ~Directory_~ CHAR(72) NOT NULL, ~Attributes~ SHORT NOT NULL, ~Condition~ CHAR(255), ~KeyPath~ CHAR(72) PRIMARY KEY ~Component~'
        Feature='~Feature~ CHAR(38) NOT NULL, ~Feature_Parent~ CHAR(38), ~Title~ CHAR(64) LOCALIZABLE, ~Description~ CHAR(255) LOCALIZABLE, ~Display~ SHORT, ~Level~ SHORT NOT NULL, ~Directory_~ CHAR(72), ~Attributes~ SHORT NOT NULL PRIMARY KEY ~Feature~'
        FeatureComponents='~Feature_~ CHAR(38) NOT NULL, ~Component_~ CHAR(72) NOT NULL PRIMARY KEY ~Feature_~, ~Component_~'
        File='~File~ CHAR(72) NOT NULL, ~Component_~ CHAR(72) NOT NULL, ~FileName~ CHAR(255) NOT NULL LOCALIZABLE, ~FileSize~ LONG NOT NULL, ~Version~ CHAR(72), ~Language~ CHAR(20), ~Attributes~ SHORT, ~Sequence~ SHORT NOT NULL PRIMARY KEY ~File~'
        Media='~DiskId~ SHORT NOT NULL, ~LastSequence~ SHORT NOT NULL, ~DiskPrompt~ CHAR(64) LOCALIZABLE, ~Cabinet~ CHAR(255), ~VolumeLabel~ CHAR(32), ~Source~ CHAR(72) PRIMARY KEY ~DiskId~'
        Shortcut='~Shortcut~ CHAR(72) NOT NULL, ~Directory_~ CHAR(72) NOT NULL, ~Name~ CHAR(128) NOT NULL LOCALIZABLE, ~Component_~ CHAR(72) NOT NULL, ~Target~ CHAR(72) NOT NULL, ~Arguments~ CHAR(255), ~Description~ CHAR(255) LOCALIZABLE, ~Hotkey~ SHORT, ~Icon_~ CHAR(72), ~IconIndex~ SHORT, ~ShowCmd~ SHORT, ~WkDir~ CHAR(72), ~DisplayResourceDLL~ CHAR(255), ~DisplayResourceId~ SHORT, ~DescriptionResourceDLL~ CHAR(255), ~DescriptionResourceId~ SHORT PRIMARY KEY ~Shortcut~'
        Registry='~Registry~ CHAR(72) NOT NULL, ~Root~ SHORT NOT NULL, ~Key~ CHAR(255) NOT NULL LOCALIZABLE, ~Name~ CHAR(255) LOCALIZABLE, ~Value~ CHAR(0) LOCALIZABLE, ~Component_~ CHAR(72) NOT NULL PRIMARY KEY ~Registry~'
        Upgrade='~UpgradeCode~ CHAR(38) NOT NULL, ~VersionMin~ CHAR(20), ~VersionMax~ CHAR(20), ~Language~ CHAR(255), ~Attributes~ LONG NOT NULL, ~Remove~ CHAR(255), ~ActionProperty~ CHAR(72) NOT NULL PRIMARY KEY ~UpgradeCode~, ~VersionMin~, ~VersionMax~, ~Language~, ~Attributes~'
    }
    $sequence = '~Action~ CHAR(72) NOT NULL, ~Condition~ CHAR(255), ~Sequence~ SHORT PRIMARY KEY ~Action~'
    foreach ($table in 'InstallExecuteSequence','InstallUISequence','AdminExecuteSequence') { $schema[$table] = $sequence }
    foreach ($table in $schema.Keys) { Execute-Sql "CREATE TABLE ~$table~ ($($schema[$table]))" }

    $upgrade = '{61E5BC32-FAF3-436A-99A1-79D7E0787CAA}'
    $properties = @{
        ProductName='GreenC Producer'; ProductVersion=$Version; ProductLanguage='1033'; Manufacturer='GreenC'
        ProductCode=[guid]::NewGuid().ToString('B').ToUpperInvariant(); UpgradeCode=$upgrade
        SecureCustomProperties='OLDPRODUCTS;PRODUCER_NO_SHORTCUT'; ARPURLINFOABOUT='https://producer.in.msheriff.com/'
    }
    foreach ($key in $properties.Keys) { Add-Row Property ([ordered]@{Property=$key; Value=$properties[$key]}) }
    Add-Row Directory ([ordered]@{Directory='TARGETDIR'; DefaultDir='SourceDir'})
    foreach ($dir in @(@('LocalAppDataFolder','TARGETDIR','.'),@('UserPrograms','LocalAppDataFolder','Programs'),
        @('INSTALLFOLDER','UserPrograms','GREENCPR|GreenC Producer'),@('ProgramMenuFolder','TARGETDIR','.'))) {
        Add-Row Directory ([ordered]@{Directory=$dir[0]; Directory_Parent=$dir[1]; DefaultDir=$dir[2]})
    }
    Add-Row Component ([ordered]@{Component='App'; ComponentId='{C61242FD-4871-40D9-8D63-7085AECC8F49}'; Directory_='INSTALLFOLDER'; Attributes=256; KeyPath='ProducerExe'})
    Add-Row Component ([ordered]@{Component='StartMenu'; ComponentId='{7D732AD9-713E-4F90-A686-1F95B36B4616}'; Directory_='ProgramMenuFolder'; Attributes=260; Condition='NOT PRODUCER_NO_SHORTCUT'; KeyPath='StartMenuMarker'})
    Add-Row Feature ([ordered]@{Feature='Producer'; Title='GreenC Producer'; Display=1; Level=1; Directory_='INSTALLFOLDER'; Attributes=0})
    foreach ($component in 'App','StartMenu') { Add-Row FeatureComponents ([ordered]@{Feature_='Producer'; Component_=$component}) }
    Add-Row File ([ordered]@{File='ProducerExe'; Component_='App'; FileName='GREENCPR.EXE|greenc_producer.exe'; FileSize=$source.Length; Attributes=16384; Sequence=1})
    Add-Row Media ([ordered]@{DiskId=1; LastSequence=1; Cabinet='#producer.cab'})
    Add-Row Shortcut ([ordered]@{Shortcut='ProducerShortcut'; Directory_='ProgramMenuFolder'; Name='GREENCPR|GreenC Producer'; Component_='StartMenu'; Target='[#ProducerExe]'; Description='Open GreenC Producer'; ShowCmd=1; WkDir='INSTALLFOLDER'})
    Add-Row Registry ([ordered]@{Registry='StartMenuMarker'; Root=1; Key='Software\GreenC\Producer'; Name='StartMenu'; Value='#1'; Component_='StartMenu'})
    Add-Row Upgrade ([ordered]@{UpgradeCode=$upgrade; VersionMax=$Version; Attributes=512; ActionProperty='OLDPRODUCTS'})

    $execute = [ordered]@{
        FindRelatedProducts=25; CostInitialize=800; FileCost=900; CostFinalize=1000
        InstallValidate=1400; InstallInitialize=1500; RemoveExistingProducts=1550; ProcessComponents=1600
        UnpublishFeatures=1800; RemoveRegistryValues=2600; RemoveShortcuts=3200; RemoveFiles=3500
        RemoveFolders=3600; CreateFolders=3700; InstallFiles=4000; CreateShortcuts=4500
        WriteRegistryValues=5000; RegisterUser=6000; RegisterProduct=6100; PublishFeatures=6300
        PublishProduct=6400; InstallFinalize=6600
    }
    $ui = [ordered]@{FindRelatedProducts=25; CostInitialize=800; FileCost=900; CostFinalize=1000; ExecuteAction=1300}
    $admin = [ordered]@{CostInitialize=800; FileCost=900; CostFinalize=1000; InstallValidate=1400; InstallInitialize=1500; InstallAdminPackage=3900; InstallFiles=4000; InstallFinalize=6600}
    foreach ($set in @(@('InstallExecuteSequence',$execute),@('InstallUISequence',$ui),@('AdminExecuteSequence',$admin))) {
        foreach ($action in $set[1].Keys) { Add-Row $set[0] ([ordered]@{Action=$action; Sequence=$set[1][$action]}) }
    }

    $sql | Set-Content -LiteralPath 'tables.sql' -Encoding Unicode
    $builder = Join-Path $work.FullName 'installer-db.exe'
    & gcc -O2 -municode -DUNICODE -Wall -Wextra -Werror (Join-Path $PSScriptRoot 'installer-db.c') -o $builder -lmsi
    if ($LASTEXITCODE -ne 0) { throw 'The Windows Installer database tool could not build.' }
    $id = [guid]::NewGuid().ToString('B').ToUpperInvariant()
    & $builder $package (Join-Path $work.FullName 'tables.sql') (Join-Path $work.FullName 'producer.cab') $id
    if ($LASTEXITCODE -ne 0) { throw 'The Windows Installer database could not build.' }
} finally {
    Pop-Location
}
Copy-Item -LiteralPath $package -Destination $outputFile -Force
Get-Item -LiteralPath $outputFile | Select-Object FullName,Length
