using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.Drawing;
using System.IO;
using System.Linq;
using System.Text;
using System.Threading.Tasks;
using System.Web.Script.Serialization;
using System.Windows.Forms;
using Microsoft.Web.WebView2.Core;
using Microsoft.Web.WebView2.WinForms;

namespace IEReborn
{
    class BrowserTab
    {
        public TabPage Page;
        public WebView2 View;
        public string PageKind = "web"; // web, downloads, addons, settings, themes, profile, newtab
        public string Url = "";
    }

    class DownloadItem
    {
        public string Id = Guid.NewGuid().ToString("N");
        public string Name = "", Path = "", Uri = "", Status = "Starting", Type = "";
        public long Received, Total;
        public string Date = DateTime.Now.ToString("g");
        public CoreWebView2DownloadOperation Operation;
        public bool Active = true;
    }

    class ExtensionInfo
    {
        public string Id, Name, Folder, Permissions = "", IconPath = "", ActionUrl = "", OptionsUrl = "";
        public bool Enabled, Pinned;
    }

    public partial class MainForm : Form
    {
        readonly JavaScriptSerializer js = new JavaScriptSerializer();
        readonly AppConfigStore store;
        readonly string appRoot, uiRoot;
        string profileName = "Default";
        ProfileConfig settings;
        CoreWebView2Environment env;
        WindowsProfileInfo winProfile;
        ThemeDefinition theme;
        readonly List<BrowserTab> tabs = new List<BrowserTab>();
        readonly List<DownloadItem> downloads = new List<DownloadItem>();
        readonly Dictionary<string, ExtensionInfo> extensions = new Dictionary<string, ExtensionInfo>();
        readonly List<ThemeDefinition> themes = new List<ThemeDefinition>();

        MenuStrip menuBar;
        ToolStrip toolBar, addressBar, favoritesBar, pinnedBar;
        ToolStripTextBox address;
        ToolStripComboBox favorites;
        ToolStripStatusLabel statusText, statusProgress;
        TabControl tabControl;
        ToolStripDropDownButton addonsButton, profileButton;
        ToolStripButton backBtn, forwardBtn, refreshBtn, stopBtn, homeBtn, downloadsBtn;
        bool navigating;
        intTheme pendingTheme;

        class intTheme { public ThemeDefinition Theme; }

        public MainForm(string root, string profile)
        {
            appRoot = root;
            uiRoot = Path.Combine(AppDomain.CurrentDomain.BaseDirectory, "ui");
            store = new AppConfigStore(appRoot);
            profileName = string.IsNullOrWhiteSpace(profile) ? "Default" : profile;
            settings = store.LoadProfile(profileName);
            winProfile = WindowsProfile.Detect();
            theme = ThemeEngine.Classic();
            LoadThemes();
            LoadDownloads();
            LoadExtensionRegistry();
            BuildUi();
            ApplyTheme();
            InitializeAsync();
        }

