# Makes the screen of the test Windows as large as a usual one: screen.ps1 <width> <height>
param([int]$width, [int]$height)
Add-Type @'
using System; using System.Runtime.InteropServices;
public static class Screen1 {
    [StructLayout(LayoutKind.Sequential, CharSet = CharSet.Unicode)] public struct Mode {
        [MarshalAs(UnmanagedType.ByValTStr, SizeConst = 32)] public string device; public short spec, driver, size, extra; public int fields, x, y, orientation, output;
        public short color, duplex, yres, tt, collate; [MarshalAs(UnmanagedType.ByValTStr, SizeConst = 32)] public string form; public short logPixels;
        public int bits, width, height, flags, frequency, a, b, c, d, e, f, g, h; }
    [DllImport("user32.dll", CharSet = CharSet.Unicode)] static extern bool EnumDisplaySettingsW(string d, int n, ref Mode m);
    [DllImport("user32.dll", CharSet = CharSet.Unicode)] static extern int ChangeDisplaySettingsW(ref Mode m, int flags);
    public static string Set(int w, int h) { Mode m = new Mode(); m.size = (short) Marshal.SizeOf(typeof(Mode));
        if (!EnumDisplaySettingsW(null, -1, ref m)) return "no screen"; if (m.width == w && m.height == h) return "is " + w + "x" + h + " at " + m.frequency + " Hz";
        m.width = w; m.height = h; m.fields = 0x180000; int r = ChangeDisplaySettingsW(ref m, 1); return (r == 0 ? "set to " : "not set (" + r + ") to ") + w + "x" + h; } }
'@
[Screen1]::Set($width, $height)
