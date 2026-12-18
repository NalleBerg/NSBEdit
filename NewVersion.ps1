# NewVersion.ps1
# Updates version and published date across the project

param(
    [string]$PublishedDate = "",
    [string]$Version = "",
    [string]$Channel = ""
)

function Get-NowStrings {
    $n = Get-Date
    return @{ Published = $n.ToString('dd.MM.yyyy HH:mm'); Version = $n.ToString('yyyy.MM.dd.HH') }
}

if ([string]::IsNullOrWhiteSpace($PublishedDate) -or [string]::IsNullOrWhiteSpace($Version)) {
    $now = Get-NowStrings
    if ([string]::IsNullOrWhiteSpace($PublishedDate)) { $PublishedDate = $now.Published }
    if ([string]::IsNullOrWhiteSpace($Version)) { $Version = $now.Version }
}

if ([string]::IsNullOrWhiteSpace($Channel)) {
    $curverPath = Join-Path $PSScriptRoot "curver.txt"
    if (Test-Path $curverPath) {
        $oldChannel = Get-Content $curverPath -Encoding UTF8 |
            Where-Object { $_ -match '^Channel:\s*(.+)' } |
            Select-Object -First 1
        if ($oldChannel) {
            $Channel = ($oldChannel -replace '^Channel:\s*', '').Trim()
        }
    }
}
if ([string]::IsNullOrWhiteSpace($Channel)) { $Channel = "stable" }

Write-Host 'Updating version information...' -ForegroundColor Cyan
Write-Host "  Published: $PublishedDate" -ForegroundColor Green
Write-Host "  Version: $Version" -ForegroundColor Green

# Update curver.txt (write two lines)
$curverPath = Join-Path $PSScriptRoot 'curver.txt'
$lines = @("Published: $PublishedDate", "Version: $Version", "Channel: $Channel")
$lines | Out-File -FilePath $curverPath -Encoding UTF8
Write-Host '✓ Updated curver.txt  (About dialog will show the new Published/Version)' -ForegroundColor Green

Write-Host ''
Write-Host 'Version update complete!' -ForegroundColor Green
Write-Host 'Run .\makeit.bat to rebuild with new version.' -ForegroundColor Cyan
