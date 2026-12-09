# SortItemFilters.ps1
#
# Sorts the .item files in the DDOBuilder project into Solution Explorer
# folders (filters) under "DataFiles\Items" based on each item's type:
#   - accessories by equipment slot (Belts, Boots, Rings, Cosmetic Helms...)
#   - armor by armor type ("Armor\Light", "Armor\Docent"...)
#   - weapons by weapon type ("Weapons\Longsword"...)
#   - off hand items by type ("Off Hand\Orb", "Off Hand\Tower Shield"...)
#   - items that equip to more than one slot type: "_Multislot Items"
#     (main hand + off hand counts as one type: a one handed weapon)
#   - items with no equipment slot: "_No Slot Items"
#
# Only DDOBuilder.vcxproj.filters is changed, no files are moved on disk.
# Items must already be in the project (added in Visual Studio). Running it
# again re-sorts every item and keeps the existing folder identifiers.
#
# Usage (from PowerShell):
#   .\Tools\SortItemFilters.ps1           report where each item would go
#   .\Tools\SortItemFilters.ps1 -Apply    update the project filters file
#
# Close the solution in Visual Studio first (or reload it afterwards).
param([switch]$Apply)

$repo = Split-Path $PSScriptRoot -Parent
$itemsDir = Join-Path $repo "Output\DataFiles\Items"
$filt = Join-Path $repo "DDOBuilder\DDOBuilder.vcxproj.filters"
$root = "DataFiles\Items"

$slotFolder = @{
    Belt = "Belts"; Boots = "Boots"; Bracers = "Bracers"; Cloak = "Cloaks"; Gloves = "Gloves"; Goggles = "Goggles"
    Helmet = "Helmets"; Necklace = "Necklaces"; Ring = "Rings"; Trinket = "Trinkets"; Quiver = "Quivers"
    CosmeticArmor = "Cosmetic Armor"; CosmeticCloak = "Cosmetic Cloaks"; CosmeticHelm = "Cosmetic Helms"; CosmeticWeapon1 = "Cosmetic Weapons"
}
$offHand = @("Buckler", "Small Shield", "Large Shield", "Tower Shield", "Cosmetic Shield", "Orb", "Rune Arm", "Collar")
$weaponAlias = @{ "RuneArm" = "Rune Arm" }     # misspellings found in some item files

function Get-ItemFolder($path)
{
    if (-not (Test-Path -LiteralPath $path)) { return $null }
    $t = [IO.File]::ReadAllText($path)
    $slotXml = [regex]::Match($t, '<EquipmentSlot>(.*?)</EquipmentSlot>', 'Singleline').Groups[1].Value
    $slots = @([regex]::Matches($slotXml, '<(\w+)\s*/>') | ForEach-Object { $_.Groups[1].Value })
    $weaponSlots = @($slots | Where-Object { $_ -eq "Weapon1" -or $_ -eq "Weapon2" })
    if ($slots.Count -eq 0) { return "_No Slot Items" }
    if ($slots.Count -gt 1 -and $weaponSlots.Count -ne $slots.Count) { return "_Multislot Items" }
    if ($weaponSlots.Count -gt 0)
    {
        $w = [regex]::Match($t, '<Weapon>([^<]+)</Weapon>').Groups[1].Value.Trim()
        if ($weaponAlias.ContainsKey($w)) { $w = $weaponAlias[$w] }
        if ($w -eq "") { return $null }
        if ($offHand -contains $w) { return "Off Hand\$w" }
        return "Weapons\$w"
    }
    if ($slots[0] -eq "Armor")
    {
        $a = [regex]::Match($t, '<Armor>([^<]+)</Armor>').Groups[1].Value.Trim()
        if ($a -eq "") { return $null }
        return "Armor\$a"
    }
    if ($slotFolder.ContainsKey($slots[0])) { return $slotFolder[$slots[0]] }
    return $null
}

# project paths are XML and MSBuild escaped (e.g. ' is %27)
function ConvertFrom-ProjectPath($x)
{
    [regex]::Replace([System.Net.WebUtility]::HtmlDecode($x), "%([0-9A-Fa-f]{2})", { param($m) [string][char][Convert]::ToInt32($m.Groups[1].Value, 16) })
}

$f = [IO.File]::ReadAllText($filt)

# keep the identifiers of item folders that already exist
$existingIds = @{}
foreach ($m in [regex]::Matches($f, '    <Filter Include="DataFiles\\Items\\([^"]+)">\r?\n      <UniqueIdentifier>([^<]+)</UniqueIdentifier>'))
{
    $existingIds[$m.Groups[1].Value] = $m.Groups[2].Value
}

$script:counts = @{}
$script:unclassified = @()
$itemRx = '(    <None Include="\.\.\\Output\\DataFiles\\Items\\([^"]+)">\r?\n      <Filter>)DataFiles\\Items[^<]*(</Filter>)'
$f = [regex]::Replace($f, $itemRx, {
    param($m)
    $name = ConvertFrom-ProjectPath $m.Groups[2].Value
    $folder = Get-ItemFolder (Join-Path $itemsDir $name)
    if ($folder -eq $null) { $script:unclassified += $name; return $m.Value }
    $script:counts[$folder]++
    return $m.Groups[1].Value + "$root\$folder" + $m.Groups[3].Value
})

"Folders: $($counts.Count)  Items placed: $(($counts.Values | Measure-Object -Sum).Sum)  Not placed: $($unclassified.Count)"
$counts.GetEnumerator() | Sort-Object Name | ForEach-Object { "{0,5}  {1}" -f $_.Value, $_.Key }
$unclassified | ForEach-Object { "  NOT PLACED (missing file, or unknown slot/type): $_" }

if ($Apply)
{
    # replace the item folder definitions with one for each folder in use
    $f = [regex]::Replace($f, '    <Filter Include="DataFiles\\Items\\[^"]+">\r?\n      <UniqueIdentifier>[^<]+</UniqueIdentifier>\r?\n    </Filter>\r?\n', '')
    $folders = @($counts.Keys) + @($counts.Keys | Where-Object { $_.Contains("\") } | ForEach-Object { $_.Substring(0, $_.IndexOf("\")) }) | Sort-Object -Unique
    $defs = ($folders | ForEach-Object {
        $id = if ($existingIds.ContainsKey($_)) { $existingIds[$_] } else { "{$([guid]::NewGuid())}" }
        "    <Filter Include=`"$root\$_`">`r`n      <UniqueIdentifier>$id</UniqueIdentifier>`r`n    </Filter>`r`n"
    }) -join ""
    $m = [regex]::Match($f, '    <Filter Include="DataFiles\\Items">\r?\n      <UniqueIdentifier>[^<]+</UniqueIdentifier>\r?\n    </Filter>\r?\n')
    $f = $f.Insert($m.Index + $m.Length, $defs)
    [IO.File]::WriteAllText($filt, $f, (New-Object System.Text.UTF8Encoding $true))
    "Updated $filt"
}
