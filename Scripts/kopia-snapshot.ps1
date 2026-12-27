# Snapshot of the project folder and the Asset Production folder (see kopia-config.ps1) into the
# Kopia repository on the external disk. The run succeeds only if every folder is recorded.
# Run by the scheduled task "Nevergone Kopia Snapshot" (weekly trigger and disk-arrival
# trigger, elevated, so Kopia uses VSS). Start it with Scripts/kopia-snapshot-manual.ps1.
# Exits 0 without error (and logs "skipped") when the repository is not reachable.
# -WaitForDisk: poll up to 60 s for the repository, because the drive letter is
# mounted a few seconds after the disk-arrival event fires.
# Every run ends with exactly one terminal log line: "skipped: ...", "error: ..." or
# "finished with exit code N" (the manual script waits for it).

param([switch]$WaitForDisk)

$ErrorActionPreference = 'Stop'

. (Join-Path $PSScriptRoot 'kopia-config.ps1')

try {
    if ($WaitForDisk) {
        $Deadline = (Get-Date).AddSeconds(60)
        while (-not (Test-KopiaRepo) -and (Get-Date) -lt $Deadline) {
            Start-Sleep -Seconds 3
        }
    }
    if (-not (Test-KopiaRepo)) {
        Write-Log "skipped: Kopia repository $RepoPath not available (external disk disconnected)"
        exit 0
    }

    $Kopia = Get-ChildItem "$env:LOCALAPPDATA\Microsoft\WinGet\Packages\Kopia.KopiaCLI_*" -Recurse -Filter kopia.exe |
        Select-Object -First 1 -ExpandProperty FullName
    if (-not $Kopia) {
        Write-Log 'error: kopia.exe not found'
        exit 1
    }

    # Kopia writes progress to stderr; do not let PowerShell turn that into errors.
    $ErrorActionPreference = 'Continue'
    $Code = 0
    $Vss = 'used'
    foreach ($Source in $SnapshotSources) {
        # One folder failing must not stop the others. Failure lines start with "failed:" because
        # "error:" is a terminal line for the manual script.
        $Name = Split-Path -Leaf $Source.Path
        if (-not (Test-Path -LiteralPath $Source.Path -PathType Container)) {
            Write-Log "failed: $Name (folder not found: $($Source.Path))"
            $Code = 1
            continue
        }
        # Policy per user@host:path in the repository, so it is set on every run: a new Windows user
        # or a moved folder would otherwise silently lose VSS. Setting it again is a no-op.
        # Compression is off by default in Kopia; it only applies to data uploaded from now on.
        $PolicyArgs = @('--enable-volume-shadow-copy=when-available', '--compression=zstd')
        $PolicyArgs += $Source.Ignore | ForEach-Object { "--add-ignore=$_" }
        $Output = @(& $Kopia policy set $Source.Path $PolicyArgs 2>&1)
        if ($LASTEXITCODE -ne 0) {
            $Output | Select-Object -Last 4 | ForEach-Object { Write-Log "kopia[$Name]: $_" }
            Write-Log "failed: $Name (could not set the snapshot policy)"
            $Code = 1
            continue
        }
        $Output = @(& $Kopia snapshot create $Source.Path 2>&1)
        $SourceCode = $LASTEXITCODE
        $Output | Select-Object -Last 4 | ForEach-Object { Write-Log "kopia[$Name]: $_" }
        if (-not ($Output -match 'creating volume shadow copy')) { $Vss = 'NOT used' }
        if ($SourceCode -ne 0) {
            Write-Log "failed: $Name (kopia exit code $SourceCode)"
            $Code = 1
        }
        else {
            Write-Log "recorded: $Name"
        }
    }
    Write-Log "vss: $Vss"
    Write-Log "finished with exit code $Code"
    exit $Code
}
catch {
    Write-Log "error: $($_.Exception.Message)"
    exit 1
}