        void BuildUi()
        {
            Text = "Internet Explorer Reborn";
            Width = 1200; Height = 780;
            StartPosition = FormStartPosition.CenterScreen;
            try { Icon = Icon.ExtractAssociatedIcon(Path.Combine(AppDomain.CurrentDomain.BaseDirectory, "iexplore.exe")); } catch { }
            MinimumSize = new Size(750, 480);

            menuBar = new MenuStrip { Dock = DockStyle.Top };
            AddMenu("File", newToolStripMenuItem("New tab", Keys.Control | Keys.T, (s, e) => NewTab(settings.Homepage)));
            AddMenu("View", newToolStripMenuItem("Downloads", Keys.Control | Keys.J, (s, e) => OpenDownloadsTab()));
            AddMenu("Tools", newToolStripMenuItem("Manage add-ons", Keys.None, (s, e) => OpenAddonsTab()),
                newToolStripMenuItem("Internet Options", Keys.None, (s, e) => OpenSettingsTab()),
                newToolStripMenuItem("Developer Tools", Keys.F12, (s, e) => OpenDevTools()));
            AddMenu("Help", newToolStripMenuItem("About Internet Explorer Reborn", Keys.None, (s, e) =>
                MessageBox.Show(this, "Chromium-hosted IE-style shell. See Development/docs/LIMITATIONS.md.", "About", MessageBoxButtons.OK, MessageBoxIcon.Information)));
            Controls.Add(menuBar); MainMenuStrip = menuBar;

            toolBar = new ToolStrip { Dock = DockStyle.Top, GripStyle = ToolStripGripStyle.Hidden, Padding = new Padding(4, 2, 0, 2) };
            backBtn = ToolButton("Back", "←", (s, e) => { var t = Current(); if (t?.View?.CoreWebView2 != null) t.View.GoBack(); });
            forwardBtn = ToolButton("Forward", "→", (s, e) => { var t = Current(); if (t?.View?.CoreWebView2 != null) t.View.GoForward(); });
            refreshBtn = ToolButton("Refresh", "⟳", (s, e) => { var t = Current(); if (t?.View?.CoreWebView2 != null) t.View.Reload(); });
            stopBtn = ToolButton("Stop", "✕", (s, e) => { var t = Current(); if (t?.View?.CoreWebView2 != null) t.View.Stop(); });
            homeBtn = ToolButton("Home", "⌂", (s, e) => Navigate(settings.Homepage));
            downloadsBtn = ToolButton("Downloads", "⇩", (s, e) => OpenDownloadsTab());
            addonsButton = new ToolStripDropDownButton("Add-ons", Properties.Resources.AddonsIcon) { AutoSize = true };
            addonsButton.DropDownOpening += (s, e) => BuildAddonsMenu();
            toolBar.Items.AddRange(new ToolStripItem[] { backBtn, forwardBtn, refreshBtn, stopBtn, homeBtn, downloadsBtn, new ToolStripSeparator(), addonsButton });
            pinnedBar = new ToolStrip { Dock = DockStyle.Top, GripStyle = ToolStripGripStyle.Hidden, Visible = false };
            toolBar.Items.Add(new ToolStripSeparator());
            profileButton = new ToolStripDropDownButton("Profile") { AutoSize = true };
            profileButton.DropDownOpening += (s, e) => BuildProfileMenu();
            toolBar.Items.Add(profileButton);
            Controls.Add(toolBar); Controls.Add(pinnedBar);

            addressBar = new ToolStrip { Dock = DockStyle.Top, GripStyle = ToolStripGripStyle.Hidden };
            addressBar.Items.Add("Address");
            address = new ToolStripTextBox { AutoSize = false, Width = Math.Max(420, Screen.PrimaryScreen.WorkingArea.Width - 430) };
            address.KeyDown += (s, e) => { if (e.KeyCode == Keys.Enter) { e.Handled = true; NavigateInput(address.Text); } };
            addressBar.Items.Add(address);
            addressBar.Items.Add(ToolButton("Go", "Go", (s, e) => NavigateInput(address.Text)));
            addressBar.Items.Add(ToolButton("Search", "Search", (s, e) => Search(address.Text)));
            Controls.Add(addressBar);

            favoritesBar = new ToolStrip { Dock = DockStyle.Top, GripStyle = ToolStripGripStyle.Hidden };
            favoritesBar.Items.Add("Favorites");
            favorites = new ToolStripComboBox { DropDownStyle = ComboBoxStyle.DropDownList, Width = 260 };
            favorites.SelectedIndexChanged += (s, e) => {
                if (favorites.SelectedIndex >= 0 && favorites.SelectedIndex < settings.Favorites.Count) Navigate(settings.Favorites[favorites.SelectedIndex]);
            };
            favoritesBar.Items.Add(favorites);
            favoritesBar.Items.Add(ToolButton("Add current page", "+", (s, e) => AddFavorite()));
            RefreshFavorites();
            Controls.Add(favoritesBar);

            tabControl = new TabControl { Dock = DockStyle.Fill };
            tabControl.SelectedIndexChanged += (s, e) => { UpdateAddress(); UpdateButtons(); };
            Controls.Add(tabControl);

            var status = new StatusStrip { Dock = DockStyle.Bottom };
            statusText = new ToolStripStatusLabel("Ready") { Spring = true, TextAlign = ContentAlignment.MiddleLeft };
            statusProgress = new ToolStripStatusLabel("");
            status.Items.AddRange(new ToolStripItem[] { statusText, statusProgress, new ToolStripStatusLabel("Chromium / WebView2  ·  Protected Mode") });
            Controls.Add(status);
            NewTab(settings.Homepage);
        }

        ToolStripMenuItem newToolStripMenuItem(string text, Keys keys, EventHandler click)
        {
            var m = new ToolStripMenuItem(text, null, click); m.ShortcutKeys = keys; return m;
        }
        void AddMenu(string title, params ToolStripMenuItem[] items)
        {
            var m = new ToolStripMenuItem(title); m.DropDownItems.AddRange(items); menuBar.Items.Add(m);
        }
        ToolStripButton ToolButton(string name, string text, EventHandler click)
        {
            var b = new ToolStripButton(text, null, click) { ToolTipText = name, AutoSize = true }; return b;
        }

        async void InitializeAsync()
        {
            try {
                var opts = new CoreWebView2EnvironmentOptions { AreBrowserExtensionsEnabled = true };
                string userData = Path.Combine(store.ProfilesRoot, profileName, "UserData");
                env = await CoreWebView2Environment.CreateAsync(null, userData, opts);
                foreach (var t in tabs) await InitTab(t);
                statusText.Text = "Chromium " + env.BrowserVersion + " · profile: " + profileName;
                RefreshAddonsUi(); RefreshPinned();
            } catch (Exception ex) {
                MessageBox.Show(this, "WebView2 initialization failed: " + ex.Message, "IE Reborn", MessageBoxButtons.OK, MessageBoxIcon.Error);
                statusText.Text = "WebView2 unavailable: " + ex.Message;
            }
        }

        async Task InitTab(BrowserTab t)
        {
            if (t.View == null || t.View.CoreWebView2 != null) return;
            try {
                var cwv = await t.View.EnsureCoreWebView2Async(env);
                cwv.SetVirtualHostNameToFolderMapping("ierb.local", uiRoot, CoreWebView2HostResourceAccessKind.DenyCors);
                cwv.NavigationCompleted += (s, e) => {
                    if (e.IsSuccess) statusText.Text = "Done · " + (cwv.DocumentTitle ?? t.Page.Text);
                    UpdateButtons(); UpdateAddress();
                };
                cwv.DocumentTitleChanged += (s, e) => { t.Page.Text = Shorten(cwv.DocumentTitle, 34); if (t == Current()) Text = cwv.DocumentTitle + " - Internet Explorer Reborn"; };
                cwv.NewWindowRequested += (s, e) => { e.Handled = true; NewTab(e.Uri); };
                cwv.DownloadStarting += Cwv_DownloadStarting;
                cwv.WebMessageReceived += (s, e) => HandlePageMessage(t, e.WebMessageAsJson);
                if (t.PageKind == "web") cwv.Navigate(t.Url);
                else NavigateInternal(t);
                SendPageState(t);
            } catch (Exception ex) { statusText.Text = "Tab init failed: " + ex.Message; }
        }

