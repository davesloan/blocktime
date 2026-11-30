# BlockTime
# Copyright (C) 2026 Dave Sloan
# SPDX-License-Identifier: GPL-3.0-or-later
#
# A probe for SayIntentions' setVar (R13, D-277): sets one SayIntentions variable, by default the seat-belt light
# (L:SIAI_SEATBELT_LIGHT, 0 off, 1 on), which the SAPI docs appear to tie to the cabin crew's announcement. Run it in
# cruise with a flight loaded and listen. It reads both keys from BlockTime's settings.json and prints only the HTTP
# status and SayIntentions' answer, never a key (docs/notes/sayintentions-api.md).
#
#   powershell -File tools\si-setvar.ps1 -Value 0
#   powershell -File tools\si-setvar.ps1 -Value 1

param(
    [string]$Var = "SIAI_SEATBELT_LIGHT",
    [Parameter(Mandatory = $true)][ValidateSet("0", "1")][string]$Value,
    [string]$Category = "L",
    [string]$Settings = (Join-Path $env:LOCALAPPDATA "BlockTime\settings.json")
)

$ErrorActionPreference = "Stop"
$s = Get-Content -Raw -Path $Settings | ConvertFrom-Json
$apiKey = $s.sayintentions_api_key
$developerKey = $s.sayintentions_developer_key
if ([string]::IsNullOrEmpty($apiKey) -or [string]::IsNullOrEmpty($developerKey)) {
    Write-Output "settings.json has no sayintentions_api_key or sayintentions_developer_key."
    exit 1
}

# Whatever is printed goes through this, so neither key can show even if an answer echoes one.
function Hide-Keys([string]$text) {
    if ($null -eq $text) { return "" }
    return $text.Replace($apiKey, "<api_key>").Replace($developerKey, "<developer_key>")
}

$query = "api_key=" + [uri]::EscapeDataString($apiKey) + "&var=" + [uri]::EscapeDataString($Var) +
         "&value=" + [uri]::EscapeDataString($Value) + "&category=" + [uri]::EscapeDataString($Category)
$url = "https://apipri.sayintentions.ai/sapi/setVar?" + $query

try {
    $r = Invoke-WebRequest -Uri $url -Headers @{ "X-Developer-Key" = $developerKey } -UseBasicParsing
    Write-Output ("HTTP " + [int]$r.StatusCode)
    Write-Output (Hide-Keys $r.Content)
} catch [System.Net.WebException] {
    $resp = $_.Exception.Response
    if ($resp) {
        Write-Output ("HTTP " + [int]$resp.StatusCode)
        $reader = New-Object System.IO.StreamReader($resp.GetResponseStream())
        Write-Output (Hide-Keys $reader.ReadToEnd())
    } else {
        Write-Output ("No answer: " + (Hide-Keys $_.Exception.Message))
    }
    exit 1
}
