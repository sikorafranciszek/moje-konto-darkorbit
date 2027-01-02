param([int]$id)
$code = @'
using System;using System.Text;using System.Collections.Generic;using System.Runtime.InteropServices;
public class T1{delegate bool E(IntPtr h,IntPtr l);[DllImport("user32.dll")]static extern bool EnumWindows(E e,IntPtr l);[DllImport("user32.dll")]static extern IntPtr GetWindow(IntPtr h,uint c);[DllImport("user32.dll")]static extern uint GetWindowThreadProcessId(IntPtr h,out uint p);[DllImport("user32.dll")]static extern bool IsWindowVisible(IntPtr h);[DllImport("user32.dll",CharSet=CharSet.Unicode)]static extern int GetClassName(IntPtr h,StringBuilder s,int n);[DllImport("user32.dll")]static extern bool GetWindowRect(IntPtr h,out R r);[DllImport("user32.dll")]static extern uint GetDpiForWindow(IntPtr h);[DllImport("user32.dll")]static extern bool SetProcessDpiAwarenessContext(IntPtr c);struct R{public int a,b,c,d;}
static void Walk(IntPtr h,int n,List<string> o){for(;h!=IntPtr.Zero;h=GetWindow(h,2)){var s=new StringBuilder(99);GetClassName(h,s,99);R r;GetWindowRect(h,out r);o.Add(new string(' ',n*2)+s+" "+r.a+","+r.b+" "+(r.c-r.a)+"x"+(r.d-r.b)+(IsWindowVisible(h)?"":" hidden")+" dpi "+GetDpiForWindow(h)+" #"+h);Walk(GetWindow(h,5),n+1,o);}}
public static List<string> S(uint id){SetProcessDpiAwarenessContext((IntPtr)(-4));var o=new List<string>();EnumWindows((h,l)=>{uint p;GetWindowThreadProcessId(h,out p);if(p==id&&IsWindowVisible(h)){R r;GetWindowRect(h,out r);o.Add("TOP "+r.a+","+r.b+" "+(r.c-r.a)+"x"+(r.d-r.b));Walk(GetWindow(h,5),1,o);}return true;},IntPtr.Zero);return o;}}
'@
# Compiled once, that alone takes ten seconds on a slow computer. With changed code it's another file.
$dll = Join-Path $env:TEMP ('mydo-tree-' + $code.GetHashCode() + '.dll')
if (-not (Test-Path $dll)) { Add-Type -TypeDefinition $code -OutputAssembly "$dll.$PID.dll" -OutputType Library; Move-Item "$dll.$PID.dll" $dll -ErrorAction SilentlyContinue }
Add-Type -Path $dll
if ($id) { [T1]::S([uint32]$id) }
