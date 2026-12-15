# 提出用：Release を作り直し、「遊ぶ」「ソース」のフォルダと zip を作る（出来上がりは Syusyoku\提出\）
$ErrorActionPreference = 'Stop'
$root  = Split-Path $PSScriptRoot -Parent                 # Syusyoku
$proj  = Join-Path $root 'GameEngine'
$name  = 'ThinkOrSink_' + (Get-Date -Format 'yyyyMMdd_HHmm')
$out   = Join-Path $root "提出\$name"
$work  = Join-Path $root '提出\_build'                    # 提出用の中間ファイル（いつもの x64\Release と混ぜない）
$skip  = @('*.bak', '*.devbak', 'playerdata.json', 'settings.json')   # セーブ・自分の設定・バックアップは入れない

function Copy-Tree($from, $to, [string[]]$extra) {
    robocopy $from $to /E /XF $skip /NFL /NDL /NJH /NJS /NP @extra | Out-Null
    if ($LASTEXITCODE -ge 8) { throw "コピーに失敗しました：$from" }
}

# 1) MSBuild を探す
$vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
$msbuild = & $vswhere -latest -requires Microsoft.Component.MSBuild -find 'MSBuild\**\Bin\MSBuild.exe' | Select-Object -First 1
if (-not $msbuild) { throw 'MSBuild が見つかりません' }

# 2) Release を作り直す（SUBMIT_BUILD＝テレメトリを送らない）
Write-Host 'ビルド中...'
$env:CL = '/DSUBMIT_BUILD'
& $msbuild (Join-Path $proj 'GameEngine.vcxproj') /t:Rebuild /p:Configuration=Release /p:Platform=x64 `
    "/p:OutDir=$($work -replace '\\','/')/bin/" "/p:IntDir=$($work -replace '\\','/')/obj/" /m /v:minimal /nologo
$code = $LASTEXITCODE
Remove-Item Env:CL
if ($code -ne 0) { throw "ビルドに失敗しました（$code）" }

# 3) 遊ぶ：ThinkOrSink.exe ＋ GameData（Assets・Shaders）
Write-Host 'フォルダを作成中...'
$play = Join-Path $out '遊ぶ'
New-Item -ItemType Directory -Force (Join-Path $play 'GameData') | Out-Null
Copy-Item (Join-Path $work 'bin\ThinkOrSink.exe') $play
Copy-Item (Join-Path $proj 'External\SDL3\lib\x64\SDL3.dll') $play   # 窓・入力の部品（exe の隣に要る）
Copy-Tree (Join-Path $proj 'Assets')  (Join-Path $play 'GameData\Assets')
Copy-Tree (Join-Path $proj 'Shaders') (Join-Path $play 'GameData\Shaders')

# 4) ソース：VS2022 で開いてそのままビルドできる一式
$src = Join-Path $out 'ソース'
New-Item -ItemType Directory -Force $src | Out-Null
Copy-Item (Join-Path $root 'GameEngine.sln') $src
Copy-Tree $proj (Join-Path $src 'GameEngine') @('/XD', (Join-Path $proj 'x64'), '.vs', 'Recordings', 'logs', '/XF', '*.user', 'imgui.ini', '*.pdb')

# 5) はじめに.txt
@"
Think or Sink（坂本 真弥）

■ 遊ぶ
  遊ぶ\ThinkOrSink.exe を起動してください（GameData フォルダは exe と同じ場所に置いたままにしてください）。
  動作環境：Windows 10 / 11、DirectX 11 が使える GPU

■ ソースからビルドする
  ソース\GameEngine.sln を Visual Studio 2022 で開き、Release | x64 でビルドしてください。
"@ | Set-Content -Encoding UTF8 (Join-Path $out 'はじめに.txt')

# 6) zip（Google ドライブに置く用）。中間ファイルは消す
Write-Host 'zip を作成中...'
Add-Type -AssemblyName System.IO.Compression.FileSystem
[System.IO.Compression.ZipFile]::CreateFromDirectory($out, "$out.zip", 'Optimal', $true)
Remove-Item $work -Recurse -Force
Write-Host "できました：$out.zip"
