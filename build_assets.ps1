$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $MyInvocation.MyCommand.Path

function Compress-ToHeader {
  param(
    [string]$FilePath,
    [string]$VarName
  )
  $bytes = [System.IO.File]::ReadAllBytes($FilePath)
  $ms = New-Object System.IO.MemoryStream
  $gz = New-Object System.IO.Compression.GZipStream($ms, [System.IO.Compression.CompressionLevel]::Optimal)
  $gz.Write($bytes, 0, $bytes.Length)
  $gz.Close()
  $out = $ms.ToArray()
  $ms.Close()

  $sb = New-Object System.Text.StringBuilder
  [void]$sb.AppendLine("// Source: $(Split-Path -Leaf $FilePath) ($($bytes.Length) -> $($out.Length) bytes)")
  [void]$sb.AppendLine("const uint32_t ${VarName}_LEN = $($out.Length);")
  [void]$sb.AppendLine("const uint8_t ${VarName}[] PROGMEM = {")
  for ($i = 0; $i -lt $out.Length; $i += 16) {
    $end = [Math]::Min($i + 15, $out.Length - 1)
    $slice = ($i..$end | ForEach-Object { "0x{0:X2}" -f $out[$_] }) -join ','
    $comma = if ($end -lt ($out.Length - 1)) { ',' } else { '' }
    [void]$sb.AppendLine("  $slice$comma")
  }
  [void]$sb.AppendLine("};")
  return @{ Text = $sb.ToString(); Orig = $bytes.Length; Gz = $out.Length }
}

$tv = Compress-ToHeader -FilePath (Join-Path $root 'web\tv.html') -VarName 'TV_HTML_GZ'
$pad = Compress-ToHeader -FilePath (Join-Path $root 'web\pad.html') -VarName 'PAD_HTML_GZ'
$wifi = Compress-ToHeader -FilePath (Join-Path $root 'web\wifi.html') -VarName 'WIFI_HTML_GZ'
$snes = Compress-ToHeader -FilePath (Join-Path $root 'web\snes.min.js') -VarName 'SNES_JS_GZ'
$nes = Compress-ToHeader -FilePath (Join-Path $root 'web\nes.min.js') -VarName 'NES_JS_GZ'

$header = @"
#pragma once
#include <Arduino.h>

$($tv.Text)
$($pad.Text)
$($wifi.Text)
$($snes.Text)
$($nes.Text)
"@

$outPath = Join-Path $root 'web_assets.h'
[System.IO.File]::WriteAllText($outPath, $header, [System.Text.Encoding]::ASCII)
Write-Output "Generated web_assets.h: tv=$($tv.Orig)->$($tv.Gz), pad=$($pad.Orig)->$($pad.Gz), wifi=$($wifi.Orig)->$($wifi.Gz), snes=$($snes.Orig)->$($snes.Gz), nes=$($nes.Orig)->$($nes.Gz) bytes"
