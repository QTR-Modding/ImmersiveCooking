param(
    [Parameter(Mandatory)][string]$NiflySharp,
    [Parameter(Mandatory)][string]$SourceDirectory,
    [Parameter(Mandatory)][string]$OutputDirectory
)

$ErrorActionPreference = 'Stop'
Add-Type -Path $NiflySharp
$cookwareDirectory = Join-Path $OutputDirectory 'ImmersiveCooking'
[void][IO.Directory]::CreateDirectory($cookwareDirectory)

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

function Fit-Cookware($Scale, $Y, $Z) {
    $pot = Read-Mesh (Join-Path $SourceDirectory 'smallcookingpot.nif')
    foreach ($entry in @(@(0, 3), @(3, 7), @(7, 8, 43, 55), @(55, 67))) {
        $children = $pot.GetBlock($entry[0]).Children
        $children.Clear()
        foreach ($child in $entry[1..($entry.Count - 1)]) {
            $children.AddBlockRef($child)
        }
    }

    $joint = $pot.GetBlock(3)
    $joint.Controller.Index = -1
    $position = $joint.Translation
    $joint.Translation = [System.Numerics.Vector3]::new(
        ([double]$position.X - 4.75) * $Scale,
        ([double]$position.Y - 46.2) * $Scale + $Y,
        ([double]$position.Z - 53.75) * $Scale + $Z
    )
    $joint.Scale *= $Scale
    $surface = $pot.GetBlock(55)
    $surface.Controller.Index = -1
    $surface.CollisionObject.Index = -1

    [void]$pot.RemoveUnreferencedBlocks()
    $pot.PrettySortBlocks()
    for ($index = $pot.Blocks.Count - 1; $index -ge 50; $index--) {
        if (!$pot.RemoveBlock($index)) {
            throw "Could not remove unused cookware block $index."
        }
    }
    $pot.Header.ExportInfo1.Content = 'Created with pyNifly'
    $pot.Header.ExportInfo2.Content = ''
    $pot.GetBlock(40).Bounds = [NiflySharp.Structs.BoundingSphere]::new(
        [System.Numerics.Vector3]::new(33.407887, -22.696299, -30.702164), 23.89546
    )
    $pot.GetBlock(47).Bounds = [NiflySharp.Structs.BoundingSphere]::new(
        [System.Numerics.Vector3]::new(0.15987158, -0.25516748, -40.25264), 13.671961
    )
    $pot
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
Save-Mesh $invisible (Join-Path $cookwareDirectory 'InvisibleCookwareFX.nif')

$castIronSimmer = Fit-Cookware 0.66 0 9.7
$castIronCold = Join-Path $cookwareDirectory 'CastIronPotColdFood.nif'
$cold = Reload-Mesh $castIronSimmer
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

$castIronHeat = Join-Path $cookwareDirectory 'CastIronPotHeat.nif'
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

Add-Heat $castIronSimmer (Read-Mesh $castIronHeat)
Save-Mesh $castIronSimmer (Join-Path $cookwareDirectory 'CastIronPotHotFood.nif')

$castIronChain = (Read-Mesh $castIronCold).Blocks | Where-Object Name -eq 'PotOpenChain01'
$fits = @(
    @('MediumCastIronPot', 1.04, 0, 12.4),
    @('Kettle', 1.39, 0, 37.8),
    @('DwemerPot', 0.52, 0, 39.6),
    @('DwemerPan', 1.27, -13.75, 10.6)
)
foreach ($fit in $fits) {
    $name, $scale, $y, $z = $fit
    $hot = Fit-Cookware $scale $y $z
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
    Save-Mesh $heat (Join-Path $cookwareDirectory "${name}Heat.nif")

    Add-Heat $hot $heat
    Save-Mesh $hot (Join-Path $cookwareDirectory "${name}HotFood.nif")

    $cold = Read-Mesh $castIronCold
    $coldChain = $cold.Blocks | Where-Object Name -eq 'PotOpenChain01'
    $coldChain.Translation = $chain.Translation
    $coldChain.Scale = $chain.Scale
    Save-Mesh $cold (Join-Path $cookwareDirectory "${name}ColdFood.nif")
}

$carrierDirectory = Join-Path $OutputDirectory 'AnimObjects/ImmersiveCooking'
[void][IO.Directory]::CreateDirectory($carrierDirectory)
$carrier = [NiflySharp.NifFile]::new([NiflySharp.NiVersion]::GetSSE(), $false)
$carrier.Header.Creator = [NiflySharp.NiString]::new('', $true)
$carrier.Header.ExportInfo1 = [NiflySharp.NiString]::new('Created with pyNifly', $true)
$carrier.Header.ExportInfo2 = [NiflySharp.NiString]::new('', $true)

$carrierRoot = [NiflySharp.Blocks.BSFadeNode]::new()
$carrierRoot.Name = [NiflySharp.NiStringRef]::new('ICIngredientDropCarrier')
$carrierRoot.Flags_ui = 14
$carrierRoot.ExtraDataList = [NiflySharp.NiBlockRefArray[NiflySharp.Blocks.NiExtraData]]::new()
[void]$carrier.AddBlock($carrierRoot)

$attachPoint = [NiflySharp.Blocks.NiStringExtraData]::new()
$attachPoint.Name = [NiflySharp.NiStringRef]::new('Prn')
$attachPoint.StringData = [NiflySharp.NiStringRef]::new('AnimObjectA')
$carrierRoot.ExtraDataList.AddBlockRef($carrier.AddBlock($attachPoint))

$node = [NiflySharp.Blocks.NiNode]::new()
$node.Flags_ui = 14
$node.Name = [NiflySharp.NiStringRef]::new('ICIngredientAttach')
$carrierRoot.Children.AddBlockRef($carrier.AddBlock($node))
Save-Mesh $carrier (Join-Path $carrierDirectory 'IngredientDropCarrier.nif')
