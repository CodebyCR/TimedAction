# Creates the badge of the ReadMe and a Markdown report from the JSON of llvm-cov:
#   llvm-cov export -summary-only ... > coverage.json
param(
    [Parameter(Mandatory)] [string] $Json,
    [Parameter(Mandatory)] [string] $Badge,
    [Parameter(Mandatory)] [string] $Report
)
$ErrorActionPreference = 'Stop'

$culture = [Globalization.CultureInfo]::InvariantCulture
$data = (Get-Content -Raw $Json | ConvertFrom-Json).data[0]
if($data.totals.lines.count -eq 0) {
    throw "No lines are measured in '$Json'."
}

function Format-Percent($Summary) {
    # Rounded down, so only a complete coverage is shown as 100 %
    return ([Math]::Floor($Summary.percent * 10) / 10).ToString('0.0', $culture) + '%'
}

$percent = $data.totals.lines.percent
$text = Format-Percent $data.totals.lines
$color = if($percent -ge 80) { '#4c1' } elseif($percent -ge 60) { '#dfb317' } else { '#e05d44' }

@"
<svg xmlns="http://www.w3.org/2000/svg" width="110" height="20" role="img" aria-label="coverage: $text">
  <title>coverage: $text</title>
  <clipPath id="r"><rect width="110" height="20" rx="3" fill="#fff"/></clipPath>
  <g clip-path="url(#r)">
    <rect width="62" height="20" fill="#555"/>
    <rect x="62" width="48" height="20" fill="$color"/>
  </g>
  <g fill="#fff" text-anchor="middle" font-family="Verdana,Geneva,DejaVu Sans,sans-serif" font-size="11">
    <text x="31" y="14">coverage</text>
    <text x="86" y="14">$text</text>
  </g>
</svg>
"@ | Set-Content -Encoding utf8 $Badge

$lines = @('## Code coverage', '', '| | Covered | Total | Coverage |', '|---|---:|---:|---:|')
foreach($kind in 'lines', 'functions', 'regions', 'branches') {
    $summary = $data.totals.$kind
    $lines += "| $kind | $($summary.covered) | $($summary.count) | $(Format-Percent $summary) |"
}
$lines += @('', '<details><summary>Files</summary>', '', '| File | Lines | Coverage |', '|---|---:|---:|')
foreach($file in $data.files | Sort-Object { $_.summary.lines.percent }, filename) {
    $name = $file.filename -replace '\\', '/' -replace '^.*/TimedActionLib/', ''
    $summary = $file.summary.lines
    $lines += "| $name | $($summary.covered)/$($summary.count) | $(Format-Percent $summary) |"
}
$lines += @('', '</details>')
$lines | Set-Content -Encoding utf8 $Report

Write-Output "Line coverage: $text"
