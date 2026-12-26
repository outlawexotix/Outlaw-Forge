param(
    [Parameter(Mandatory = $true)]
    [ValidateSet('Release', 'Installer', 'Offline', 'All')]
    [string]$Mode,

    [string]$InstallerPath,
    [string]$PreviousInstallerPath
)

$ErrorActionPreference = 'Stop'
$productName = 'Outlaw Forge Native'
$executableName = 'outlaw-forge-native.exe'
$releaseApi = 'https://api.github.com/repos/outlawexotix/Outlaw-Forge/releases?per_page=30'
$releaseBase = 'https://github.com/outlawexotix/Outlaw-Forge/releases/download/'
$maxInstallerBytes = 256MB

function Assert-True([bool]$Condition, [string]$Message) {
    if (-not $Condition) { throw $Message }
}

function Get-HighestStableNativeRelease($Releases) {
    $candidates = foreach ($release in $Releases) {
        if ($release.draft -or $release.prerelease) { continue }
        if ($release.tag_name -cnotmatch '^native-v(\d+\.\d+\.\d+)$') { continue }
        [pscustomobject]@{ Release = $release; Version = [version]$Matches[1] }
    }
    return $candidates | Sort-Object Version -Descending | Select-Object -First 1
}

function Test-PublishedInstaller {
    $releases = Invoke-RestMethod -Uri $releaseApi -Headers @{
        'User-Agent' = 'Outlaw-Forge-Native-Distribution-Test'
        'Accept' = 'application/vnd.github+json'
    } -TimeoutSec 30
    $candidate = Get-HighestStableNativeRelease $releases
    Assert-True ($null -ne $candidate) 'No public stable native release was returned by GitHub.'

    $tag = $candidate.Release.tag_name
    $candidateVersion = $candidate.Version.ToString()
    $expectedName = "OutlawForgeNative-$candidateVersion-win-x64-Setup.exe"
    $asset = @($candidate.Release.assets | Where-Object { $_.name -ceq $expectedName }) | Select-Object -First 1
    Assert-True ($null -ne $asset) "Release $tag has no installer named $expectedName."
    Assert-True ($asset.digest -cmatch '^sha256:[0-9a-fA-F]{64}$') "Release $tag does not publish a valid SHA-256 digest for its installer."
    Assert-True ($asset.size -gt 0 -and $asset.size -le $maxInstallerBytes) "Release $tag has an invalid installer size."

    $expectedUrl = "$releaseBase$tag/$expectedName"
    Assert-True ($asset.browser_download_url -ceq $expectedUrl) "Release $tag points to an unexpected installer URL."
    $tempPath = Join-Path ([IO.Path]::GetTempPath()) ("OutlawForge-release-" + [guid]::NewGuid().ToString('N') + '.exe')
    try {
        Invoke-WebRequest -Uri $expectedUrl -OutFile $tempPath -Headers @{
            'User-Agent' = 'Outlaw-Forge-Native-Distribution-Test'
        } -TimeoutSec 120
        $file = Get-Item -LiteralPath $tempPath
        Assert-True ($file.Length -eq $asset.size) "Downloaded installer size does not match GitHub metadata for $tag."
        $actualDigest = (Get-FileHash -LiteralPath $tempPath -Algorithm SHA256).Hash.ToLowerInvariant()
        $expectedDigest = $asset.digest.Substring(7).ToLowerInvariant()
        Assert-True ($actualDigest -ceq $expectedDigest) "Downloaded installer checksum does not match GitHub metadata for $tag."
        Write-Output "PASS release selection: $tag is the highest stable native version in GitHub's latest 30 releases."
        Write-Output "PASS installer metadata and SHA-256: $expectedName ($($file.Length) bytes)."
    }
    finally {
        Remove-Item -LiteralPath $tempPath -Force -ErrorAction SilentlyContinue
    }
}

function Invoke-Installer([string]$Path, [string]$Destination) {
    $arguments = @('/VERYSILENT', '/SUPPRESSMSGBOXES', '/NORESTART', ('/DIR="{0}"' -f $Destination))
    $process = Start-Process -FilePath $Path -ArgumentList $arguments -WindowStyle Hidden -Wait -PassThru
    if ($process.ExitCode -ne 0) { throw "Installer exited with code $($process.ExitCode)." }
}

