# Converteert palet/transparante cover-PNG's naar 32-bit ARGB PNG.
# Originalen worden bewaard in de map _original (niet gescand door de shell).
Add-Type -AssemblyName System.Drawing

$Directory = Split-Path -Parent $MyInvocation.MyCommand.Path
$Backup = Join-Path $Directory '_original'
New-Item -ItemType Directory -Force $Backup | Out-Null

$Converted = 0
$Skipped = 0
$Failed = 0

Get-ChildItem -Path $Directory -Filter '*.png' -File | ForEach-Object {
    $SourcePath = $_.FullName
    $BackupPath = Join-Path $Backup $_.Name

    if (-not (Test-Path $BackupPath)) {
        Copy-Item $SourcePath $BackupPath -Force
    }

    $Header = [System.IO.File]::ReadAllBytes($SourcePath)
    if ($Header.Length -gt 25 -and $Header[25] -eq 6) {
        $Skipped++
        return
    }

    $TempPath = Join-Path $Directory ('_tmp_' + $_.BaseName + '.png')
    try {
        $Source = New-Object System.Drawing.Bitmap($SourcePath)
        $Target = New-Object System.Drawing.Bitmap($Source.Width, $Source.Height, [System.Drawing.Imaging.PixelFormat]::Format32bppArgb)
        $Graphics = [System.Drawing.Graphics]::FromImage($Target)
        $Graphics.Clear([System.Drawing.Color]::Transparent)
        $Graphics.DrawImageUnscaled($Source, 0, 0)
        $Graphics.Dispose()
        $Target.Save($TempPath, [System.Drawing.Imaging.ImageFormat]::Png)
        $Target.Dispose()
        $Source.Dispose()
        Move-Item $TempPath $SourcePath -Force
        $Converted++
    }
    catch {
        $Failed++
        if (Test-Path $TempPath) { Remove-Item $TempPath -Force }
        Write-Warning "Kon $_.Name niet converteren: $($_.Exception.Message)"
    }
}

"Converted: $Converted  Already ARGB: $Skipped  Failed: $Failed"
