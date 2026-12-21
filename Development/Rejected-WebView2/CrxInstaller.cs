using System;
using System.Diagnostics;
using System.IO;
using System.Text;

namespace IEReborn
{
    // Validates CRX headers and unpacks the ZIP payload using Windows' tar.exe.
    // Signature validity is not asserted here; Chromium validates extension manifests
    // and the WebView2 profile rejects invalid/unsupported extensions.
    public static class CrxInstaller
    {
        public static string Unpack(string crxPath, string root)
        {
            byte[] head = new byte[12];
            using (var fs = File.OpenRead(crxPath)) {
                if (fs.Read(head, 0, 12) != 12) throw new InvalidDataException("File is too short to be a CRX package.");
                string magic = Encoding.ASCII.GetString(head, 0, 4);
                if (magic != "Cr24") throw new InvalidDataException("Not a CRX file (missing Cr24 magic).");
                int version = BitConverter.ToInt32(head, 4);
                if (version != 2 && version != 3) throw new InvalidDataException("Unsupported CRX version: " + version);
                int keyLen = BitConverter.ToInt32(head, 8);
                fs.Position = 12;
                byte[] sig = new byte[8]; fs.Read(sig, 0, 8);
                int sigLen = BitConverter.ToInt32(sig, 0);
                int header = 16 + keyLen + sigLen;
                fs.Position = header;
                string name = Path.GetFileNameWithoutExtension(crxPath);
                string dest = Path.Combine(root, name);
                string zip = Path.Combine(Path.GetTempPath(), "ierb-" + Guid.NewGuid().ToString("N") + ".zip");
                try {
                    using (var outFs = File.Create(zip)) fs.CopyTo(outFs);
                    if (Directory.Exists(dest)) Directory.Delete(dest, true);
                    Directory.CreateDirectory(dest);
                    var psi = new ProcessStartInfo("tar.exe", "-xf \"" + zip + "\" -C \"" + dest + "\"") { UseShellExecute = false, RedirectStandardError = true };
                    var p = Process.Start(psi); string err = p.StandardError.ReadToEnd(); p.WaitForExit();
                    if (p.ExitCode != 0) throw new InvalidDataException("ZIP payload extraction failed: " + err);
                    return dest;
                } finally { try { File.Delete(zip); } catch { } }
            }
        }
    }
}