        void Cwv_DownloadStarting(object sender, CoreWebView2DownloadStartingEventArgs e)
        {
            var op = e.DownloadOperation;
            string name = Path.GetFileName(e.ResultFilePath);
            string path = Path.Combine(settings.DownloadsPath, name);
            e.ResultFilePath = path;
            e.Handled = true; // use IE-style downloads tab instead of default bubble
            var d = new DownloadItem { Name = name, Path = path, Uri = op.Uri, Status = op.State.ToString(), Type = FileType(name), Operation = op, Total = op.TotalBytesToReceive };
            downloads.Insert(0, d);
            op.BytesReceivedChanged += (s2, e2) => { d.Received = op.BytesReceived; d.Total = op.TotalBytesToReceive; d.Status = op.State.ToString(); UpdateDownloadUi(); };
            op.StateChanged += (s2, e2) => {
                d.Status = op.State.ToString(); d.Received = op.BytesReceived; d.Total = op.TotalBytesToReceive;
                d.Active = op.State == CoreWebView2DownloadState.InProgress || op.State == CoreWebView2DownloadState.Interrupted;
                if (!d.Active) SaveDownloads();
                UpdateDownloadUi();
            };
            UpdateDownloadUi();
        }

        void NewTab(string url, string kind = "web")
        {
            var page = new TabPage("New tab") { Padding = new Padding(0) };
            var view = new WebView2 { Dock = DockStyle.Fill, Margin = new Padding(0) };
            var tab = new BrowserTab { Page = page, View = view, Url = url ?? settings.Homepage, PageKind = kind };
            view.Click += (s, e) => { if (Current() == tab) UpdateAddress(); };
            page.Controls.Add(view);
            tabControl.TabPages.Add(page);
            tabs.Add(tab);
            tabControl.SelectedTab = page;
            if (env != null) { var ignored = InitTab(tab); }
            else if (kind == "web") page.Text = "New tab";
        }

        BrowserTab Current()
        {
            if (tabControl.SelectedTab == null) return null;
            return tabs.FirstOrDefault(t => t.Page == tabControl.SelectedTab);
        }

        void CloseCurrentTab()
        {
            var t = Current(); if (t == null) return;
            tabControl.TabPages.Remove(t.Page); tabs.Remove(t); t.View.Dispose();
        }

        void NavigateInput(string input)
        {
            if (string.IsNullOrWhiteSpace(input)) return;
            string s = input.Trim();
            if (s.StartsWith("ierb:", StringComparison.OrdinalIgnoreCase)) { OpenInternal(s.Substring(5)); return; }
            if (Uri.IsWellFormedUriString(s, UriKind.Absolute) || s.StartsWith("about:") || s.StartsWith("view-source:")) { Navigate(s); return; }
            if (s.Contains(".") && !s.Contains(" ")) { Navigate("https://" + s); return; }
            Search(s);
        }
        void Search(string q)
        {
            if (string.IsNullOrWhiteSpace(q)) return;
            Navigate(settings.SearchUrl.Replace("{0}", Uri.EscapeDataString(q.Trim())));
        }
        void Navigate(string url)
        {
            var t = Current(); if (t == null) return;
            t.PageKind = "web"; t.Url = string.IsNullOrWhiteSpace(url) ? settings.Homepage : url;
            if (t.View.CoreWebView2 != null) { navigating = true; t.View.CoreWebView2.Navigate(t.Url); address.Text = t.Url; statusText.Text = "Opening " + t.Url; }
            else NewTab(t.Url);
        }
        void UpdateAddress()
        {
            var t = Current(); if (t == null) return;
            if (t.View?.CoreWebView2 != null && t.PageKind == "web") address.Text = t.View.CoreWebView2.Source;
            else address.Text = "ierb:" + t.PageKind;
            Text = (t.Page.Text ?? "Internet Explorer Reborn") + " - Internet Explorer Reborn";
        }
        void UpdateButtons()
        {
            var c = Current()?.View?.CoreWebView2;
            if (backBtn != null) backBtn.Enabled = c != null && c.CanGoBack;
            if (forwardBtn != null) forwardBtn.Enabled = c != null && c.CanGoForward;
        }

        void OpenInternal(string kind)
        {
            var existing = tabs.FirstOrDefault(t => t.PageKind == kind && t != Current());
            if (existing != null) { tabControl.SelectedTab = existing.Page; }
            else NewTab("", kind);
        }
        void NavigateInternal(BrowserTab t)
        {
            if (t.View?.CoreWebView2 == null) return;
            address.Text = "ierb:" + t.PageKind;
            t.Page.Text = PageTitle(t.PageKind);
            t.View.CoreWebView2.Navigate("https://ierb.local/" + t.PageKind + ".html");
        }
        string PageTitle(string k)
        {
            switch (k) {
                case "downloads": return "Downloads";
                case "addons": return "Manage Add-ons";
                case "settings": return "Settings";
                case "themes": return "Themes";
                case "profile": return "Profile";
                default: return "New tab";
            }
        }
        void OpenDownloadsTab() { OpenInternal("downloads"); }
        void OpenAddonsTab() { OpenInternal("addons"); }
        void OpenSettingsTab() { OpenInternal("settings"); }
        void OpenDevTools()
        {
            var c = Current()?.View?.CoreWebView2;
            if (c != null) c.OpenDevToolsWindow();
            else statusText.Text = "DevTools unavailable until Chromium is initialized.";
        }

