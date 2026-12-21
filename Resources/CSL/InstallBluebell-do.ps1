# Preferably, execute the wrapper script InstallBluebell.cmd.
# If run directly, run from the desired CSL directory, with Windows PowerShell 5.1 or later, like 
# powershell -ExecutionPolicy Bypass -File .\InstallBluebell-do.ps1

$ErrorActionPreference = 'Stop'
$listing = 'https://drive.google.com/drive/folders/0B8hGoqCV5Z5AcTM4ZWhIX2RZT2M?resourcekey=0-axkxF99alUJ8uKL_24aItQ'
$support = 'https://forums.x-plane.org/forums/forum/457-livetraffic-support/'
$stage = 'Preparing installation'
$pushed = $false
$temp = $null

function Get-Download($url, $path) {
    & curl.exe -fL --progress-bar --retry 2 --connect-timeout 30 -o $path $url
    if ($LASTEXITCODE -ne 0) { throw "Download failed (curl exit code $LASTEXITCODE). See the message above." }
}

try {
    $target = Join-Path (Get-Location).Path 'Bluebell'
    $answer = Read-Host "Install Bluebell CSL models into $target and replace matching files? [y/N]"
    if ($answer -notmatch '^(y|yes)$') {
        Write-Host 'Installation cancelled.'
        exit 0
    }

    Get-Command curl.exe, tar.exe -CommandType Application | Out-Null
    [IO.Directory]::CreateDirectory($target) | Out-Null
    Push-Location -LiteralPath $target
    $pushed = $true
    $candidate = Join-Path $target ([IO.Path]::GetRandomFileName())
    [IO.File]::Open($candidate, 'CreateNew').Dispose()
    $temp = $candidate
    $stage = 'Reading Google Drive folder'
    Write-Host "$stage..."
    Get-Download $listing $temp

    # Drive includes a file ID and filename on each tooltip element.
    $pattern = 'data-id="([\w-]+)"[^>]*data-tooltip="([A-Za-z0-9_ .-]+\.zip)(?: |")'
    $files = [ordered]@{}
    foreach ($entry in [regex]::Matches([IO.File]::ReadAllText($temp), $pattern)) {
        $files[$entry.Groups[2].Value] = $entry.Groups[1].Value
    }
    foreach ($part in 'Airbus1','Airbus2','Boeing1','Boeing2','Boeing3','GA','Heli','Jets','Props') {
        if (!$files.Contains("BB_$part.zip")) { throw "Missing BB_$part.zip in the Google Drive listing." }
    }

    $index = 0
    foreach ($name in $files.Keys) {
        $index++
        $stage = "[$index/$($files.Count)] Downloading $name"
        Write-Host "$stage..."
        Get-Download "https://drive.usercontent.google.com/download?id=$($files[$name])&export=download&confirm=t" $temp
        $stream = [IO.File]::OpenRead($temp)
        try {
            if ($stream.ReadByte() -ne 80 -or $stream.ReadByte() -ne 75) {
                throw 'Google Drive did not return a ZIP file. Check download permissions or quota.'
            }
        } finally { $stream.Dispose() }

        # Windows bsdtar merges existing directories, including Airbus and Boeing.
        $stage = "[$index/$($files.Count)] Extracting $name"
        Write-Host "$stage..."
        & tar.exe -xf $temp
        if ($LASTEXITCODE -ne 0) { throw 'Extraction failed. Check the archive, disk space and permissions.' }
    }

    $stage = 'Verifying model folders'
    $folders = @(Get-ChildItem -LiteralPath $target -Directory -Force)
    if (!$folders.Count) { throw 'No model folders found.' }
    foreach ($folder in $folders) {
        if (!(Test-Path -LiteralPath (Join-Path $folder.FullName 'xsb_aircraft.txt') -PathType Leaf)) {
            throw "Missing xsb_aircraft.txt in $($folder.Name)."
        }
    }
    $stage = 'Removing temporary download'
    Remove-Item -LiteralPath $temp -Force
    $temp = $null
    Write-Host "Installed $index Bluebell ZIPs into $target ($($folders.Count) model folders verified)."
} catch {
    [Console]::Error.WriteLine("Installation failed - $stage - $($_.Exception.Message)")
    [Console]::Error.WriteLine("Support: $support")
    exit 1
} finally {
    if ($temp) { Remove-Item -LiteralPath $temp -Force -ErrorAction Continue }
    if ($pushed) { Pop-Location }
}
