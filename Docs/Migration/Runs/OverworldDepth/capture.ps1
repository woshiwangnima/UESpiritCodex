$root = 'Z:\SCDepthValidation'
$exe = 'Z:\Epic Games\UE_5.9\Engine\Binaries\Win64\UnrealEditor.exe'
$p = Start-Process $exe -ArgumentList "$root\UESpiritCodex.uproject /Game/SpiritCodex/World/Maps/L_Prologue -game -windowed -ResX=960 -ResY=540 -nosplash -NoLiveCoding -log=DepthGame.log" -PassThru
Add-Type -TypeDefinition 'using System; using System.Runtime.InteropServices; public class DepthKey { [DllImport("user32.dll")] public static extern bool SetForegroundWindow(IntPtr h); [DllImport("user32.dll")] public static extern void keybd_event(byte k, byte s, uint f, UIntPtr e); [DllImport("user32.dll")] public static extern IntPtr GetForegroundWindow(); }'
function Key($k,$ms) { [DepthKey]::keybd_event($k,0,0,0); Start-Sleep -Milliseconds $ms; [DepthKey]::keybd_event($k,0,2,0) }
try {
 Start-Sleep -Seconds 18
 $p.Refresh(); if (!$p.MainWindowHandle) { throw 'No player window' }
 [DepthKey]::SetForegroundWindow($p.MainWindowHandle); Start-Sleep -Seconds 1
 if ([DepthKey]::GetForegroundWindow() -ne $p.MainWindowHandle) {throw 'Player window not focused'}
 Key 120 100; Start-Sleep -Seconds 2; Key 68 2000; Start-Sleep -Seconds 1; Key 120 100; Start-Sleep -Seconds 3
} finally { if (!$p.HasExited) { $p.CloseMainWindow(); if (!$p.WaitForExit(12000)) {$p.Kill()} } }