        protected override bool ProcessCmdKey(ref Message msg, Keys keyData)
        {
            if (keyData == Keys.F12 || keyData == (Keys.Control | Keys.Shift | Keys.I)) { OpenDevTools(); return true; }
            if (keyData == (Keys.Control | Keys.T)) { NewTab(settings.Homepage); return true; }
            if (keyData == (Keys.Control | Keys.W) && tabControl.TabCount > 1) { CloseCurrentTab(); return true; }
            if (keyData == (Keys.Control | Keys.J)) { OpenDownloadsTab(); return true; }
            if (keyData == (Keys.Alt | Keys.Left)) { var c = Current()?.View?.CoreWebView2; if (c != null && c.CanGoBack) c.GoBack(); return true; }
            if (keyData == (Keys.Alt | Keys.Right)) { var c = Current()?.View?.CoreWebView2; if (c != null && c.CanGoForward) c.GoForward(); return true; }
            if (keyData == Keys.F5) { var c = Current()?.View?.CoreWebView2; if (c != null) c.Reload(); return true; }
            return base.ProcessCmdKey(ref msg, keyData);
        }

        void HandlePageMessage(BrowserTab tab, string json)
        {
            try {
                var o = js.Deserialize<Dictionary<string, object>>(json);
                if (o == null) return;
                string m = o.ContainsKey("message") ? Convert.ToString(o["message"]) : "";
                object param; o.TryGetValue("param", out param);
                if (m == "saveSettings") {
                    var p = param as Dictionary<string, object>;
                    if (p != null) {
                        settings.Homepage = Convert.ToString(p["home"]); settings.SearchUrl = Convert.ToString(p["search"]);
                        settings.DownloadsPath = Convert.ToString(p["dl"]); settings.AskWhereToSave = Convert.ToBoolean(p["ask"]);
                        Directory.CreateDirectory(settings.DownloadsPath); store.SaveProfile(profileName, settings); RefreshFavorites();
                        MessageBox.Show(this, "Settings saved.", "Internet Explorer Reborn");
                    }
                }
                else if (m == "openThemes") OpenInternal("themes");
                else if (m == "addons") OpenInternal("addons");
                else if (m == "profile") OpenInternal("profile");
                else if (m == "devtools") OpenDevTools();
                else if (m == "clearDownloads") { downloads.Clear(); SaveDownloads(); UpdateDownloadUi(); }
                else if (m == "clearBrowsingData") ClearBrowsingData();
                else if (m == "newProfile") CreateProfile();
                else if (m == "switchProfile") SwitchProfile();
                else if (m == "installCrx" || m == "installTheme") InstallCrx(m == "installTheme");
                else if (m == "installFolder") InstallUnpacked();
                else if (m == "enableSelected" || m == "disableSelected") ToggleSelectedExtension(m == "enableSelected");
                else if (m == "pinSelected" || m == "unpinSelected") PinSelectedExtension(m == "pinSelected");
                else if (m == "removeSelected") RemoveSelectedExtension();
                else if (m == "openStore") Process.Start(new ProcessStartInfo("https://chromewebstore.google.com/") { UseShellExecute = true });
                else if (m == "preview" || m == "apply" || m == "remove" || m == "reset") HandleThemeMessage(m, param);
                else if (m == "openSelected" || m == "openFolder" || m == "pauseSelected" || m == "resumeSelected" || m == "cancelSelected" || m == "retrySelected" || m == "removeSelectedDownload") HandleDownloadMessage(m);
                RefreshAddonsUi(); RefreshPinned(); RefreshThemesUi(); SendPageState(tab);
            } catch (Exception ex) { statusText.Text = "UI action failed: " + ex.Message; }
        }

        void SendPageState(BrowserTab tab)
        {
            if (tab?.View?.CoreWebView2 == null) return;
            switch (tab.PageKind) {
                case "settings": tab.View.CoreWebView2.PostWebMessageAsJson(js.Serialize(new { settings = settings })); break;
                case "downloads": tab.View.CoreWebView2.PostWebMessageAsJson(js.Serialize(new { downloads = DownloadViews() })); break;
                case "addons": tab.View.CoreWebView2.PostWebMessageAsJson(js.Serialize(new { extensions = ExtensionViews() })); break;
                case "themes": tab.View.CoreWebView2.PostWebMessageAsJson(js.Serialize(new { themes = ThemeViews() })); break;
                case "profile": tab.View.CoreWebView2.PostWebMessageAsJson(js.Serialize(new { profile = ProfileView() })); break;
            }
        }
        void RefreshAddonsUi() { foreach (var t in tabs) if (t.PageKind == "addons") SendPageState(t); }
        void UpdateDownloadUi() { foreach (var t in tabs) if (t.PageKind == "downloads") SendPageState(t); BeginInvoke(new Action(() => statusProgress.Text = downloads.Count(d => d.Active) + " active")); }
        void RefreshThemesUi() { foreach (var t in tabs) if (t.PageKind == "themes") SendPageState(t); }
        object DownloadViews()
        {
            return downloads.Select(d => new {
                name = d.Name, type = d.Type, total = d.Total, received = d.Received, date = d.Date,
                status = d.Status + (d.Active && d.Total > 0 ? " (" + Math.Min(100, d.Total > 0 ? d.Received * 100 / d.Total : 0) + "%)" : ""),
                path = d.Path, id = d.Id
            }).ToList();
        }
        object ExtensionViews()
        {
            return extensions.Values.Select(e => new { id = e.Id, name = e.Name, enabled = e.Enabled, permissions = e.Permissions, icon = e.IconPath }).ToList();
        }
        object ThemeViews()
        {
            var all = new List<ThemeDefinition> { ThemeEngine.Classic() };
            all.AddRange(themes);
            return all.Select(t => new { id = t.id, name = t.name, description = t.description, author = t.author, colors = t.colors });
        }
        object ProfileView()
        {
            return new { displayName = winProfile.DisplayName, accountName = winProfile.AccountName,
                type = winProfile.IsLocalAccount ? "Windows local profile" : "Microsoft account display name detected by Windows",
                source = winProfile.Source, browserProfile = profileName };
        }
        static string FileType(string name)
        {
            string e = Path.GetExtension(name).ToLowerInvariant();
            if (e == ".exe" || e == ".msi") return "Application";
            if (e == ".zip") return "Compressed folder";
            if (e == ".pdf") return "PDF document";
            if (e == ".txt" || e == ".md") return "Text document";
            return string.IsNullOrEmpty(e) ? "File" : e.TrimStart('.').ToUpperInvariant() + " file";
        }
        static string Shorten(string s, int n) { if (string.IsNullOrEmpty(s)) return "Tab"; return s.Length <= n ? s : s.Substring(0, n) + "…"; }

