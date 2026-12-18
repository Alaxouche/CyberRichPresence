param(
    [string[]]$Games = @("2.31", "2.50", "2.51"),
    [string]$CMake = "cmake",
    [string]$VsInstance = "",
    [string]$OutDir = "$PSScriptRoot\dist"
)
$ErrorActionPreference = "Stop"
$root = $PSScriptRoot
$version = (Select-String -Path "$root\CMakeLists.txt" -Pattern 'project\(CyberRichPresence VERSION ([0-9.]+)').Matches[0].Groups[1].Value
New-Item -ItemType Directory -Force $OutDir | Out-Null

foreach ($game in $Games) {
    $build = "$root\build\$game"
    $configure = @("-S", $root, "-B", $build, "-G", "Visual Studio 17 2022", "-A", "x64", "-DCRP_GAME=$game")
    if ($VsInstance) { $configure += "-DCMAKE_GENERATOR_INSTANCE=$VsInstance" }
    & $CMake @configure | Out-Null
    if ($LASTEXITCODE) { throw "configure $game failed" }
    & $CMake --build $build --config Release --target CyberRichPresence
    if ($LASTEXITCODE) { throw "build $game failed" }

    $stage = "$build\stage"
    if (Test-Path $stage) { Remove-Item -Recurse -Force $stage }
    $plugin = "$stage\red4ext\plugins\CyberRichPresence"
    $scripts = "$stage\r6\scripts\CyberRichPresence"
    New-Item -ItemType Directory -Force $plugin, $scripts | Out-Null
    Copy-Item "$build\Release\CyberRichPresence.dll" $plugin
    Copy-Item "$root\package\red4ext\plugins\CyberRichPresence\CyberRichPresence.ini" $plugin
    Copy-Item "$root\scripts\CyberRichPresence\*.reds" $scripts

    $zip = "$OutDir\CyberRichPresence-$version-game$game.zip"
    if (Test-Path $zip) { Remove-Item -Force $zip }
    Compress-Archive -Path "$stage\*" -DestinationPath $zip
    Write-Host "packaged $zip"
}
