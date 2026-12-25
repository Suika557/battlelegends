$ErrorActionPreference = 'Stop'
$port = 47832
$url = "http://127.0.0.1:$port/"
$entry = Join-Path $PSScriptRoot 'server.mjs'
$root = Split-Path -Parent $PSScriptRoot

function Get-WorkbenchListener {
    Get-NetTCPConnection -State Listen -ErrorAction Stop |
        Where-Object { $_.LocalPort -eq $port -and $_.LocalAddress -in '127.0.0.1','0.0.0.0','::' }
}

function Switch-PlayerWorkbenchService {
    $listeners = @(Get-WorkbenchListener)
    if ($listeners.Count) {
        # Match both this project's absolute script path and the listening Node process.
        $id = $listeners[0].OwningProcess
        $target = Get-Process -Id $id
        $null = $target.Handle
        $info = Get-CimInstance Win32_Process -Filter "ProcessId=$id"
        $scriptPath = [regex]::Escape($entry)
        $command = '^\s*(?:"[^"]+"|\S+)\s+(?:"{0}"|{0})(?:\s+--no-open)?\s*$' -f $scriptPath
        if ($listeners.Count -ne 1 -or $listeners[0].LocalAddress -ne '127.0.0.1' -or
            $info.Name -ne 'node.exe' -or $info.CommandLine -notmatch $command -or $target.HasExited) {
            throw "端口 $port 已被其他程序占用或无法确认身份。未关闭任何程序。"
        }
        Stop-Process -InputObject $target -ErrorAction Stop
        if (-not $target.WaitForExit(5000) -or (Get-WorkbenchListener)) {
            throw "服务未能完全停止，请检查端口 $port。"
        }
        Write-Host 'Battle Legends 玩家工作台已停止。' -ForegroundColor Yellow
        return
    }

    $node = Join-Path $env:USERPROFILE '.cache\codex-runtimes\codex-primary-runtime\dependencies\node\bin\node.exe'
    if (-not (Test-Path -LiteralPath $node -PathType Leaf)) {
        $node = Join-Path $env:USERPROFILE '.dsh\dsh-runtimes\dsh-primary-runtime\dependencies\node\bin\node.exe'
        if (-not (Test-Path -LiteralPath $node -PathType Leaf)) {
            $node = (Get-Command node.exe -CommandType Application -ErrorAction Stop | Select-Object -First 1).Source
        }
    }
    $child = Start-Process -FilePath $node -ArgumentList ('"{0}" --no-open' -f $entry) -WorkingDirectory $root -WindowStyle Hidden -PassThru
    $deadline = [DateTime]::UtcNow.AddSeconds(6)
    do {
        Start-Sleep -Milliseconds 250
        if ($child.HasExited) { break }
        try {
            $state = Invoke-RestMethod -Uri ($url + 'api/state') -TimeoutSec 2
        } catch { continue }
        if (($state.state -or $state.resetRequired) -and (Get-WorkbenchListener).OwningProcess -eq $child.Id) {
            Write-Host "Battle Legends 玩家工作台已在后台启动。  $url" -ForegroundColor Green
            return
        }
    } while ([DateTime]::UtcNow -lt $deadline)
    throw "未能确认工作台启动成功。请检查 Node.js 和端口 $port。"
}

$gate = [System.Threading.Mutex]::new($false, 'Local\BattleLegendsPlayerWorkbenchToggle47832')
$locked = $false
try {
    $locked = $gate.WaitOne(0)
    if (-not $locked) { throw '工作台正在切换状态，请稍候。' }
    Switch-PlayerWorkbenchService
} catch {
    Write-Host $_.Exception.Message -ForegroundColor Red
    exit 1
} finally {
    if ($locked) { $gate.ReleaseMutex() }
    $gate.Dispose()
}
Start-Sleep -Milliseconds 1600