        void BuildAddonsMenu()
        {
            addonsButton.DropDownItems.Clear();
            addonsButton.DropDownItems.Add("Manage add-ons", null, (s, e) => OpenAddonsTab());
            addonsButton.DropDownItems.Add("Install CRX…", null, (s, e) => InstallCrx(false));
            addonsButton.DropDownItems.Add("Load unpacked…", null, (s, e) => InstallUnpacked());
            addonsButton.DropDownItems.Add(new ToolStripSeparator());
            foreach (var e in extensions.Values) {
                var item = new ToolStripMenuItem(e.Name);
                item.DropDownItems.Add(e.Enabled ? "Disable" : "Enable", null, (s, a) => ToggleExtension(e, !e.Enabled));
                item.DropDownItems.Add(e.Pinned ? "Unpin from toolbar" : "Pin to toolbar", null, (s, a) => PinExtension(e, !e.Pinned));
                if (!string.IsNullOrEmpty(e.OptionsUrl)) item.DropDownItems.Add("Settings", null, (s, a) => Navigate(e.OptionsUrl));
                item.DropDownItems.Add("Remove", null, (s, a) => RemoveExtension(e));
                addonsButton.DropDownItems.Add(item);
            }
            addonsButton.DropDownItems.Add(new ToolStripSeparator());
            addonsButton.DropDownItems.Add("Get add-ons (Chrome Web Store)", null, (s, e) => Process.Start(new ProcessStartInfo("https://chromewebstore.google.com/") { UseShellExecute = true }));
        }
        void BuildProfileMenu()
        {
            profileButton.DropDownItems.Clear();
            profileButton.Text = Shorten(winProfile.DisplayName, 22);
            profileButton.DropDownItems.Add("Profile information", null, (s, e) => OpenInternal("profile"));
            profileButton.DropDownItems.Add("Profile settings", null, (s, e) => OpenSettingsTab());
            profileButton.DropDownItems.Add(new ToolStripSeparator());
            foreach (var p in store.GetProfiles()) {
                string name = p;
                profileButton.DropDownItems.Add((p == profileName ? "✓ " : "") + name, null, (s, e) => {
                    if (name != profileName) RestartWithProfile(name);
                });
            }
            profileButton.DropDownItems.Add("New local profile…", null, (s, e) => CreateProfile());
        }

        void RefreshPinned()
        {
            if (pinnedBar == null) return;
            pinnedBar.Items.Clear();
            int width = 0;
            foreach (var e in extensions.Values.Where(x => x.Pinned && x.Enabled).OrderBy(x => settings.PinnedExtensions.IndexOf(x.Id) < 0 ? 999 : settings.PinnedExtensions.IndexOf(x.Id))) {
                if (width > 520) break; // manage toolbar space; overflow remains in Add-ons menu
                Image icon = null; try { if (File.Exists(e.IconPath)) icon = Image.FromFile(e.IconPath); } catch { }
                string url = ActionUrl(e);
                if (string.IsNullOrEmpty(url)) continue; // no action => no fake button
                var b = new ToolStripButton(icon, Shorten(e.Name, 14), (s, ev) => {
                    var t = Current(); if (t != null) { t.PageKind = "web"; Navigate(url); }
                }) { ToolTipText = e.Name + " (pinned add-on)" };
                pinnedBar.Items.Add(b); width += Math.Max(90, b.Width);
            }
            pinnedBar.Visible = pinnedBar.Items.Count > 0;
        }
        string ActionUrl(ExtensionInfo e)
        {
            if (!string.IsNullOrEmpty(e.ActionUrl)) return e.ActionUrl;
            if (!string.IsNullOrEmpty(e.OptionsUrl)) return e.OptionsUrl;
            return "";
        }

        void AddFavorite()
        {
            var t = Current();
            string url = t?.View?.CoreWebView2?.Source;
            if (string.IsNullOrEmpty(url) || url.StartsWith("https://ierb.local/")) return;
            if (!settings.Favorites.Contains(url)) settings.Favorites.Add(url);
            store.SaveProfile(profileName, settings); RefreshFavorites();
        }
        void RefreshFavorites()
        {
            favorites.Items.Clear(); foreach (var f in settings.Favorites) favorites.Items.Add(f);
            if (favorites.Items.Count > 0) favorites.SelectedIndex = 0;
        }

        async Task RefreshExtensionsFromChromium()
        {
            if (env == null) return;
            var c = tabs.Select(t => t.View?.CoreWebView2).FirstOrDefault(x => x != null);
            if (c == null) return;
            var list = await c.Profile.GetBrowserExtensionsAsync();
            foreach (var x in list) {
                if (!extensions.ContainsKey(x.Id)) extensions[x.Id] = new ExtensionInfo { Id = x.Id, Name = x.Name, Enabled = x.IsEnabled };
                else { extensions[x.Id].Name = x.Name; extensions[x.Id].Enabled = x.IsEnabled; }
            }
            foreach (var e in extensions.Values.Where(e => !list.Any(x => x.Id == e.Id))) e.Enabled = false;
            SaveExtensionRegistry(); RefreshAddonsUi(); RefreshPinned();
        }