function Test-InstallerLifecycle {
    Assert-True ([Environment]::OSVersion.Platform -eq [PlatformID]::Win32NT) 'Installer lifecycle tests require Windows.'
    Assert-True (-not [string]::IsNullOrWhiteSpace($InstallerPath)) 'Pass -InstallerPath pointing to the built Inno Setup installer.'
    $resolvedInstaller = (Resolve-Path -LiteralPath $InstallerPath).Path
    Assert-True ((Get-Item -LiteralPath $resolvedInstaller).Length -le $maxInstallerBytes) 'Installer exceeds the updater maximum size.'
    $firstInstaller = $resolvedInstaller
    if ($PreviousInstallerPath) {
        $firstInstaller = (Resolve-Path -LiteralPath $PreviousInstallerPath).Path
        Assert-True ($firstInstaller -ne $resolvedInstaller) 'Choose a different installer for the previous version.'
    }

    # /DIR redirects files only. The production AppId and shortcut are per user.
    $registration = 'HKCU:\Software\Microsoft\Windows\CurrentVersion\Uninstall\OutlawForgeNative_is1'
    $shortcut = Join-Path ([Environment]::GetFolderPath('Programs')) "$productName.lnk"
    Assert-True (-not ((Test-Path -LiteralPath $registration) -or (Test-Path -LiteralPath $shortcut))) `
        'Outlaw Forge Native is already registered. Run the installer lifecycle test in a clean Windows profile.'
    $root = Join-Path ([IO.Path]::GetTempPath()) ("OutlawForge install test " + [guid]::NewGuid().ToString('N'))
    $installDir = Join-Path $root 'install'
    New-Item -ItemType Directory -Path $installDir -Force | Out-Null
    try {
        Invoke-Installer $firstInstaller $installDir
        $installedExe = Join-Path $installDir $executableName
        $uninstaller = Join-Path $installDir 'unins000.exe'
        Assert-True (Test-Path -LiteralPath $installedExe -PathType Leaf) 'First install did not place the native executable in the requested directory.'
        Assert-True (Test-Path -LiteralPath $uninstaller -PathType Leaf) 'First install did not register an uninstall executable.'
        Write-Output 'PASS installer first install: executable and uninstaller are present.'
        $firstVersion = (Get-ItemProperty -LiteralPath $registration).DisplayVersion
        $firstHash = (Get-FileHash -LiteralPath $installedExe -Algorithm SHA256).Hash

        Invoke-Installer $resolvedInstaller $installDir
        Assert-True (Test-Path -LiteralPath $installedExe -PathType Leaf) 'Reinstall/upgrade removed the native executable.'
        Assert-True (Test-Path -LiteralPath $uninstaller -PathType Leaf) 'Reinstall/upgrade removed the uninstaller.'
        $installedVersion = (Get-ItemProperty -LiteralPath $registration).DisplayVersion
        if ($PreviousInstallerPath) {
            Assert-True ([version]$installedVersion -gt [version]$firstVersion) 'Windows did not register a newer app version.'
            Assert-True ((Get-FileHash -LiteralPath $installedExe -Algorithm SHA256).Hash -ne $firstHash) 'Upgrade left the old executable in place.'
            Assert-True ((Split-Path -Leaf $resolvedInstaller) -ceq "OutlawForgeNative-$installedVersion-win-x64-Setup.exe") 'Registered version differs from the installer filename.'
            Write-Output "PASS in-place upgrade from $firstVersion to $installedVersion with a new executable."
        } else {
            Write-Output 'PASS installer in-place reinstall: application remains installed.'
        }

        $uninstallProcess = Start-Process -FilePath $uninstaller -ArgumentList @('/VERYSILENT', '/SUPPRESSMSGBOXES', '/NORESTART') -WindowStyle Hidden -Wait -PassThru
        if ($uninstallProcess.ExitCode -ne 0) { throw "Uninstaller exited with code $($uninstallProcess.ExitCode)." }
        Assert-True (-not (Test-Path -LiteralPath $installedExe)) 'Uninstall left the application executable behind.'
        Write-Output 'PASS installer uninstall: application executable was removed.'
    }
    finally {
        if (Test-Path -LiteralPath $root) {
            $resolvedRoot = [IO.Path]::GetFullPath($root)
            $tempRoot = [IO.Path]::GetFullPath([IO.Path]::GetTempPath())
            Assert-True ($resolvedRoot.StartsWith($tempRoot, [StringComparison]::OrdinalIgnoreCase)) 'Refusing to remove a test directory outside the system temporary folder.'
            Remove-Item -LiteralPath $resolvedRoot -Recurse -Force -ErrorAction SilentlyContinue
        }
    }
}

if ($Mode -in @('Offline', 'All')) {
    $candidate = Get-HighestStableNativeRelease @(
        @{ tag_name = 'native-v0.9.0' },
        @{ tag_name = 'NATIVE-v99.0.0' },
        @{ tag_name = 'native-v1.0.0'; prerelease = $true },
        @{ tag_name = 'native-v0.10.0' }
    )
    Assert-True ($candidate.Release.tag_name -ceq 'native-v0.10.0') 'Stable release selection disagrees with the native updater.'
    Write-Output 'PASS offline native version selection.'
}
if ($Mode -in @('Release', 'All')) { Test-PublishedInstaller }
if ($Mode -in @('Installer', 'All')) { Test-InstallerLifecycle }
