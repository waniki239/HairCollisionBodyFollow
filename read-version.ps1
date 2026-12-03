$ErrorActionPreference = 'Stop'
try {
    $path = Join-Path $PSScriptRoot 'version.txt'
    if (-not (Test-Path -LiteralPath $path -PathType Leaf)) {
        throw 'version.txt is missing.'
    }
    $raw = [System.IO.File]::ReadAllText($path)
    if ($raw.Length -gt 0 -and $raw[0] -eq [char]0xFEFF) {
        $raw = $raw.Substring(1)
    }
    if ($raw.EndsWith("`r`n")) {
        $raw = $raw.Substring(0, $raw.Length - 2)
    } elseif ($raw.EndsWith("`n") -or $raw.EndsWith("`r")) {
        $raw = $raw.Substring(0, $raw.Length - 1)
    }
    if ($raw.Contains("`r") -or $raw.Contains("`n")) {
        throw 'version.txt must contain exactly one non-empty line.'
    }
    $version = $raw.Trim()
    if ([string]::IsNullOrWhiteSpace($version) -or $version -notmatch '^[A-Za-z0-9][A-Za-z0-9._-]*$') {
        throw 'version contains unsupported filename characters.'
    }
    [Console]::WriteLine($version)
    exit 0
} catch {
    [Console]::Error.WriteLine($_.Exception.Message)
    exit 1
}
