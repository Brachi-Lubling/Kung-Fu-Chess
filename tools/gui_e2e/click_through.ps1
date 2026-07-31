<#
Drives two real Kung-Fu-Chess.UI.exe processes through register -> play -> matched,
keyboard-only (WM_CHAR via PostMessage), against whatever server is listening on
localhost:9002. Mouse automation (PostMessage WM_LBUTTONDOWN/UP, and real SetCursorPos)
was tried and found unreliable on a machine that's in interactive use at the same time
-- see memory `project_ui_e2e_automation` -- so this only ever sends characters, which
is the one technique proven to work.

Requires the two keyboard-only shortcuts this harness exists to exercise:
  - LoginScreen: Ctrl+R (ASCII 18) submits Register (mirrors Enter -> Login).
  - LobbyScreen: Enter on the choice screen submits Play.

Usage:
  .\click_through.ps1 -ExePath ..\..\x64\Debug\Kung-Fu-Chess.UI.exe -OutDir .\out

Takes a PrintWindow screenshot of each window's own hwnd only (never the full desktop
-- a full-screen capture on this machine has previously caught unrelated personal
content in the background) into $OutDir for visual confirmation that both clients
reached the in-game board.
#>
param(
    [Parameter(Mandatory = $true)][string]$ExePath,
    [string]$OutDir = ".\out"
)

Add-Type -TypeDefinition @'
using System;
using System.Runtime.InteropServices;

namespace KfcAutomation {
    public struct RECT { public int Left; public int Top; public int Right; public int Bottom; }

    public static class Win32 {
        [DllImport("user32.dll")]
        public static extern bool PostMessage(IntPtr hWnd, uint Msg, IntPtr wParam, IntPtr lParam);

        [DllImport("user32.dll")]
        public static extern bool PrintWindow(IntPtr hWnd, IntPtr hdcBlt, uint nFlags);

        [DllImport("user32.dll")]
        public static extern bool GetWindowRect(IntPtr hWnd, out RECT lpRect);
    }
}
'@

New-Item -ItemType Directory -Force -Path $OutDir | Out-Null

$WM_CHAR = 0x0102

function Send-Char([IntPtr]$hwnd, [int]$code) {
    [KfcAutomation.Win32]::PostMessage($hwnd, $WM_CHAR, [IntPtr]$code, [IntPtr]::Zero) | Out-Null
    Start-Sleep -Milliseconds 30
}

function Send-Text([IntPtr]$hwnd, [string]$text) {
    foreach ($ch in $text.ToCharArray()) { Send-Char $hwnd ([int]$ch) }
}

function Wait-MainWindow([System.Diagnostics.Process]$proc) {
    for ($i = 0; $i -lt 100; $i++) {
        $proc.Refresh()
        if ($proc.MainWindowHandle -ne [IntPtr]::Zero) { return $proc.MainWindowHandle }
        Start-Sleep -Milliseconds 100
    }
    throw "Window never appeared for PID $($proc.Id)"
}

function Save-WindowScreenshot([IntPtr]$hwnd, [string]$path) {
    $rect = New-Object KfcAutomation.RECT
    [KfcAutomation.Win32]::GetWindowRect($hwnd, [ref]$rect) | Out-Null
    $w = $rect.Right - $rect.Left
    $h = $rect.Bottom - $rect.Top
    $bmp = New-Object System.Drawing.Bitmap $w, $h
    $g = [System.Drawing.Graphics]::FromImage($bmp)
    $hdc = $g.GetHdc()
    [KfcAutomation.Win32]::PrintWindow($hwnd, $hdc, 1) | Out-Null
    $g.ReleaseHdc($hdc)
    $bmp.Save($path, [System.Drawing.Imaging.ImageFormat]::Png)
    $g.Dispose(); $bmp.Dispose()
}

Add-Type -AssemblyName System.Drawing

$suffix = Get-Random
$u1 = "gui_e2e_a_$suffix"
$u2 = "gui_e2e_b_$suffix"
$pw = "pw123456"

Write-Host "Launching two UI clients: $u1 / $u2"
$p1 = Start-Process -FilePath $ExePath -PassThru
$p2 = Start-Process -FilePath $ExePath -PassThru

try {
    $h1 = Wait-MainWindow $p1
    $h2 = Wait-MainWindow $p2
    Write-Host "Windows ready: hwnd1=$h1 hwnd2=$h2"

    # LoginScreen starts on the username field; Tab switches to password;
    # Ctrl+R (18) submits Register (LoginScreen::handle_key).
    Send-Text $h1 $u1
    Send-Char $h1 9
    Send-Text $h1 $pw
    Send-Char $h1 18

    Send-Text $h2 $u2
    Send-Char $h2 9
    Send-Text $h2 $pw
    Send-Char $h2 18

    Write-Host "Register sent for both, waiting for auth + lobby..."
    Start-Sleep -Seconds 3

    # LobbyScreen's choice screen: Enter (13) submits Play (LobbyScreen::handle_key).
    Send-Char $h1 13
    Send-Char $h2 13

    Write-Host "Play sent for both, waiting for matchmaking + snapshot..."
    Start-Sleep -Seconds 5

    $shot1 = Join-Path $OutDir "player1.png"
    $shot2 = Join-Path $OutDir "player2.png"
    Save-WindowScreenshot $h1 $shot1
    Save-WindowScreenshot $h2 $shot2
    Write-Host "Saved $shot1 and $shot2 -- inspect visually to confirm both reached the in-game board."
}
finally {
    Stop-Process -Id $p1.Id -Force -ErrorAction SilentlyContinue
    Stop-Process -Id $p2.Id -Force -ErrorAction SilentlyContinue
}
