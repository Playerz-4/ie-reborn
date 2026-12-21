using System;
using System.Collections.Generic;
using System.Drawing;
using System.IO;
using System.Web.Script.Serialization;

namespace IEReborn
{
    public class ThemeDefinition
    {
        public string id;
        public string name;
        public string author;
        public string description;
        public Dictionary<string, string> colors = new Dictionary<string, string>();
        public string toolbarImage;
        public string newTabImage;
        public bool isDark;
    }

    // Converts supported Chrome/Chromium theme manifest fields to IE Reborn native colors.
    public static class ThemeEngine
    {
        static readonly JavaScriptSerializer js = new JavaScriptSerializer();

        public static ThemeDefinition Classic()
        {
            return new ThemeDefinition {
                id = "classic-ie11", name = "Internet Explorer 11 (classic)", author = "Microsoft",
                colors = new Dictionary<string, string> {
                    {"frame","#f0f0f0"}, {"toolbar","#f0f0f0"}, {"tabInactive","#dadbdc"},
                    {"tabActive","#f0f0f0"}, {"addressBar","#ffffff"}, {"accent","#0078d7"},
                    {"text","#000000"}, {"menu","#ffffff"}, {"favoritesBar","#f0f0f0"}
                }
            };
        }

        public static ThemeDefinition FromChromeTheme(string manifestPath, string themeFolder)
        {
            string json = File.ReadAllText(manifestPath);
            var obj = js.Deserialize<Dictionary<string, object>>(json);
            var t = new ThemeDefinition { id = "crx-" + Path.GetFileName(themeFolder), name = "Imported theme", colors = new Dictionary<string, string>() };
            if (obj.ContainsKey("name")) t.name = Convert.ToString(obj["name"]);
            if (obj.ContainsKey("author")) t.author = Convert.ToString(obj["author"]);
            if (obj.ContainsKey("description")) t.description = Convert.ToString(obj["description"]);
            if (obj.ContainsKey("theme")) {
                var th = obj["theme"] as Dictionary<string, object>;
                if (th != null) {
                    if (th.ContainsKey("colors")) {
                        var c = th["colors"] as Dictionary<string, object>;
                        if (c != null) foreach(var kv in c) {
                            string v = Convert.ToString(kv.Value);
                            if (v.StartsWith("#") && v.Length >= 7) {
                                string key = kv.Key;
                                if (key == "toolbar") t.colors["toolbar"] = v;
                                else if (key == "frame") t.colors["frame"] = v;
                                else if (key == "tab_background_text") t.colors["text"] = v;
                                else if (key == "accent_color") t.colors["accent"] = v;
                                else t.colors[key] = v;
                            }
                        }
                    }
                    if (th.ContainsKey("images")) {
                        var im = th["images"] as Dictionary<string, object>;
                        if (im != null) {
                            if (im.ContainsKey("theme_toolbar")) t.toolbarImage = Path.Combine(themeFolder, Convert.ToString(im["theme_toolbar"]));
                            if (im.ContainsKey("theme_ntp_background")) t.newTabImage = Path.Combine(themeFolder, Convert.ToString(im["theme_ntp_background"]));
                        }
                    }
                }
            }
            string dark = t.colors.ContainsKey("text") ? t.colors["text"] : "#000000";
            t.isDark = IsDark(dark);
            if (!t.colors.ContainsKey("tabActive")) t.colors["tabActive"] = t.colors.ContainsKey("toolbar") ? t.colors["toolbar"] : "#f0f0f0";
            if (!t.colors.ContainsKey("tabInactive")) t.colors["tabInactive"] = t.isDark ? "#2b2b2b" : "#dadbdc";
            if (!t.colors.ContainsKey("addressBar")) t.colors["addressBar"] = t.isDark ? "#1f1f1f" : "#ffffff";
            if (!t.colors.ContainsKey("menu")) t.colors["menu"] = t.isDark ? "#2b2b2b" : "#ffffff";
            if (!t.colors.ContainsKey("favoritesBar")) t.colors["favoritesBar"] = t.colors.ContainsKey("toolbar") ? t.colors["toolbar"] : "#f0f0f0";
            if (!t.colors.ContainsKey("frame")) t.colors["frame"] = t.colors.ContainsKey("toolbar") ? t.colors["toolbar"] : "#f0f0f0";
            return t;
        }

        public static Color Parse(string hex, Color fallback)
        {
            try { return ColorTranslator.FromHtml(hex); } catch { return fallback; }
        }

        static bool IsDark(string hex)
        {
            Color c = Parse(hex, Color.Black);
            return (c.R * 299 + c.G * 587 + c.B * 114) / 1000 < 100;
        }

        public static void Save(ThemeDefinition t, string file) { File.WriteAllText(file, js.Serialize(t)); }
        public static ThemeDefinition Load(string file) { return js.Deserialize<ThemeDefinition>(File.ReadAllText(file)); }
    }
}
