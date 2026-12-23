# MODS: removes older packages from dist\ once a new one has been built.
# Only touches Aseprite-mods-*-win64 folders, zips and manifests.
param(
  [Parameter(Mandatory = $true)][string]$Dist,
  [Parameter(Mandatory = $true)][string]$Keep
)

Get-ChildItem -LiteralPath $Dist | Where-Object {
  $_.Name -match '^Aseprite-mods-.+-win64(\.zip(\.json)?)?$' -and
  $_.Name -notin @($Keep, "$Keep.zip", "$Keep.zip.json")
} | ForEach-Object {
  $old = $_
  if ($old.PSIsContainer) {
    # an aseprite.ini here means this copy holds somebody's portable settings
    if (Test-Path -LiteralPath (Join-Path $old.FullName 'aseprite.ini')) {
      Write-Host "[pkg] kept     : $($old.Name) (has its own settings)"
      return
    }
    # delete the program first: it fails while that copy is running, and then
    # the folder is left whole instead of half deleted
    $exe = Join-Path $old.FullName 'aseprite.exe'
    if (Test-Path -LiteralPath $exe) {
      try { Remove-Item -LiteralPath $exe -Force -ErrorAction Stop }
      catch {
        Write-Host "[pkg] kept     : $($old.Name) (still running)"
        return
      }
    }
  }
  try {
    Remove-Item -LiteralPath $old.FullName -Recurse -Force -ErrorAction Stop
    Write-Host "[pkg] removed  : $($old.Name)"
  }
  catch {
    Write-Host "[pkg] WARNING: could not remove $($old.Name): $($_.Exception.Message)"
  }
}
