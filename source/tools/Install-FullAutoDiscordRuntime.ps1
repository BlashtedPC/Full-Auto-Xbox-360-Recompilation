# Install only the optional game-integrated, exact Discord runtime pair.
function Install-FullAutoDiscordRuntime {
    [CmdletBinding()]
    param(
        [Parameter(Mandatory)][string]$RuntimeRoot,
        [Parameter(Mandatory)][string]$DestinationBin
    )
    $pins = [ordered]@{
        'discord_partner_sdk.dll' = @{ Sha='96844824070E933C4C5DA5A61EDA2C9E647877A2EF6EEA95F2ACAC06236730F2'; Size=10021304; Target='discord_partner_sdk.dll' }
        'full_auto_discord_bridge.dll' = @{ Sha='321FBD2D088F26A7EA7EC01AA6971BFBEEB0A7601111B5DD5C62C17355F0A095'; Size=499712; Target='full_auto_discord_bridge.dll' }
        'License-Notices.txt' = @{ Sha='E8AFA66340C225431E69768543CC34A7240F3494A9D759189FE118620EA8EEBF'; Size=18373; Target='Discord-Social-SDK-License-Notices.txt' }
    }
    # V2 is an optional separately qualified bridge, never an arbitrary runtime.
    $v2Name='full_auto_discord_activity_bridge_v2.dll'
    $v2Pin=@{ Sha='C28EF0E65B2A3508103B2FDE4F34A57D6F2345880F0735700F952CD6F400B956'; Size=500736; Target=$v2Name }
    if(Test-Path -LiteralPath (Join-Path $RuntimeRoot $v2Name)){$pins[$v2Name]=$v2Pin}
    elseif(Test-Path -LiteralPath (Join-Path $DestinationBin $v2Name)){throw 'Untracked Discord V2 runtime in the install directory. Use a clean install location.'}
    $bin=Get-Item -LiteralPath $DestinationBin -ErrorAction Stop
    if(!$bin.PSIsContainer -or ($bin.Attributes -band [IO.FileAttributes]::ReparsePoint)){throw 'Discord runtime destination must be a regular local install directory.'}
    if(!(Test-Path -LiteralPath $RuntimeRoot)){
        foreach($entry in $pins.Values){
            if(Test-Path -LiteralPath (Join-Path $bin.FullName $entry.Target)){throw 'Untracked Discord runtime in the install directory. Use a clean install location.'}
        }
        return $false
    }
    $src=Get-Item -LiteralPath $RuntimeRoot -ErrorAction Stop
    if(!$src.PSIsContainer -or ($src.Attributes -band [IO.FileAttributes]::ReparsePoint)){throw 'Discord runtime source must be a regular package directory.'}
    function Assert-PinnedRuntimeFile([string]$Path,$Pin){
        $item=Get-Item -LiteralPath $Path -ErrorAction Stop
        if($item.PSIsContainer -or ($item.Attributes -band [IO.FileAttributes]::ReparsePoint) -or $item.Length -ne $Pin.Size -or (Get-FileHash -LiteralPath $item.FullName -Algorithm SHA256 -ErrorAction Stop).Hash -cne $Pin.Sha){throw "Discord runtime package/install contains an unexpected file: $Path"}
    }
    # Validate every source and any existing destination before making a copy.
    foreach($name in $pins.Keys){
        Assert-PinnedRuntimeFile (Join-Path $src.FullName $name) $pins[$name]
        $target=Join-Path $bin.FullName $pins[$name].Target
        if(Test-Path -LiteralPath $target){Assert-PinnedRuntimeFile $target $pins[$name]}
    }
    foreach($name in $pins.Keys){
        $target=Join-Path $bin.FullName $pins[$name].Target
        if(!(Test-Path -LiteralPath $target)){[IO.File]::Copy((Join-Path $src.FullName $name),$target,$false)}
        Assert-PinnedRuntimeFile $target $pins[$name]
    }
    return $true
}
