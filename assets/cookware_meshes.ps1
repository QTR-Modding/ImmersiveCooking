param(
    [Parameter(Mandatory)][string]$NiflySharp,
    [Parameter(Mandatory)][string]$SourceDirectory,
    [Parameter(Mandatory)][string]$OutputDirectory
)

$ErrorActionPreference = 'Stop'
Add-Type -Path $NiflySharp
[void][IO.Directory]::CreateDirectory($OutputDirectory)

function Read-Mesh($Source) {
    $mesh = [NiflySharp.NifFile]::new()
    if ($mesh.Load($Source, $null) -ne 0) {
        throw "Could not read mesh from $Source."
    }
    $mesh
}

function Save-Mesh($Mesh, $Target, $Options = $null) {
    if ($Mesh.Save($Target, $Options) -ne 0) {
        throw "Could not write mesh to $Target."
    }
}

function Reload-Mesh($Mesh, $Options = $null) {
    $stream = [IO.MemoryStream]::new()
    try {
        Save-Mesh $Mesh $stream $Options
        $stream.Position = 0
        Read-Mesh $stream
    } finally {
        $stream.Dispose()
    }
}

function Add-Heat($Food, $Heat) {
    $start = $Food.Blocks.Count
    for ($index = 2; $index -lt $Heat.Blocks.Count; $index++) {
        $block = $Heat.GetBlock($index)
        foreach ($reference in @($block.References) + @($block.Pointers)) {
            if ($null -ne $reference -and $reference.Index -ge 0) {
                $reference.Index += $start - 2
            }
        }
        [void]$Food.AddBlock($block)
    }
    $Food.GetRootNode().Children.AddBlockRef($start)
}

$invisible = Read-Mesh (Join-Path $SourceDirectory 'lavashimmer01.nif')
$invisible.GetRootNode().Children.Clear()
Save-Mesh $invisible (Join-Path $OutputDirectory 'InvisibleCookwareFX.nif')

$castIronSimmer = Join-Path $SourceDirectory 'CastIronPotSimmer.nif'
$castIronCold = Join-Path $OutputDirectory 'CastIronPotColdFood.nif'
$cold = Read-Mesh $castIronSimmer
$foodSurface = $cold.Blocks | Where-Object Name -eq 'PotOpen01:18'
$root = $cold.GetRootNode()
$parent = $cold.GetParentNode($foodSurface)
while ($parent -ne $root) {
    $above = $cold.GetParentNode($parent)
    $above.Children.Clear()
    $above.Children.AddBlockRef($cold.Blocks.IndexOf($parent))
    $parent = $above
}
$cold = Reload-Mesh $cold
$steam = @($cold.Blocks | Where-Object {
    $_ -is [NiflySharp.Blocks.NiParticleSystem] -or $_.Name.String -in @('PCloud01-Emitter', 'jet04')
})
foreach ($block in $steam) {
    if (!$cold.RemoveBlock($cold.Blocks.IndexOf($block))) {
        throw 'Could not remove steam from the cold food mesh.'
    }
}
Save-Mesh $cold $castIronCold

$castIronHeat = Join-Path $OutputDirectory 'CastIronPotHeat.nif'
$heat = Read-Mesh (Join-Path $SourceDirectory 'campfire01burning.nif')
$billboard = $heat.GetBlock(3)
$billboard.Scale = 0.13
$billboard.Translation = [System.Numerics.Vector3]::new(0, 0, 16)
$heat.GetRootNode().Children.Clear()
$heat.GetRootNode().Children.AddBlockRef(3)
$options = [NiflySharp.NifFileSaveOptions]::new()
$options.RemoveUnreferencedBlocks = $true
$heat = Reload-Mesh $heat $options
for ($index = $heat.Blocks.Count - 1; $index -ge 9; $index--) {
    [void]$heat.RemoveBlock($index)
}
Save-Mesh $heat $castIronHeat

$hot = Read-Mesh $castIronSimmer
Add-Heat $hot (Read-Mesh $castIronHeat)
Save-Mesh $hot (Join-Path $OutputDirectory 'CastIronPotHotFood.nif')

$castIronChain = (Read-Mesh $castIronCold).Blocks | Where-Object Name -eq 'PotOpenChain01'
foreach ($name in 'MediumCastIronPot', 'Kettle', 'DwemerPot', 'DwemerPan') {
    $hot = Read-Mesh (Join-Path $SourceDirectory "${name}Simmer.nif")
    $chain = $hot.Blocks | Where-Object Name -eq 'PotOpenChain01'
    $ratio = $chain.Scale / $castIronChain.Scale
    $heat = Read-Mesh $castIronHeat
    $billboard = $heat.GetBlock(2)
    $billboard.Scale = [single](0.13 * $ratio)
    $position = $billboard.Translation
    $position.X = $chain.Translation.X - $castIronChain.Translation.X * $ratio
    $position.Y = $chain.Translation.Y - $castIronChain.Translation.Y * $ratio
    $position.Z = $chain.Translation.Z + (16 - $castIronChain.Translation.Z) * $ratio
    $billboard.Translation = $position
    Save-Mesh $heat (Join-Path $OutputDirectory "${name}Heat.nif")

    Add-Heat $hot $heat
    Save-Mesh $hot (Join-Path $OutputDirectory "${name}HotFood.nif")

    $cold = Read-Mesh $castIronCold
    $coldChain = $cold.Blocks | Where-Object Name -eq 'PotOpenChain01'
    $coldChain.Translation = $chain.Translation
    $coldChain.Scale = $chain.Scale
    Save-Mesh $cold (Join-Path $OutputDirectory "${name}ColdFood.nif")
}
