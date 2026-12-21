using System;
using System.Drawing;
using System.IO;
using System.Runtime.InteropServices;

namespace IEReborn
{
    public class WindowsProfileInfo
    {
        public string DisplayName;
        public string AccountName;
        public bool IsLocalAccount = true;
        public Image Picture;
        public string Source;
    }

    public static class WindowsProfile
    {
        [DllImport("secur32.dll", CharSet = CharSet.Unicode, SetLastError = true)]
        static extern int GetUserNameEx(int format, System.Text.StringBuilder buffer, ref int size);

        public static WindowsProfileInfo Detect()
        {
            var result = new WindowsProfileInfo {
                DisplayName = Environment.UserName,
                AccountName = Environment.UserName,
                Source = "Windows local identity (Environment.UserName)"
            };
            try {
                var sb = new System.Text.StringBuilder(512); int size = sb.Capacity;
                if (GetUserNameEx(2, sb, ref size) > 0) result.DisplayName = sb.ToString(); // NameDisplay
                sb.Clear(); size = sb.Capacity;
                if (GetUserNameEx(3, sb, ref size) > 0) result.AccountName = sb.ToString(); // NameSamCompatible
            } catch { }

            string localAppData = Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData);
            string tile = Path.Combine(localAppData, "Microsoft", "Windows", "AccountPictures");
            if (Directory.Exists(tile)) {
                foreach (var f in Directory.GetFiles(tile, "*.png", SearchOption.AllDirectories)) {
                    try { result.Picture = Image.FromFile(f); result.Source = "Windows account picture cache"; break; } catch { }
                }
            }
            if (result.Picture == null) {
                string fallback = Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.ApplicationData),
                    "Microsoft", "Windows", "AccountPictures", "Default", "AccountPicture.png");
                if (File.Exists(fallback)) { try { result.Picture = Image.FromFile(fallback); result.Source = "Windows default account picture"; } catch { } }
            }
            return result;
        }
    }
}
