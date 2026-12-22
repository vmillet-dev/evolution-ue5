# Compares two captures of the same size pixel by pixel: how many differ, by how much and where. Exit code 1 above the tolerance.
#   .\Tools\CompareImages.ps1 Saved\UI\fr-1080-interface\PauseA.png Saved\UI\fr-1080-interface\PauseB.png -Tolerance 2
param([Parameter(Mandatory)] [string]$A, [Parameter(Mandatory)] [string]$B, [int]$Tolerance = 0, [string]$Out = "")
$ErrorActionPreference = "Stop"
Add-Type -AssemblyName System.Drawing
if (-not ("EvoImages" -as [type])) {
    Add-Type -ReferencedAssemblies System.Drawing -TypeDefinition @'
using System; using System.Drawing; using System.Drawing.Imaging; using System.Runtime.InteropServices;
public static class EvoImages {
    static byte[] Read(string path, out int w, out int h) {
        using (var map = new Bitmap(path)) {
            w = map.Width; h = map.Height;
            var data = map.LockBits(new Rectangle(0, 0, w, h), ImageLockMode.ReadOnly, PixelFormat.Format32bppArgb);
            var bytes = new byte[w * h * 4]; Marshal.Copy(data.Scan0, bytes, 0, bytes.Length); map.UnlockBits(data); return bytes;
        }
    }
    // { pixels above the tolerance, pixels that differ at all, largest difference, left, top, right, bottom }
    public static int[] Compare(string a, string b, int tolerance, string output) {
        int w, h, w2, h2; var A = Read(a, out w, out h); var B = Read(b, out w2, out h2);
        if (w != w2 || h != h2) throw new Exception("Different sizes");
        int above = 0, any = 0, most = 0, l = w, t = h, r = -1, d = -1; var diff = output.Length > 0 ? new byte[A.Length] : null;
        for (int i = 0; i < A.Length; i += 4) {
            int m = Math.Max(Math.Abs(A[i] - B[i]), Math.Max(Math.Abs(A[i + 1] - B[i + 1]), Math.Abs(A[i + 2] - B[i + 2])));
            if (diff != null) { byte v = (byte)Math.Min(255, m * 16); diff[i] = diff[i + 1] = diff[i + 2] = v; diff[i + 3] = 255; }
            if (m == 0) continue;
            any++; most = Math.Max(most, m);
            if (m <= tolerance) continue;
            above++; int x = i / 4 % w, y = i / 4 / w; l = Math.Min(l, x); r = Math.Max(r, x); t = Math.Min(t, y); d = Math.Max(d, y);
        }
        if (diff != null) using (var map = new Bitmap(w, h, PixelFormat.Format32bppArgb)) {
            var data = map.LockBits(new Rectangle(0, 0, w, h), ImageLockMode.WriteOnly, PixelFormat.Format32bppArgb);
            Marshal.Copy(diff, 0, data.Scan0, diff.Length); map.UnlockBits(data); map.Save(output, ImageFormat.Png);
        }
        return new[] { above, any, most, l, t, r, d, w * h };
    }
}
'@
}
$r = [EvoImages]::Compare((Resolve-Path $A).Path, (Resolve-Path $B).Path, $Tolerance, $(if ($Out) { [IO.Path]::GetFullPath((Join-Path (Get-Location) $Out)) } else { "" }))
"{0} pixels differ ({1:P3}), {2} by more than {3}, at most {4}{5}" -f $r[1], ($r[1] / $r[7]), $r[0], $Tolerance, $r[2], $(if ($r[0]) { ", in ($($r[3]),$($r[4]))-($($r[5]),$($r[6]))" })
exit $(if ($r[0]) { 1 } else { 0 })
