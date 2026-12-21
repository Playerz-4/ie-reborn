using System;
using System.IO;
using System.Windows.Forms;
using Microsoft.Web.WebView2.WinForms;
using Microsoft.Web.WebView2.Core;

class Smoke
{
    [STAThread]
    static void Main()
    {
        string log = Path.Combine(AppDomain.CurrentDomain.BaseDirectory, "smoke.log");
        try
        {
            var f = new Form { Text = "IE Reborn WebView2 smoke test", Width = 800, Height = 600 };
            var wv = new WebView2 { Dock = DockStyle.Fill };
            f.Controls.Add(wv);
            wv.EnsureCoreWebView2Async().ContinueWith(_ => {
                try
                {
                    File.WriteAllText(log, "WEBVIEW2_OK " + CoreWebView2Environment.GetAvailableBrowserVersionString()
                        + "\nExtensions API: " + (wv.CoreWebView2.Profile != null));
                    wv.CoreWebView2.Navigate("about:blank");
                    BeginInvoke(() => f.Close());
                }
                catch (Exception ex) { File.WriteAllText(log, "FAIL " + ex); BeginInvoke(() => f.Close()); }
            });
            Application.Run(f);
        }
        catch (Exception ex) { File.WriteAllText(log, "FAIL " + ex); }
    }
    static void BeginInvoke(Action a) { Application.OpenForms.Count > 0 && Application.OpenForms[0] != null ? Application.OpenForms[0].BeginInvoke(a) : a(); }
}
