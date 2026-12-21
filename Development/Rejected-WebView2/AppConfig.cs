using System;
using System.Collections.Generic;
using System.IO;
using System.Linq;
using System.Web.Script.Serialization;

namespace IEReborn
{
    public class ProfileConfig
    {
        public string Name = "Default";
        public string Homepage = "https://www.bing.com/";
        public string SearchUrl = "https://www.bing.com/search?q={0}";
        public string ThemeId = "classic-ie11";
        public List<string> Favorites = new List<string> { "https://www.bing.com/", "https://www.microsoft.com/" };
        public List<string> PinnedExtensions = new List<string>();
        public string DownloadsPath = "";
        public bool AskWhereToSave = true;
    }

    public class AppConfigStore
    {
        readonly string root;
        readonly JavaScriptSerializer js = new JavaScriptSerializer();
        public AppConfigStore(string root) { this.root = root; Directory.CreateDirectory(root); }

        public string ProfilesRoot { get { return Path.Combine(root, "Profiles"); } }
        public string ExtensionsRoot { get { return Path.Combine(root, "Extensions"); } }
        public string ThemesRoot { get { return Path.Combine(root, "Themes"); } }
        public string DownloadsRoot { get { return Path.Combine(root, "Downloads"); } }

        public List<string> GetProfiles()
        {
            Directory.CreateDirectory(ProfilesRoot);
            var dirs = Directory.GetDirectories(ProfilesRoot).Select(Path.GetFileName).ToList();
            if (dirs.Count == 0) { Directory.CreateDirectory(Path.Combine(ProfilesRoot, "Default")); dirs.Add("Default"); }
            return dirs;
        }

        public ProfileConfig LoadProfile(string name)
        {
            Directory.CreateDirectory(Path.Combine(ProfilesRoot, name));
            string file = Path.Combine(ProfilesRoot, name, "profile.json");
            ProfileConfig p = File.Exists(file)
                ? js.Deserialize<ProfileConfig>(File.ReadAllText(file)) ?? new ProfileConfig()
                : new ProfileConfig();
            if (p.Favorites == null) p.Favorites = new List<string>();
            if (p.PinnedExtensions == null) p.PinnedExtensions = new List<string>();
            if (string.IsNullOrWhiteSpace(p.DownloadsPath)) p.DownloadsPath = DownloadsPath;
            return p;
        }

        public void SaveProfile(string name, ProfileConfig p)
        {
            Directory.CreateDirectory(Path.Combine(ProfilesRoot, name));
            File.WriteAllText(Path.Combine(ProfilesRoot, name, "profile.json"), js.Serialize(p));
        }

        public string DownloadsJsonFile { get { return Path.Combine(root, "downloads.json"); } }
        public string ThemesJsonFile { get { return Path.Combine(root, "themes.json"); } }
    }
}
