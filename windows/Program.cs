using System.Globalization;
using System.Runtime.InteropServices;
using System.Text.Json;
using Microsoft.Web.WebView2.Core;
using Microsoft.Web.WebView2.WinForms;

namespace BloodyBrowser;

internal static class Program
{
    [STAThread]
    private static void Main(string[] args)
    {
        ApplicationConfiguration.Initialize();
        Application.Run(new Browser(args.FirstOrDefault()));
    }
}

internal sealed class Browser : Form
{
    private const string UiHost = "bloody-ui.example";
    private const string UiPage = "https://" + UiHost + "/index.html";
    private readonly WebView2 ui = new() { Dock = DockStyle.Fill };
    private readonly Dictionary<int, WebView2> tabs = new();
    private readonly Queue<(string Verb, int Id, string Value)> commands = new();
    private readonly string? initialAddress;
    private CoreWebView2Environment engine = null!;
    private WebView2? active;
    private bool processing;

    internal Browser(string? address)
    {
        SuspendLayout();
        initialAddress = address;
        Text = "New Tab - Bloody Browser";
        BackColor = ui.DefaultBackgroundColor = Color.FromArgb(16, 17, 21);
        AutoScaleDimensions = new SizeF(96, 96);
        AutoScaleMode = AutoScaleMode.Dpi;
        ClientSize = new Size(1160, 760);
        MinimumSize = SizeFromClientSize(new Size(640, 420));
        StartPosition = FormStartPosition.CenterScreen;
        Controls.Add(ui);
        ClientSizeChanged += (_, _) => FitPage();
        DpiChanged += (_, _) => FitPage();
        ResumeLayout(false);
    }

    protected override async void OnShown(EventArgs e)
    {
        base.OnShown(e);
        try
        {
            string folder = Path.Combine(AppContext.BaseDirectory, "ui");
            if (!File.Exists(Path.Combine(folder, "index.html")))
                throw new FileNotFoundException("The ui folder is missing from this installation.");

            string data = Path.Combine(Environment.GetFolderPath(
                Environment.SpecialFolder.LocalApplicationData), "BloodyBrowser", "WebView2");
            engine = await CoreWebView2Environment.CreateAsync(userDataFolder: data);
            if (IsDisposed) return;

            // The local interface has a separate profile and the only native message handler.
            var options = engine.CreateCoreWebView2ControllerOptions();
            options.ProfileName = "Interface";
            await ui.EnsureCoreWebView2Async(engine, options);
            if (IsDisposed) return;
            var core = ui.CoreWebView2;
            core.Settings.AreHostObjectsAllowed = false;
            core.Settings.AreDefaultContextMenusEnabled = false;
            core.Settings.AreBrowserAcceleratorKeysEnabled = false;
            core.Settings.AreDevToolsEnabled = false;
            core.Settings.IsZoomControlEnabled = false;
            core.Settings.IsPinchZoomEnabled = false;
            core.Settings.IsStatusBarEnabled = false;
            core.Settings.IsSwipeNavigationEnabled = false;
            core.SetVirtualHostNameToFolderMapping(UiHost, folder, CoreWebView2HostResourceAccessKind.Deny);
            core.NavigationStarting += (_, a) => a.Cancel = a.Uri != UiPage;
            core.FrameNavigationStarting += (_, a) => a.Cancel = true;
            core.LaunchingExternalUriScheme += (_, a) => a.Cancel = true;
            core.NewWindowRequested += (_, a) => a.Handled = true;
            core.WebMessageReceived += Receive;
            ui.KeyDown += Shortcut;
            core.Navigate(UiPage);
            ui.Focus();
        }
        catch (Exception ex)
        {
            if (IsDisposed) return;
            MessageBox.Show(this, "Couldn't start WebView2. Check the Evergreen Runtime and installation files.\n\n"
                + ex.Message, "Bloody Browser", MessageBoxButtons.OK, MessageBoxIcon.Error);
            Close();
        }
    }

    private void FitPage()
    {
        int top = LogicalToDeviceUnits(92);
        active?.SetBounds(0, top, ClientSize.Width, Math.Max(0, ClientSize.Height - top));
    }

    private void ShowPage(WebView2? page)
    {
        if (active != null && active != page) active.Hide();
        active = page;
        if (page != null)
        {
            FitPage();
            page.BringToFront();
            page.Show();
        }
        (page ?? ui).Focus();
    }

    private void Receive(object? sender, CoreWebView2WebMessageReceivedEventArgs e)
    {
        if (e.Source != UiPage || IsDisposed) return;
        string text;
        try { text = e.TryGetWebMessageAsString(); }
        catch (ArgumentException) { return; }
        string[] fields = text.Split(' ', 3);
        if (fields.Length < 2 || !int.TryParse(fields[1], NumberStyles.None,
                CultureInfo.InvariantCulture, out int id)) return;
        commands.Enqueue((fields[0], id, fields.Length == 3 ? fields[2] : ""));
        if (processing) return;
        processing = true;
        BeginInvoke((Action)DrainCommands);
    }

