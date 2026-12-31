param([int]$id)
Add-Type @'
using System;using System.Runtime.InteropServices;
public class F1{[StructLayout(LayoutKind.Sequential)]public struct R{public int a,b,c,d;}[StructLayout(LayoutKind.Sequential)]public struct P{public int x,y;}[StructLayout(LayoutKind.Sequential)]public struct M{public int n;public R all,work;public int f;}
[DllImport("user32.dll")]static extern bool GetWindowRect(IntPtr h,out R r);[DllImport("user32.dll")]static extern bool GetClientRect(IntPtr h,out R r);[DllImport("user32.dll")]static extern bool ClientToScreen(IntPtr h,ref P p);[DllImport("user32.dll")]static extern bool IsZoomed(IntPtr h);[DllImport("user32.dll")]static extern bool IsIconic(IntPtr h);[DllImport("user32.dll")]static extern IntPtr MonitorFromWindow(IntPtr h,uint f);[DllImport("user32.dll")]static extern bool GetMonitorInfo(IntPtr m,ref M i);[DllImport("user32.dll")]static extern bool SetProcessDpiAwarenessContext(IntPtr c);
public static string S(IntPtr h){SetProcessDpiAwarenessContext((IntPtr)(-4));if(IsIconic(h))return "minimized";R w,c;GetWindowRect(h,out w);GetClientRect(h,out c);P p=new P();ClientToScreen(h,ref p);M m=new M();m.n=Marshal.SizeOf(typeof(M));GetMonitorInfo(MonitorFromWindow(h,2),ref m);
return IsZoomed(h)?"maximized "+c.c+"x"+c.d+" out "+(Math.Abs(p.y-m.work.b)+Math.Abs(p.x-m.work.a)+Math.Abs(p.x+c.c-m.work.c)+Math.Abs(p.y+c.d-m.work.d)):"normal top "+(p.y-w.b)+" size "+c.c+"x"+c.d;}}
'@
[F1]::S((Get-Process -Id $id).MainWindowHandle)
