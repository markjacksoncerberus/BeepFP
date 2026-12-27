param(
    [string]$KenshiDir = "",
    [switch]$Uninstall
)

$ErrorActionPreference = "Stop"
$ScriptDir = Split-Path -Parent $MyInvocation.MyCommand.Path

function Get-SteamLibraryPaths {
    $libs = New-Object System.Collections.Generic.List[string]
    $steamRoots = New-Object System.Collections.Generic.List[string]

    foreach ($regPath in @("HKCU:\Software\Valve\Steam", "HKLM:\SOFTWARE\WOW6432Node\Valve\Steam", "HKLM:\SOFTWARE\Valve\Steam")) {
        try {
            $item = Get-ItemProperty -Path $regPath -ErrorAction SilentlyContinue
            if ($item.SteamPath)   { $steamRoots.Add(($item.SteamPath -replace '/', '\')) }
            if ($item.InstallPath) { $steamRoots.Add(($item.InstallPath -replace '/', '\')) }
        } catch {}
    }
    foreach ($fallback in @("C:\Program Files (x86)\Steam", "C:\Program Files\Steam")) {
        if (Test-Path $fallback) { $steamRoots.Add($fallback) }
    }

    foreach ($root in ($steamRoots | Select-Object -Unique)) {
        if (-not $root) { continue }
        $libs.Add($root)
        $vdf = Join-Path $root "steamapps\libraryfolders.vdf"
        if (Test-Path $vdf) {
            try {
                $content = Get-Content -Raw -Path $vdf
                $matches = [regex]::Matches($content, '"path"\s+"([^"]+)"')
                foreach ($m in $matches) {
                    $p = $m.Groups[1].Value -replace '\\\\', '\'
                    if ($p -and (Test-Path $p)) { $libs.Add($p) }
                }
            } catch {}
        }
    }
    return ($libs | Select-Object -Unique)
}

function Pick-KenshiFolderGui {
    try {
        Add-Type -AssemblyName System.Windows.Forms -ErrorAction Stop
        $dlg = New-Object System.Windows.Forms.FolderBrowserDialog
        $dlg.Description = "Select your Kenshi game folder (the folder containing kenshi_x64.exe)"
        $dlg.ShowNewFolderButton = $false
        if ($dlg.ShowDialog() -eq [System.Windows.Forms.DialogResult]::OK) {
            return $dlg.SelectedPath
        }
    } catch {}
    return ""
}

function Find-KenshiDir {
    param([string]$Hint)
    if ($Hint -and (Test-Path (Join-Path $Hint "kenshi_x64.exe"))) { return $Hint }
    if (Test-Path (Join-Path $ScriptDir "kenshi_x64.exe")) { return $ScriptDir }

    foreach ($lib in (Get-SteamLibraryPaths)) {
        $cand = Join-Path $lib "steamapps\common\Kenshi"
        if (Test-Path (Join-Path $cand "kenshi_x64.exe")) { return $cand }
    }

    foreach ($drive in @("C", "D", "E", "F", "G")) {
        foreach ($sub in @("SteamLibrary\steamapps\common\Kenshi", "Games\Kenshi", "GOG Games\Kenshi")) {
            $cand = "${drive}:\$sub"
            if (Test-Path (Join-Path $cand "kenshi_x64.exe")) { return $cand }
        }
    }
    return ""
}

Write-Host "============================================================" -ForegroundColor Cyan
Write-Host "  BeepFP — First-Person & 3rd-Person Action RPG Mod for Kenshi" -ForegroundColor Cyan
Write-Host "============================================================" -ForegroundColor Cyan
Write-Host ""

$target = Find-KenshiDir -Hint $KenshiDir
if (-not $target) {
    Write-Host "[BeepFP] Could not auto-detect Kenshi. Please select your Kenshi folder..." -ForegroundColor Yellow
    $target = Pick-KenshiFolderGui
}
if (-not $target) {
    $target = Read-Host "Paste your Kenshi folder path (the folder containing kenshi_x64.exe)"
}
$target = $target.Trim().Trim('"')
if (-not $target -or -not (Test-Path (Join-Path $target "kenshi_x64.exe"))) {
    throw "Could not find kenshi_x64.exe in '$target'. Make sure you selected the main Kenshi folder."
}

Write-Host "[BeepFP] Found Kenshi at: $target" -ForegroundColor Green

$cfgPath    = Join-Path $target "Plugins_x64.cfg"
$cfgBak     = "$cfgPath.beepfp.bak"
$shaderPath = Join-Path $target "data\materials\deferred\character.hlsl"
$shaderBak  = "$shaderPath.beepfp.bak"
$dllDst     = Join-Path $target "BeepFP_x64.dll"

if ($Uninstall) {
    if (Test-Path $dllDst) { Remove-Item -Force $dllDst }
    if (Test-Path $cfgBak) {
        Copy-Item -Force $cfgBak $cfgPath
        Write-Host "[BeepFP] Restored Plugins_x64.cfg from backup."
    } elseif (Test-Path $cfgPath) {
        $lines = Get-Content $cfgPath | Where-Object { $_ -notmatch "Plugin=BeepFP_x64" }
        Set-Content -Path $cfgPath -Value $lines
        Write-Host "[BeepFP] Removed Plugin=BeepFP_x64 from Plugins_x64.cfg."
    }
    if (Test-Path $shaderBak) {
        Copy-Item -Force $shaderBak $shaderPath
        Write-Host "[BeepFP] Restored original character.hlsl from backup."
    }
    Write-Host ""
    Write-Host "[BeepFP] Uninstalled cleanly! Your Kenshi install is back to vanilla." -ForegroundColor Green
    exit 0
}

$dllSrc = Join-Path $ScriptDir "BeepFP_x64.dll"
if (-not (Test-Path $dllSrc)) {
    $dllSrc = Join-Path $ScriptDir "build\BeepFP_x64.dll"
}
if (-not (Test-Path $dllSrc)) {
    throw "BeepFP_x64.dll not found next to INSTALL.bat. Make sure you extracted the entire ZIP first!"
}

if ([System.IO.Path]::GetFullPath($dllSrc) -ne [System.IO.Path]::GetFullPath($dllDst)) {
    Copy-Item -Force $dllSrc $dllDst
}

if (-not (Test-Path $cfgBak) -and (Test-Path $cfgPath)) {
    Copy-Item -Force $cfgPath $cfgBak
}

$cfgText = if (Test-Path $cfgPath) { Get-Content -Raw $cfgPath } else { "" }
if ($cfgText -notmatch "Plugin=BeepFP_x64") {
    Add-Content -Path $cfgPath -Value "`r`nPlugin=BeepFP_x64"
    Write-Host "[BeepFP] Registered Plugin=BeepFP_x64 in Plugins_x64.cfg."
} else {
    Write-Host "[BeepFP] Plugin=BeepFP_x64 already registered in Plugins_x64.cfg."
}

if (Test-Path $shaderPath) {
    if (-not (Test-Path $shaderBak)) {
        Copy-Item -Force $shaderPath $shaderBak
    }
    $raw = Get-Content -Raw $shaderBak
    $marker = "clip( -wet.z );"
    $snippet = "`r`n`r`n     // BeepFP: ultra-close eye-socket clip ONLY (< 1.6 units).`r`n     float bfpCamDist = length( worldPos.xyz - cameraPos );`r`n     if ( bfpCamDist < 1.6 ) clip( -1 );"
    if (($raw -notmatch "bfpCamDist") -and $raw.Contains($marker)) {
        $idx = $raw.IndexOf($marker)
        $patched = $raw.Substring(0, $idx + $marker.Length) + $snippet + $raw.Substring($idx + $marker.Length)
        [System.IO.File]::WriteAllText($shaderPath, $patched)
        Write-Host "[BeepFP] Patched First-Person eye clip into character.hlsl (backup saved)."
    }
}

Write-Host ""
Write-Host "============================================================" -ForegroundColor Green
Write-Host "  ALL DONE! BeepFP is installed and ready to play!" -ForegroundColor Green
Write-Host "============================================================" -ForegroundColor Green
Write-Host "  1. Launch Kenshi normally (via Steam or GOG)."
Write-Host "  2. Load or start a game, then press [Right Alt] to enter First-Person!"
Write-Host "  3. Scroll Mouse Wheel to zoom smoothly between 1st & 3rd Person."
Write-Host "  4. Press [F10] anytime for settings, [L] for Quests, [F7] for Weapon Mods."
Write-Host ""
Write-Host "  To uninstall anytime, just double-click UNINSTALL.bat."