    // WebView2 creation yields to the message loop. Queue show/drop behind the first load.
    private async void DrainCommands()
    {
        while (!IsDisposed && commands.TryDequeue(out var command))
        {
            var (verb, id, value) = command;
            try
            {
                if (id == 0)
                {
                    switch (verb)
                    {
                        case "ready" when !string.IsNullOrWhiteSpace(initialAddress):
                            Send(new { type = "open", url = initialAddress }); break;
                        case "show": ShowPage(null); break;
                        case "title": Text = value; break;
                        case "focus": ui.Focus(); break;
                        case "quit": Close(); break;
                    }
                    continue;
                }

                if (verb == "load")
                {
                    if (!IsWeb(value)) { Error(id, "Invalid web address."); continue; }
                    if (!tabs.TryGetValue(id, out var view))
                    {
                        view = await CreatePage(id);
                        if (IsDisposed) return;
                        tabs.Add(id, view);
                    }
                    view.CoreWebView2.Navigate(value);
                    continue;
                }

                if (!tabs.TryGetValue(id, out var page)) continue;
                var core = page.CoreWebView2;
                switch (verb)
                {
                    case "show": ShowPage(page); break;
                    case "drop":
                        if (active == page) ShowPage(null);
                        tabs.Remove(id);
                        page.Dispose();
                        break;
                    case "back" when core.CanGoBack: core.GoBack(); break;
                    case "forward" when core.CanGoForward: core.GoForward(); break;
                    case "reload": core.Reload(); break;
                    case "stop": core.Stop(); break;
                    case "zoom" when double.TryParse(value, NumberStyles.Float, CultureInfo.InvariantCulture,
                            out double zoom) && zoom is >= 0.3 and <= 3:
                        page.ZoomFactor = zoom;
                        break;
                }
            }
            catch (Exception ex) when (ex is COMException or InvalidOperationException or ArgumentException or OperationCanceledException)
            {
                if (!IsDisposed && id > 0) Error(id, "WebView2 couldn't open this page.");
            }
        }
        processing = false;
    }

    private static bool IsWeb(string url) =>
        Uri.TryCreate(url, UriKind.Absolute, out var uri) && (uri.Scheme is "https" or "http")
        && uri.Host.Length > 0 && uri.UserInfo.Length == 0;

    private async Task<WebView2> CreatePage(int id)
    {
        var page = new WebView2 { Visible = false, TabStop = false };
        Controls.Add(page);
        try
        {
            await page.EnsureCoreWebView2Async(engine);
            if (IsDisposed) throw new ObjectDisposedException(nameof(Browser));
            var core = page.CoreWebView2;
            core.Settings.IsWebMessageEnabled = false;
            core.Settings.AreHostObjectsAllowed = false;
            core.Settings.IsBuiltInErrorPageEnabled = false;
            core.LaunchingExternalUriScheme += (_, a) => a.Cancel = true;
            core.NewWindowRequested += (_, a) =>
            {
                a.Handled = true;
                if (a.IsUserInitiated && IsWeb(a.Uri)) Send(new { type = "popup", id, url = a.Uri });
            };
            page.KeyDown += Shortcut;

            ulong navigation = 0;
            bool loading = false;
            void Update()
            {
                if (page.IsDisposed) return;
                Send(new {
                    type = "state", id, url = core.Source == "about:blank" ? "" : core.Source,
                    title = core.DocumentTitle, loading, back = core.CanGoBack, forward = core.CanGoForward
                });
            }

            core.NavigationStarting += (_, a) =>
            {
                if (a.Uri != "about:blank" && !IsWeb(a.Uri)) { a.Cancel = true; return; }
                navigation = a.NavigationId;
                loading = true;
                Update();
            };
            core.SourceChanged += (_, _) => Update();
            core.DocumentTitleChanged += (_, _) => Update();
            core.HistoryChanged += (_, _) => Update();
            core.NavigationCompleted += (_, a) =>
            {
                if (a.NavigationId != navigation) return;
                loading = false;
                Update();
                if (!a.IsSuccess && a.WebErrorStatus != CoreWebView2WebErrorStatus.OperationCanceled)
                    Error(id, "Couldn't load the page. Check the address and your connection.");
            };
            return page;
        }
        catch
        {
            page.Dispose();
            throw;
        }
    }

    private void Error(int id, string message) => Send(new { type = "error", id, message });

    private async void Send(object message)
    {
        if (IsDisposed || ui.IsDisposed) return;
        try { await ui.ExecuteScriptAsync("window.receive(" + JsonSerializer.Serialize(message) + ")"); }
        catch (InvalidOperationException) when (IsDisposed || ui.IsDisposed) { }
        catch (COMException) when (IsDisposed || ui.IsDisposed) { }
        catch (OperationCanceledException) when (IsDisposed || ui.IsDisposed) { }
    }

    private void Shortcut(object? sender, KeyEventArgs e)
    {
        string? key = e.KeyData switch
        {
            Keys.Control | Keys.Q => "quit",
            Keys.Control | Keys.L => "location",
            Keys.Control | Keys.T => "new",
            Keys.Control | Keys.Shift | Keys.T => "restore",
            Keys.Control | Keys.W => "close",
            (Keys.Control | Keys.R) or Keys.F5 => "reload",
            (Keys.Control | Keys.Oemplus) or (Keys.Control | Keys.Shift | Keys.Oemplus)
                or (Keys.Control | Keys.Add) => "in",
            (Keys.Control | Keys.OemMinus) or (Keys.Control | Keys.Subtract) => "out",
            (Keys.Control | Keys.D0) or (Keys.Control | Keys.NumPad0) => "reset",
            Keys.Control | Keys.D => "bookmark",
            Keys.Control | Keys.Tab => "next",
            Keys.Control | Keys.Shift | Keys.Tab => "prev",
            Keys.Alt | Keys.Left => "back",
            Keys.Alt | Keys.Right => "forward",
            Keys.Escape => "escape",
            _ when e.Modifiers == Keys.Control && (int)e.KeyCode >= (int)Keys.D1 && (int)e.KeyCode <= (int)Keys.D9
                => ((int)e.KeyCode - (int)Keys.D0).ToString(CultureInfo.InvariantCulture),
            _ => null
        };
        if (key == null) return;
        e.Handled = true;
        // Accelerator callbacks block WebView2. Return before making another COM call.
        BeginInvoke((Action)(() =>
        {
            if (key == "quit") Close();
            else Send(new { type = "key", key });
        }));
    }
}