        void LoadExtensionRegistry()
        {
            string file = Path.Combine(appRoot, "extensions.json");
            if (!File.Exists(file)) return;
            foreach (var e in js.Deserialize<List<ExtensionInfo>>(File.ReadAllText(file))) extensions[e.Id] = e;
        }
        void SaveExtensionRegistry()
        {
            File.WriteAllText(Path.Combine(appRoot, "extensions.json"), js.Serialize(extensions.Values.ToList()));
        }
        Dictionary<string, object> ReadManifest(string folder)
        {
            string m = Path.Combine(folder, "manifest.json");
            if (!File.Exists(m)) throw new InvalidDataException("manifest.json not found.");
            return js.Deserialize<Dictionary<string, object>>(File.ReadAllText(m));
        }
        void FillExtensionInfo(ExtensionInfo e, string folder)
        {
            var m = ReadManifest(folder);
            e.Name = m.ContainsKey("name") ? Convert.ToString(m["name"]) : Path.GetFileName(folder);
            e.Folder = folder;
            if (m.ContainsKey("permissions")) e.Permissions = string.Join(", ", (m["permissions"] as System.Collections.ArrayList ?? new System.Collections.ArrayList()).Cast<object>());
            if (m.ContainsKey("icons")) {
                var icons = m["icons"] as Dictionary<string, object>;
                string rel = icons != null && icons.ContainsKey("16") ? Convert.ToString(icons["16"]) : (icons != null && icons.Count > 0 ? Convert.ToString(icons.First().Value) : "");
                if (!string.IsNullOrEmpty(rel)) e.IconPath = Path.Combine(folder, rel.Replace('/', Path.DirectorySeparatorChar));
            }
            if (m.ContainsKey("action")) {
                var a = m["action"] as Dictionary<string, object>;
                if (a != null && a.ContainsKey("default_popup")) e.ActionUrl = "chrome-extension://" + e.Id + "/" + Convert.ToString(a["default_popup"]).Replace('\\', '/');
            }
            if (m.ContainsKey("options_ui")) {
                var o = m["options_ui"] as Dictionary<string, object>;
                if (o != null && o.ContainsKey("page")) e.OptionsUrl = "chrome-extension://" + e.Id + "/" + Convert.ToString(o["page"]).Replace('\\', '/');
            }
        }
        async void InstallUnpacked()
        {
            var dlg = new FolderBrowserDialog { Description = "Select the folder containing manifest.json" };
            if (dlg.ShowDialog(this) != DialogResult.OK) return;
            try {
                string folder = dlg.SelectedPath; var m = ReadManifest(folder);
                var c = tabs.Select(t => t.View?.CoreWebView2).FirstOrDefault(x => x != null);
                if (c == null) { MessageBox.Show(this, "Chromium is not initialized yet."); return; }
                var before = (await c.Profile.GetBrowserExtensionsAsync()).Select(x => x.Id).ToList();
                await c.Profile.AddBrowserExtensionAsync(folder);
                var after = await c.Profile.GetBrowserExtensionsAsync();
                string id = after.Select(x => x.Id).FirstOrDefault(x => !before.Contains(x));
                var e = new ExtensionInfo { Id = id ?? Guid.NewGuid().ToString("N"), Name = Convert.ToString(m.ContainsKey("name") ? m["name"] : Path.GetFileName(folder)) };
                FillExtensionInfo(e, folder); extensions[e.Id] = e;
                SaveExtensionRegistry(); RefreshAddonsUi(); RefreshPinned();
                statusText.Text = "Installed add-on: " + e.Name;
            } catch (Exception ex) { MessageBox.Show(this, "Extension installation failed: " + ex.Message, "IE Reborn", MessageBoxButtons.OK, MessageBoxIcon.Error); }
        }
        async void InstallCrx(bool theme)
        {
            var dlg = new OpenFileDialog { Filter = "CRX/ZIP packages|*.crx;*.zip|All files|*.*", Title = theme ? "Install Chrome theme" : "Install CRX extension" };
            if (dlg.ShowDialog(this) != DialogResult.OK) return;
            try {
                Directory.CreateDirectory(store.ExtensionsRoot);
                string folder = CrxInstaller.Unpack(dlg.FileName, store.ExtensionsRoot);
                if (theme) {
                    string manifest = Path.Combine(folder, "manifest.json");
                    if (!File.Exists(manifest)) throw new InvalidDataException("Theme package has no manifest.json.");
                    var td = ThemeEngine.FromChromeTheme(manifest, folder);
                    td.id = "theme-" + Path.GetFileName(folder);
                    themes.Add(td); SaveThemes(); ApplyTheme(td); RefreshThemesUi();
                    MessageBox.Show(this, "Theme imported and applied: " + td.name, "Themes");
                } else await InstallUnpackedFolder(folder);
            } catch (Exception ex) { MessageBox.Show(this, "Package rejected: " + ex.Message, "IE Reborn", MessageBoxButtons.OK, MessageBoxIcon.Error); }
        }
        async Task InstallUnpackedFolder(string folder)
        {
            var c = tabs.Select(t => t.View?.CoreWebView2).FirstOrDefault(x => x != null);
            if (c == null) throw new InvalidOperationException("Chromium is not initialized yet.");
            var before = (await c.Profile.GetBrowserExtensionsAsync()).Select(x => x.Id).ToList();
            await c.Profile.AddBrowserExtensionAsync(folder);
            var after = await c.Profile.GetBrowserExtensionsAsync();
            string id = after.Select(x => x.Id).FirstOrDefault(x => !before.Contains(x));
            var e = new ExtensionInfo { Id = id ?? Guid.NewGuid().ToString("N") }; FillExtensionInfo(e, folder);
            extensions[e.Id] = e; SaveExtensionRegistry(); RefreshAddonsUi(); RefreshPinned();
            statusText.Text = "Installed extension: " + e.Name;
        }
        ExtensionInfo SelectedExtension()
        {
            var t = tabs.FirstOrDefault(x => x.PageKind == "addons");
            var page = t?.View;
            if (page == null) return null;
            // Selection index is kept in the page; expose it through a tiny query.
            int idx = -1;
            try {
                string r = page.ExecuteScriptAsync("sel").Result;
                if (!string.IsNullOrEmpty(r) && int.TryParse(r.Trim('"'), out idx)) { }
            } catch { }
            return idx >= 0 && idx < extensions.Values.Count ? extensions.Values.ElementAt(idx) : null;
        }
        async void ToggleSelectedExtension(bool enable) { var e = SelectedExtension(); if (e != null) await ToggleExtension(e, enable); }
        async Task ToggleExtension(ExtensionInfo e, bool enable)
        {
            var c = tabs.Select(t => t.View?.CoreWebView2).FirstOrDefault(x => x != null);
            if (c == null) return;
            var list = await c.Profile.GetBrowserExtensionsAsync();
            var x = list.FirstOrDefault(v => v.Id == e.Id);
            if (x != null) await x.EnableAsync(enable);
            e.Enabled = enable; SaveExtensionRegistry(); RefreshAddonsUi(); RefreshPinned();
        }
        void PinSelectedExtension(bool pin) { var e = SelectedExtension(); if (e != null) PinExtension(e, pin); }
        void PinExtension(ExtensionInfo e, bool pin)
        {
            if (pin && string.IsNullOrEmpty(ActionUrl(e))) {
                MessageBox.Show(this, "This extension has no toolbar action or options page; no fake button will be created.", "Pin add-on");
                return;
            }
            e.Pinned = pin;
            if (pin) { settings.PinnedExtensions.Remove(e.Id); settings.PinnedExtensions.Add(e.Id); }
            else settings.PinnedExtensions.Remove(e.Id);
            store.SaveProfile(profileName, settings); SaveExtensionRegistry(); RefreshPinned(); RefreshAddonsUi();
        }
        async void RemoveSelectedExtension() { var e = SelectedExtension(); if (e != null) await RemoveExtension(e); }
        async Task RemoveExtension(ExtensionInfo e)
        {
            var c = tabs.Select(t => t.View?.CoreWebView2).FirstOrDefault(x => x != null);
            if (c != null) {
                var list = await c.Profile.GetBrowserExtensionsAsync(); var x = list.FirstOrDefault(v => v.Id == e.Id);
                if (x != null) await x.RemoveAsync();
            }
            extensions.Remove(e.Id); settings.PinnedExtensions.Remove(e.Id);
            store.SaveProfile(profileName, settings); SaveExtensionRegistry(); RefreshPinned(); RefreshAddonsUi();
        }

