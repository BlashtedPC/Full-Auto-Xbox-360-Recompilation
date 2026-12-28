# Shared Windows standalone metadata selection. This function performs no I/O.
function Select-FullAutoStandaloneRelease {
    param([object[]]$Releases, [version]$CurrentVersion, [switch]$AllowBeta, [switch]$CurrentIsBeta)
    $repo = 'BlashtedPC/Full-Auto-Xbox-360-Recompilation'
    if ($null -eq $Releases -or $Releases.Count -gt 20) { return $null }
    $best = $null
    foreach ($release in $Releases) {
        if ($null -eq $release -or $release.draft -isnot [bool] -or $release.draft -or
            $release.prerelease -isnot [bool] -or $release.tag_name -isnot [string]) { continue }
        $remoteTag = [string]$release.tag_name
        if ($remoteTag -cnotmatch '^v(?<version>(?:0|[1-9][0-9]{0,5})\.(?:0|[1-9][0-9]{0,5})\.(?:0|[1-9][0-9]{0,5}))(?<beta>-beta)?$') { continue }
        $normalized = [string]$Matches.version
        $betaTag = [bool]$Matches.beta
        $beta = $betaTag -or [bool]$release.prerelease
        if ($beta -and !$AllowBeta) { continue }
        $numeric = [version]$normalized
        if ($numeric -lt $CurrentVersion -or ($numeric -eq $CurrentVersion -and (!$CurrentIsBeta -or $beta))) { continue }
        $releaseNumber = 'v' + $normalized
        $localTag = if ($beta) { "$releaseNumber-beta" } else { "$releaseNumber-stable" }
        $name = "FullAuto-$releaseNumber-Windows-x64.zip"
        $entries = @($release.assets | Where-Object { $null -ne $_ -and $_.name -ceq $name })
        if ($entries.Count -eq 0) {
            # Old standalone releases had a second naming convention. Keep
            # existing packages readable without choosing a second ZIP when
            # the current name exists but is malformed or ambiguous.
            $name = "FullAuto-$releaseNumber-ToolsOnly-Windows-x64.zip"
            $entries = @($release.assets | Where-Object { $null -ne $_ -and $_.name -ceq $name })
        }
        if ($entries.Count -ne 1) { continue }
        $asset = $entries[0]
        $url = "https://github.com/$repo/releases/download/$remoteTag/$name"
        if ($asset.state -cne 'uploaded' -or $asset.browser_download_url -cne $url -or
            ($asset.size -isnot [int] -and $asset.size -isnot [long]) -or
            $asset.size -le 0 -or $asset.size -gt 134217728 -or
            $asset.digest -isnot [string] -or $asset.digest -cnotmatch '^sha256:[0-9a-fA-F]{64}$') { continue }
        if ($null -eq $best -or $numeric -gt $best.Version -or
            ($numeric -eq $best.Version -and $best.Beta -and !$beta)) {
            $best = [pscustomobject]@{ Version=$numeric; RemoteTag=$remoteTag; LocalTag=$localTag; Beta=$beta; Asset=$asset; Url=$url }
        }
    }
    return $best
}
