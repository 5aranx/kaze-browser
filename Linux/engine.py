"""WebKitGTK contexts, navigation policy and session downloads for Search."""

import html
from pathlib import Path

import gi

gi.require_version("Gtk", "3.0")
gi.require_version("Gdk", "3.0")
gi.require_version("WebKit2", "4.1")
from gi.repository import Gdk, GLib, Gtk, WebKit2 as WebKit


class Engine:
    def __init__(self, private=False):
        self.items = []
        self.dialog = None
        if private:
            self.context = WebKit.WebContext.new_ephemeral()
        else:
            data = Path(GLib.get_user_data_dir()) / "SearchLinux" / "webkit"
            cache = Path(GLib.get_user_cache_dir()) / "SearchLinux" / "webkit"
            data.mkdir(mode=0o700, parents=True, exist_ok=True)
            manager = WebKit.WebsiteDataManager(
                base_data_directory=str(data), base_cache_directory=str(cache)
            )
            self.context = WebKit.WebContext.new_with_website_data_manager(manager)
            cookies = self.context.get_cookie_manager()
            cookies.set_persistent_storage(
                str(data / "cookies.sqlite"), WebKit.CookiePersistentStorage.SQLITE
            )
            self.context.set_favicon_database_directory(str(cache / "icons"))
        self.context.set_sandbox_enabled(True)
        manager = self.context.get_website_data_manager()
        manager.set_tls_errors_policy(WebKit.TLSErrorsPolicy.FAIL)
        manager.set_persistent_credential_storage_enabled(False)
        manager.set_itp_enabled(True)
        self.context.connect("download-started", self._started)

    def view(self, open_tab):
        view = WebKit.WebView.new_with_context(self.context)
        settings = view.get_settings()
        settings.set_javascript_can_open_windows_automatically(False)
        settings.set_allow_file_access_from_file_urls(False)
        settings.set_allow_universal_access_from_file_urls(False)
        settings.set_media_playback_requires_user_gesture(True)
        settings.set_enable_back_forward_navigation_gestures(True)
        view.connect("decide-policy", self._decide, open_tab)
        view.connect("load-failed", self._failed)
        return view

    @staticmethod
    def _decide(view, decision, kind, open_tab):
        if kind == WebKit.PolicyDecisionType.RESPONSE:
            if decision.is_main_frame_main_resource() and not decision.is_mime_type_supported():
                decision.download()
                return True
            return False

        action = decision.get_navigation_action()
        url = action.get_request().get_uri()
        popup = kind == WebKit.PolicyDecisionType.NEW_WINDOW_ACTION
        click = action.get_mouse_button()
        ctrl = action.get_modifiers() & Gdk.ModifierType.CONTROL_MASK
        if popup or click == 2 or (click == 1 and ctrl):
            decision.ignore()
            if action.is_user_gesture() and url.lower().startswith(("https://", "http://")):
                open_tab(url)
            return True
        return False

    @staticmethod
    def _failed(view, event, url, error):
        if (error.matches(WebKit.NetworkError.quark(), WebKit.NetworkError.CANCELLED)
                or error.matches(WebKit.PolicyError.quark(),
                                 WebKit.PolicyError.FRAME_LOAD_INTERRUPTED_BY_POLICY_CHANGE)):
            return False
        view.load_alternate_html(
            f"""<!doctype html><meta charset="utf-8">
            <meta http-equiv="Content-Security-Policy" content="default-src 'none'; style-src 'unsafe-inline'">
            <title>Unable to load page</title>
            <style>:root{{color-scheme:light dark}} body{{font:16px/1.6 system-ui;
            max-width:34em;margin:20vh auto;padding:2em;overflow-wrap:anywhere}}</style>
            <h2>Unable to load page</h2><p>{html.escape(error.message)}</p>
            <p>Check the address and your connection, then press Ctrl+R to retry.</p>""",
            url, None
        )
        return True

    def _started(self, context, download):
        download.connect("decide-destination", self._choose)

    def _choose(self, download, suggested):
        view = download.get_web_view()
        parent = view.get_toplevel() if view else None
        if not isinstance(parent, Gtk.Window):
            download.cancel()
            return True
        chooser = Gtk.FileChooserDialog(
            title="Save download", transient_for=parent,
            action=Gtk.FileChooserAction.SAVE, destroy_with_parent=True
        )
        chooser.add_buttons("_Cancel", Gtk.ResponseType.CANCEL, "_Save", Gtk.ResponseType.OK)
        chooser.set_do_overwrite_confirmation(True)
        directory = GLib.get_user_special_dir(GLib.UserDirectory.DIRECTORY_DOWNLOAD)
        if directory:
            chooser.set_current_folder(directory)
        chooser.set_current_name(Path(suggested or "download").name or "download")
        filename = chooser.get_filename() if chooser.run() == Gtk.ResponseType.OK else None
        chooser.destroy()
        if not filename:
            download.cancel()
            return True
        path = Path(filename)
        download.set_allow_overwrite(path.exists())
        download.set_destination(path.as_uri())
        row = Gtk.Box(spacing=10)
        bar = Gtk.ProgressBar(show_text=True, hexpand=True)
        cancel = Gtk.Button(label="Cancel")
        cancel.connect("clicked", lambda *_: download.cancel())
        row.pack_start(Gtk.Label(label=path.name, max_width_chars=32, wrap=True), False, False, 0)
        row.pack_start(bar, True, True, 0)
        row.pack_end(cancel, False, False, 0)

        def progress(item, *_):
            bar.set_fraction(item.get_estimated_progress())
            bar.set_text(GLib.format_size(item.get_received_data_length()))

        def failed(item, error):
            cancel.set_sensitive(False)
            bar.set_text("Cancelled" if error.matches(WebKit.DownloadError.quark(),
                         WebKit.DownloadError.CANCELLED_BY_USER) else "Failed")
            bar.set_tooltip_text(error.message)

        def finished(item):
            if cancel.get_sensitive():
                bar.set_fraction(1)
                bar.set_text("Saved")
                bar.set_tooltip_text(filename)
            cancel.destroy()

        download.connect("notify::estimated-progress", progress)
        download.connect("failed", failed)
        download.connect("finished", finished)
        self.items.insert(0, row)
        self.downloads(parent)
        return True

    def downloads(self, parent):
        if self.dialog is None:
            self.dialog = Gtk.Dialog(title="Downloads", transient_for=parent)
            self.dialog.set_default_size(480, 260)
            self.dialog.connect("delete-event", Gtk.Widget.hide_on_delete)
            self.dialog.connect("response", lambda win, *_: win.hide())
            scroll = Gtk.ScrolledWindow()
            self.rows = Gtk.Box(orientation=Gtk.Orientation.VERTICAL, spacing=12, margin=16)
            scroll.add(self.rows)
            self.dialog.get_content_area().pack_start(scroll, True, True, 0)
        self.dialog.set_transient_for(parent)
        for row in self.rows.get_children():
            self.rows.remove(row)
        for row in self.items or [Gtk.Label(label="No downloads this session")]:
            self.rows.pack_start(row, False, False, 0)
        self.dialog.show_all()
        self.dialog.present()