        void HandleDownloadMessage(string m)
        {
            var d = downloads.FirstOrDefault(); // selected row index is tracked in page; fall back to first active
            var t = tabs.FirstOrDefault(x => x.PageKind == "downloads");
            int idx = -1; try { string r = t?.View?.ExecuteScriptAsync("sel").Result; if (!string.IsNullOrEmpty(r) && int.TryParse(r.Trim('"'), out idx)) { } } catch { }
            if (idx >= 0 && idx < downloads.Count) d = downloads[idx];
            if (d == null) return;
            if (m == "openSelected") { if (File.Exists(d.Path)) Process.Start(new ProcessStartInfo(d.Path) { UseShellExecute = true }); }
            else if (m == "openFolder") { if (File.Exists(d.Path)) Process.Start("explorer.exe", "/select,\"" + d.Path + "\""); }
            else if (m == "pauseSelected") { if (d.Operation != null) d.Operation.Pause(); }
            else if (m == "resumeSelected") { if (d.Operation != null) d.Operation.Resume(); }
            else if (m == "cancelSelected") { if (d.Operation != null) d.Operation.Cancel(); d.Status = "Canceled"; d.Active = false; }
            else if (m == "retrySelected") { if (!string.IsNullOrEmpty(d.Uri)) { downloads.Remove(d); Navigate(d.Uri); } }
            else if (m == "removeSelectedDownload") { downloads.Remove(d); }
            SaveDownloads(); UpdateDownloadUi();
        }

        void LoadDownloads()
        {
            string f = store.DownloadsJsonFile;
            if (!File.Exists(f)) return;
            try { foreach (var d in js.Deserialize<List<DownloadItem>>(File.ReadAllText(f))) { d.Active = false; if (d.Status == "InProgress") d.Status = "Completed (session ended)"; downloads.Add(d); } } catch { }
        }
        void SaveDownloads()
        {
            try { File.WriteAllText(store.DownloadsJsonFile, js.Serialize(downloads.Where(d => !d.Active || d.Operation == null).Select(d => new DownloadItem { Name = d.Name, Path = d.Path, Uri = d.Uri, Status = d.Status, Type = d.Type, Received = d.Received, Total = d.Total, Date = d.Date, Active = false }).ToList())); } catch { }
        }

