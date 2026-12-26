param(
    [Parameter(Mandatory=$true)][string]$Output,
    [ValidateSet('light','dark')][string]$Theme = 'light',
    [string]$Accent = '',
    [switch]$Empty,
    [uint32]$ProcessId = 0,
    [int]$Tabs = 0
)

# Capture la fenetre Hors-champ pour la revue visuelle et la documentation.
# Script volontairement en ASCII pur (regle R-01).

$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$exe = Join-Path $root 'build\Release\HorsChamp.exe'
if (-not (Test-Path -LiteralPath $exe)) {
    throw "Executable introuvable : $exe"
}

Add-Type -TypeDefinition @'
using System;
using System.Runtime.InteropServices;
public static class HcCaptureApi {
    [StructLayout(LayoutKind.Sequential)] public struct RECT { public int Left, Top, Right, Bottom; }
    [DllImport("user32.dll", CharSet=CharSet.Unicode)] public static extern IntPtr FindWindow(string cls, string title);
    [DllImport("user32.dll")] public static extern bool IsWindowVisible(IntPtr hwnd);
    [DllImport("user32.dll")] public static extern bool ShowWindow(IntPtr hwnd, int cmd);
    [DllImport("user32.dll")] public static extern bool SetForegroundWindow(IntPtr hwnd);
    [DllImport("user32.dll")] public static extern bool BringWindowToTop(IntPtr hwnd);
    [DllImport("user32.dll")] public static extern bool GetWindowRect(IntPtr hwnd, out RECT rect);
    [DllImport("user32.dll")] public static extern bool PostMessage(IntPtr hwnd, uint msg, IntPtr w, IntPtr l);
    [DllImport("user32.dll")] public static extern bool SetProcessDPIAware();
}
'@
[void][HcCaptureApi]::SetProcessDPIAware()
Add-Type -AssemblyName System.Drawing

$oldTheme = $env:HORSCHAMP_THEME
$oldAccent = $env:HORSCHAMP_ACCENT
$oldPid = $env:HORSCHAMP_ONLY_PID
try {
    $env:HORSCHAMP_THEME = $Theme
    if ($Accent) { $env:HORSCHAMP_ACCENT = $Accent } else { Remove-Item Env:HORSCHAMP_ACCENT -ErrorAction SilentlyContinue }
    if ($Empty) { $env:HORSCHAMP_ONLY_PID = '4294967294' }
    elseif ($ProcessId -ne 0) { $env:HORSCHAMP_ONLY_PID = [string]$ProcessId }
    else { Remove-Item Env:HORSCHAMP_ONLY_PID -ErrorAction SilentlyContinue }

    $proc = Start-Process -FilePath $exe -PassThru
    $hwnd = [IntPtr]::Zero
    $deadline = (Get-Date).AddSeconds(6)
    while ((Get-Date) -lt $deadline) {
        $hwnd = [HcCaptureApi]::FindWindow('HorsChampMainWindow', $null)
        if ($hwnd -ne [IntPtr]::Zero -and [HcCaptureApi]::IsWindowVisible($hwnd)) { break }
        Start-Sleep -Milliseconds 40
    }
    if ($hwnd -eq [IntPtr]::Zero) { throw 'Fenetre Hors-champ introuvable.' }
    [void][HcCaptureApi]::ShowWindow($hwnd, 9)
    [void][HcCaptureApi]::SetForegroundWindow($hwnd)
    [void][HcCaptureApi]::BringWindowToTop($hwnd)
    Start-Sleep -Milliseconds 1500

    # Option de revue visuelle : simuler des Tab pour photographier le focus.
    if ($Tabs -gt 0) {
        for ($i = 0; $i -lt $Tabs; $i++) {
            [void][HcCaptureApi]::PostMessage($hwnd, 0x0100, [IntPtr]0x09, [IntPtr]1)
            [void][HcCaptureApi]::PostMessage($hwnd, 0x0101, [IntPtr]0x09, [IntPtr]0xC0000001)
            Start-Sleep -Milliseconds 90
        }
        Start-Sleep -Milliseconds 250
    }

    $rect = New-Object HcCaptureApi+RECT
    if (-not [HcCaptureApi]::GetWindowRect($hwnd, [ref]$rect)) { throw 'GetWindowRect a echoue.' }
    $width = $rect.Right - $rect.Left
    $height = $rect.Bottom - $rect.Top
    $bitmap = New-Object System.Drawing.Bitmap($width, $height)
    $graphics = [System.Drawing.Graphics]::FromImage($bitmap)
    try {
        $graphics.CopyFromScreen($rect.Left, $rect.Top, 0, 0, (New-Object System.Drawing.Size($width, $height)))
    } finally {
        $graphics.Dispose()
    }
    $outputPath = [IO.Path]::GetFullPath($Output)
    $dir = Split-Path -Parent $outputPath
    if ($dir -and -not (Test-Path -LiteralPath $dir)) { New-Item -ItemType Directory -Force -Path $dir | Out-Null }
    $bitmap.Save($outputPath, [System.Drawing.Imaging.ImageFormat]::Png)
    $bitmap.Dispose()
    Write-Output ("Capture : {0} ({1}x{2})" -f $outputPath, $width, $height)

    [void][HcCaptureApi]::PostMessage($hwnd, 0x0010, [IntPtr]::Zero, [IntPtr]::Zero)
    if (-not $proc.WaitForExit(3000)) {
        Write-Output 'Fermeture : la fenetre n a pas repondu a WM_CLOSE dans les 3 s, arret force.'
        try { $proc.Kill() } catch {}
    } else {
        Write-Output ("Fermeture : code {0}" -f $proc.ExitCode)
    }
} finally {
    if ($null -eq $oldTheme) { Remove-Item Env:HORSCHAMP_THEME -ErrorAction SilentlyContinue } else { $env:HORSCHAMP_THEME = $oldTheme }
    if ($null -eq $oldAccent) { Remove-Item Env:HORSCHAMP_ACCENT -ErrorAction SilentlyContinue } else { $env:HORSCHAMP_ACCENT = $oldAccent }
    if ($null -eq $oldPid) { Remove-Item Env:HORSCHAMP_ONLY_PID -ErrorAction SilentlyContinue } else { $env:HORSCHAMP_ONLY_PID = $oldPid }
}
