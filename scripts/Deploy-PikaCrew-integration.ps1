## These steps copy the updated PikaCrew integration code from your repo to the Home Assistant VM and restart Home Assistant so it runs the new code. 
# 
# Deploy this integration:
# 1. Start the Home Assistant VM and wait for the web dashboard to load.
# 2. In Home Assistant, install the Samba share app if needed and make sure it is running.
# 3. Open PowerShell on Windows. The terminal inside Antigravity works if it uses PowerShell.
# 4. From the PikaCrew repo root, run:
#       .\scripts\Deploy-PikaCrewIntegration.ps1
# 5. Once the script confirms the copy succeeded, restart Home Assistant to load the update.

$ErrorActionPreference = 'Stop'
$repoRoot = Split-Path -Parent $PSScriptRoot

$secrets = Join-Path $repoRoot 'arduino\libraries\PikaCrewFirmware\src\PikaCrewSecrets.h'
$source = Join-Path $repoRoot 'home-assistant\custom_components\pikacrew_plans\__init__.py'

$content = Get-Content -LiteralPath $secrets -Raw
$match = [regex]::Match(
    $content,
    '(?m)^\s*constexpr\s+char\s+MQTT_HOST\s*\[\s*\]\s*=\s*"([^"]+)"'
)

if (-not $match.Success) {
    throw "Set MQTT_HOST in $secrets before deploying."
}

$haHost = $match.Groups[1].Value
$target = "\\$haHost\config\custom_components\pikacrew_plans"

New-Item -ItemType Directory -Path $target -Force | Out-Null
Copy-Item -LiteralPath $source -Destination (Join-Path $target '__init__.py') -Force

Write-Host "Copied __init__.py to $target. Restart Home Assistant to apply it."