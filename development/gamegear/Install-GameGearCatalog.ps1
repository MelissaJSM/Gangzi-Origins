[CmdletBinding()]
param(
    [Parameter(Mandatory)][ValidateSet('Apply', 'Restore')][string] $Action,
    [string] $GameRoot = "${env:ProgramFiles(x86)}\Steam\steamapps\common\SonicOrigins",
    [string] $PackagePath
)
$ErrorActionPreference = 'Stop'
if (-not $PackagePath) { $PackagePath = $PSScriptRoot }

function Get-Digest([string] $Path) {
    $algorithm = [Security.Cryptography.SHA256]::Create()
    $stream = [IO.File]::OpenRead($Path)
    try {
        [BitConverter]::ToString($algorithm.ComputeHash($stream)).Replace('-','').ToLowerInvariant()
    } finally {
        $stream.Dispose()
        $algorithm.Dispose()
    }
}

$game = (Resolve-Path -LiteralPath $GameRoot).Path
$store = Join-Path $game 'image\x64\raw\bindata'
$catalogBackup = Join-Path $game 'EverysBackup\GameGear_Catalog'
$driftBackup = Join-Path $game 'EverysBackup\GameGear_Drift_v372'
$manifest = Get-Content -Raw -Encoding UTF8 -LiteralPath (Join-Path $PackagePath 'manifest.json') | ConvertFrom-Json
if (Get-Process -Name SonicOrigins -ErrorAction SilentlyContinue) {
    throw 'Close Sonic Origins before applying or restoring the patch.'
}
$lock = [Threading.Mutex]::new($false, 'Local\GangZi_Everys_GameGear_Drift_372')
$held = $false
$changed = @()
try {
    try { $held = $lock.WaitOne(0) }
    catch [Threading.AbandonedMutexException] { $held = $true }
    if (-not $held) { throw 'Another Game Gear installation is running.' }
    $ids = @($manifest.psobject.Properties.Name | Sort-Object)
    if (($ids -join ',') -ne '001,002,003,004,005,006,007,008,009,010,011,013,014') { throw 'Incomplete Game Gear catalog.' }
    $jobs = foreach ($id in $ids) {
        $backup = if ($id -in '004','007') { $driftBackup } else { $catalogBackup }
        $info = $manifest.$id
        $filename = "$id.bin"
        $dest = (Resolve-Path -LiteralPath (Join-Path $store $filename)).Path
        $payload = Join-Path (Join-Path $PackagePath 'bindata') $filename
        $copy = Join-Path $backup $filename
        $before = Get-Digest $dest
        $stock = $info.stock_container_sha256
        $edited = $info.edited_container_sha256
        $previous = $info.previous_container_sha256
        $supported = @($stock, $edited, $previous) + @($info.additional_previous_container_sha256)
        if ($before -notin $supported) { throw "Unknown installed edition or another mod in $filename" }
        if ($Action -eq 'Apply' -and (Get-Digest $payload) -ne $edited) { throw "Damaged local package: $filename" }
        if ((Test-Path -LiteralPath $copy) -and (Get-Digest $copy) -ne $stock) { throw "Invalid original backup: $filename" }
        if ($before -ne $stock -and -not (Test-Path -LiteralPath $copy)) { throw "Original backup needed: $filename" }
        [pscustomobject]@{ Name=$filename; Destination=$dest; Payload=$payload; Backup=$copy; Original=$stock; Edited=$edited; Before=$before }
    }
    if ($Action -eq 'Apply') {
        foreach ($job in $jobs) {
            $backup = [IO.Path]::GetDirectoryName($job.Backup)
            [IO.Directory]::CreateDirectory($backup) | Out-Null
            if (-not (Test-Path -LiteralPath $job.Backup)) {
                $tempBackup = Join-Path $backup ([guid]::NewGuid().ToString()+'.tmp')
                try {
                    [IO.File]::Copy($job.Destination,$tempBackup)
                    if ((Get-Digest $tempBackup) -ne $job.Original) { throw "Original changed: $($job.Name)" }
                    [IO.File]::Move($tempBackup,$job.Backup)
                } finally {
                    if (Test-Path -LiteralPath $tempBackup) { Remove-Item -LiteralPath $tempBackup }
                }
            }
        }
    }
    foreach ($job in $jobs) {
        $targetHash = if ($Action -eq 'Apply') { $job.Edited } else { $job.Original }
        if ($job.Before -eq $targetHash) { continue }
        $sourceFile = if ($Action -eq 'Apply') { $job.Payload } else { $job.Backup }
        $stage = Join-Path $store ([guid]::NewGuid().ToString()+'.tmp')
        $heldCopy = Join-Path $store ([guid]::NewGuid().ToString()+'.rollback')
        try {
            [IO.File]::Copy($sourceFile,$stage)
            if ((Get-Digest $stage) -ne $targetHash -or (Get-Digest $job.Destination) -ne $job.Before) { throw "File changed: $($job.Name)" }
            [IO.File]::Replace($stage,$job.Destination,$heldCopy)
            $changed += [pscustomobject]@{ Copy=$heldCopy; Destination=$job.Destination }
            if ((Get-Digest $job.Destination) -ne $targetHash) { throw "Verification failed: $($job.Name)" }
        } finally {
            if (Test-Path -LiteralPath $stage) { Remove-Item -LiteralPath $stage }
        }
    }
    foreach ($item in $changed) {
        Remove-Item -LiteralPath $item.Copy -ErrorAction SilentlyContinue
    }
    Write-Output "Game Gear catalog verified ($Action)."
} catch {
    foreach ($item in $changed) {
        if (Test-Path -LiteralPath $item.Copy) {
            $failed = Join-Path $store ([guid]::NewGuid().ToString()+'.tmp')
            [IO.File]::Replace($item.Copy,$item.Destination,$failed)
            Remove-Item -LiteralPath $failed
        }
    }
    throw
} finally {
    if ($held) { $lock.ReleaseMutex() }
    $lock.Dispose()
}