        void LoadThemes()
        {
            if (!File.Exists(store.ThemesJsonFile)) return;
            try { themes.AddRange(js.Deserialize<List<ThemeDefinition>>(File.ReadAllText(store.ThemesJsonFile))); } catch { }
        }
        void SaveThemes() { File.WriteAllText(store.ThemesJsonFile, js.Serialize(themes)); }
        void HandleThemeMessage(string m, object param)
        {
            ThemeDefinition td = null;
            if (m == "reset") { ApplyTheme(ThemeEngine.Classic()); settings.ThemeId = "classic-ie11"; }
            else {
                int idx = -1;
                var t = tabs.FirstOrDefault(x => x.PageKind == "themes");
                try { string r = t?.View?.ExecuteScriptAsync("sel").Result; if (!string.IsNullOrEmpty(r) && int.TryParse(r.Trim('"'), out idx)) { } } catch { }
                var all = new List<ThemeDefinition> { ThemeEngine.Classic() }; all.AddRange(themes);
                if (idx > 0 && idx < all.Count) td = all[idx];
                if (td == null) return;
                if (m == "apply") { ApplyTheme(td); settings.ThemeId = td.id; store.SaveProfile(profileName, settings); }
                else if (m == "preview") ApplyTheme(td);
                else if (m == "remove" && themes.Contains(td)) { themes.Remove(td); SaveThemes(); if (settings.ThemeId == td.id) ApplyTheme(ThemeEngine.Classic()); }
            }
            RefreshThemesUi();
        }
        void ApplyTheme(ThemeDefinition t = null)
        {
            if (t == null) t = themes.FirstOrDefault(x => x.id == settings.ThemeId) ?? ThemeEngine.Classic();
            theme = t;
            Color frame = ThemeEngine.Parse(Get(t, "frame", "#f0f0f0"), SystemColors.Control);
            Color toolbar = ThemeEngine.Parse(Get(t, "toolbar", "#f0f0f0"), SystemColors.Control);
            Color inactive = ThemeEngine.Parse(Get(t, "tabInactive", "#dadbdc"), SystemColors.ControlDark);
            Color active = ThemeEngine.Parse(Get(t, "tabActive", "#f0f0f0"), SystemColors.Control);
            Color addr = ThemeEngine.Parse(Get(t, "addressBar", "#ffffff"), Color.White);
            Color accent = ThemeEngine.Parse(Get(t, "accent", "#0078d7"), Color.CornflowerBlue);
            BackColor = frame;
            menuBar.BackColor = toolbar; toolBar.BackColor = toolbar; pinnedBar.BackColor = toolbar;
            addressBar.BackColor = toolbar; favoritesBar.BackColor = ThemeEngine.Parse(Get(t, "favoritesBar", "#f0f0f0"), toolbar);
            tabControl.BackColor = inactive;
            foreach (TabPage p in tabControl.TabPages) p.BackColor = active;
            address.BackColor = addr; address.ForeColor = ThemeEngine.Parse(Get(t, "text", "#000000"), Color.Black);
            profileButton.ForeColor = accent;
            if (!string.IsNullOrEmpty(t.toolbarImage) && File.Exists(t.toolbarImage)) {
                try { toolBar.BackgroundImage = Image.FromFile(t.toolbarImage); toolBar.BackgroundImageLayout = ImageLayout.Stretch; } catch { }
            } else toolBar.BackgroundImage = null;
            statusText.Text = "Theme: " + t.name;
        }
        static string Get(ThemeDefinition t, string key, string fallback)
        {
            string v; return t.colors.TryGetValue(key, out v) ? v : fallback;
        }

        void CreateProfile()
        {
            string name = InputBox("New local browser profile", "Profile name:");
            if (string.IsNullOrWhiteSpace(name)) return;
            name = string.Join("_", name.Split(Path.GetInvalidFileNameChars()));
            Directory.CreateDirectory(Path.Combine(store.ProfilesRoot, name));
            store.SaveProfile(name, settings);
            MessageBox.Show(this, "Profile '" + name + "' created. Use Switch profile to open it.", "Profiles");
            BuildProfileMenu();
        }
        void SwitchProfile()
        {
            string name = InputBox("Switch profile", "Profile name (exact):");
            if (!string.IsNullOrWhiteSpace(name)) RestartWithProfile(name);
        }
        void RestartWithProfile(string name)
        {
            string exe = Path.Combine(AppDomain.CurrentDomain.BaseDirectory, "IEReborn.exe");
            Process.Start(new ProcessStartInfo(exe, "--profile=" + name) { UseShellExecute = true });
            Close();
        }
        string InputBox(string title, string prompt)
        {
            var f = new Form { Text = title, Width = 380, Height = 120, FormBorderStyle = FormBorderStyle.FixedDialog,
                StartPosition = FormStartPosition.CenterParent, MinimizeBox = false, MaximizeBox = false };
            var lbl = new Label { Text = prompt, Left = 12, Top = 18, Width = 340 };
            var tb = new TextBox { Left = 12, Top = 42, Width = 340 };
            var ok = new Button { Text = "OK", Left = 190, Top = 68, DialogResult = DialogResult.OK };
            var cancel = new Button { Text = "Cancel", Left = 275, Top = 68, DialogResult = DialogResult.Cancel };
            f.Controls.AddRange(new Control[] { lbl, tb, ok, cancel }); f.AcceptButton = ok; f.CancelButton = cancel;
            return f.ShowDialog(this) == DialogResult.OK ? tb.Text : "";
        }
        async void ClearBrowsingData()
        {
            var c = tabs.Select(t => t.View?.CoreWebView2).FirstOrDefault(x => x != null);
            if (c == null) return;
            try { await c.Profile.ClearBrowsingDataAsync(CoreWebView2BrowsingDataKinds.All); MessageBox.Show(this, "Chromium browsing data cleared.", "Privacy"); }
            catch (Exception ex) { statusText.Text = "Clear browsing data failed: " + ex.Message; }
        }

        protected override void OnFormClosing(FormClosingEventArgs e)
        {
            SaveDownloads(); SaveExtensionRegistry(); store.SaveProfile(profileName, settings);
            base.OnFormClosing(e);
        }
    }
}
