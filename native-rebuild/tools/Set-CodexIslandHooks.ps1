# Run from the build/install directory, or provide -Bridge explicitly.
[CmdletBinding()]
param(
    [string]$Bridge = (Join-Path $PSScriptRoot 'KongdesktopCodexBridge.exe'),
    [string]$CodexHome = $(if ($env:CODEX_HOME) { $env:CODEX_HOME } else { Join-Path $HOME '.codex' }),
    [switch]$Remove,
    [switch]$TestConnection
)
$ErrorActionPreference = 'Stop'
$target = [IO.Path]::GetFullPath($CodexHome)
$file = Join-Path $target 'hooks.json'
if (!$Remove) {
    $Bridge = (Get-Item -LiteralPath $Bridge).FullName
    if ([IO.Path]::GetFileName($Bridge) -ne 'KongdesktopCodexBridge.exe' -or $Bridge -match '[%!"$;&^|<>''\x60\r\n]') {
        throw 'Select the original KongdesktopCodexBridge.exe under a plain local path.'
    }
}
if ($TestConnection) {
    $turn = [guid]::NewGuid().ToString()
    foreach ($event in 'UserPromptSubmit','Stop') {
        @{ hook_event_name=$event; session_id='test'; turn_id=$turn; cwd='Kongdesktop' } |
            ConvertTo-Json -Compress | & $Bridge --check
        if ($LASTEXITCODE) { throw 'Enable Dynamic Island and Codex tasks in the matching Kongdesktop build first.' }
        if ($event -eq 'UserPromptSubmit') { Start-Sleep -Seconds 2 }
    }
    Write-Output 'Codex bridge connected'
    return
}
$exists = Test-Path -LiteralPath $file
if ($Remove -and !$exists) { return }
if ($exists) {
    $original = [IO.File]::ReadAllText($file)
    $config = $original | ConvertFrom-Json
    if ($config.hooks -isnot [pscustomobject]) { throw 'Unexpected hooks.json structure. File unchanged.' }
} else {
    $config = [pscustomobject]@{hooks=[pscustomobject]@{}}
}
$changed = $false
foreach ($event in 'UserPromptSubmit','PermissionRequest','PostToolUse','PostModelRequest','Stop','Interrupt') {
    $groups = $config.hooks.$event
    if ($null -ne $groups -and $groups -isnot [array]) { throw "Invalid group for $event" }
    $keep = @()
    foreach ($group in $groups) {
        if ($group.hooks -isnot [array]) { throw "Invalid handlers for $event" }
        $handlers = @($group.hooks | Where-Object {
            !($_.type -eq 'command' -and $_.command -match '[\\/]KongdesktopCodexBridge\.exe"? --island$')
        })
        if ($handlers.Count -ne $group.hooks.Count) {
            $changed = $true
            if (!$handlers.Count) { continue }
            $group.hooks = $handlers
        }
        $keep += $group
    }
    if (!$Remove) {
        $command = if ($Bridge -match '\s|\(|\)') { 'cmd.exe /d /c "' + $Bridge + '" --island' } else { $Bridge + ' --island' }
        $keep += [pscustomobject]@{hooks=@([pscustomobject]@{type='command'; command=$command; timeout=2})}
        $changed = $true
    }
    if ($keep.Count) { $config.hooks | Add-Member -Force -NotePropertyName $event -NotePropertyValue $keep }
    elseif ($null -ne $groups) { $config.hooks.PSObject.Properties.Remove($event) }
}
if (!$changed) { return }
$json = $config | ConvertTo-Json -Depth 70
if ($exists -and $original -ceq $json) { return }
[void][IO.Directory]::CreateDirectory($target)
$tmp = Join-Path $target ([IO.Path]::GetRandomFileName())
[IO.File]::WriteAllText($tmp, $json, [Text.UTF8Encoding]::new($false))
if ($exists) {
    if ([IO.File]::ReadAllText($file) -cne $original) { throw 'hooks.json changed concurrently. Retry.' }
    [IO.File]::Replace($tmp, $file, "$file.$([guid]::NewGuid()).bak")
} else {
    [IO.File]::Move($tmp, $file)
}
Write-Output "Updated $file"
