# Moves the inner drawing windows of pages: nudge.ps1 <pid> <x> <y>. 0 0 is where they belong.
param([int]$id,[int]$x,[int]$y)
Add-Type @'
using System;using System.Text;using System.Collections.Generic;using System.Runtime.InteropServices;
public class N1{delegate bool E(IntPtr h,IntPtr l);[DllImport("user32.dll")]static extern bool EnumWindows(E e,IntPtr l);[DllImport("user32.dll")]static extern bool EnumChildWindows(IntPtr p,E e,IntPtr l);[DllImport("user32.dll")]static extern uint GetWindowThreadProcessId(IntPtr h,out uint p);[DllImport("user32.dll",CharSet=CharSet.Unicode)]static extern int GetClassName(IntPtr h,StringBuilder s,int n);[DllImport("user32.dll")]static extern bool SetWindowPos(IntPtr h,IntPtr a,int x,int y,int w,int c,uint f);
public static List<string> S(uint id,int x,int y){var o=new List<string>();EnumWindows((h,l)=>{uint p;GetWindowThreadProcessId(h,out p);if(p==id)EnumChildWindows(h,(c,m)=>{var s=new StringBuilder(99);GetClassName(c,s,99);if(s.ToString()=="Intermediate D3D Window")o.Add("moved "+SetWindowPos(c,IntPtr.Zero,x,y,0,0,0x4015));return true;},IntPtr.Zero);return true;},IntPtr.Zero);return o;}}
'@
[N1]::S([uint32]$id,$x,$y)
