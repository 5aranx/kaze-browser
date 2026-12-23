#!/usr/bin/env python3
"""Search for Linux — a small GTK shell around the system WebKit."""
import sys
from pathlib import Path
from urllib.parse import urlsplit

import gi
gi.require_version("Gtk", "3.0")
gi.require_version("Gdk", "3.0")
gi.require_version("WebKit2", "4.1")
from gi.repository import Gdk, Gio, GLib, Gtk, Pango, WebKit2

from engine import Engine
from state import Store, resolve


def column(**kwargs):
    return Gtk.Box(orientation=Gtk.Orientation.VERTICAL, **kwargs)


def button(icon, hint, action):
    b = Gtk.Button.new_from_icon_name(icon + "-symbolic", Gtk.IconSize.MENU)
    b.set_tooltip_text(hint)
    b.connect("clicked", lambda _: action())
    return b


def menu(items):
    m = Gtk.Menu()
    for name, action in items:
        item = Gtk.MenuItem(label=name)
        item.connect("activate", lambda _, f=action: f())
        m.append(item)
    m.show_all()
    return m


class Tab:
    def __init__(self, url="", title="", pinned=False):
        self.url, self.title, self.pinned = url, title, pinned
        self.view = None

    def record(self):
        return dict(url=self.url, title=self.title, pinned=self.pinned)


class Browser(Gtk.ApplicationWindow):
    def __init__(self, app, private):
        super().__init__(application=app, name="shell")
        self.set_default_size(1140, 760)
        self.private = private
        self.engine = Engine(private)
        self.store = Store(private)
        self.tabs = [Tab(**record) for record in self.store.tabs]
        self.current = None
        self.closed = []
        self.pending = 0
        self.connect("delete-event", self.shutdown)
        self.connect("key-press-event", self.key)
        root = Gtk.Box()
        self.add(root)
        rail = column(name="rail", spacing=6, width_request=222)
        root.add(rail)
        nav = Gtk.Box(homogeneous=True)
        rail.add(nav)
        self.back = button("go-previous", "Back  Alt+Left", lambda: self.run_view("go_back"))
        self.forward = button("go-next", "Forward  Alt+Right", lambda: self.run_view("go_forward"))
        nav.add(self.back)
        nav.add(self.forward)
        nav.add(button("view-refresh", "Reload  Ctrl+R", lambda: self.run_view("reload")))
        nav.add(button("edit-find", "Address  Ctrl+L", self.address))
        more = Gtk.MenuButton()
        more.set_image(Gtk.Image.new_from_icon_name("open-menu-symbolic", Gtk.IconSize.MENU))
        more.set_popup(menu([
            ("New tab   Ctrl+T", self.new),
            ("Private window   Ctrl+Shift+N", self.incognito),
            ("Reopen tab   Ctrl+Shift+T", self.reopen),
            ("Pin / unpin tab", lambda: self.pin(self.current)),
            ("Switch tabs   Ctrl+K", lambda: self.library("Tabs")),
            ("Toggle bookmark   Ctrl+D", self.bookmark),
            ("Bookmarks   Ctrl+Shift+O", lambda: self.library("Bookmarks")),
            ("History   Ctrl+Y", lambda: self.library("History")),
            ("Downloads   Ctrl+Shift+J", lambda: self.engine.downloads(self)),
            ("Find in page   Ctrl+F", self.find),
            ("Close tab   Ctrl+W", lambda: self.close_tab(self.current)),
        ]))
        nav.add(more)
        scroll = Gtk.ScrolledWindow()
        scroll.set_policy(Gtk.PolicyType.NEVER, Gtk.PolicyType.AUTOMATIC)
        self.rows = column(spacing=2)
        scroll.add(self.rows)
        rail.pack_start(scroll, True, True, 0)
        self.origin = Gtk.Label(name="origin", ellipsize=Pango.EllipsizeMode.START, max_width_chars=17)
        site = Gtk.Button()
        site.add(self.origin)
        site.connect("clicked", lambda _: self.address())
        bottom = Gtk.Box()
        bottom.pack_start(site, True, True, 0)
        self.star = button("non-starred", "Toggle bookmark  Ctrl+D", self.bookmark)
        bottom.add(self.star)
        rail.add(bottom)
        content = column()
        root.pack_start(content, True, True, 0)
        self.finder = Gtk.Box(name="finder")
        content.add(self.finder)
        self.query = Gtk.Entry(placeholder_text="Find in page")
        self.query.connect("changed", self.search_page)
        self.query.connect("activate", lambda _: self.step(1))
        self.finder.pack_start(self.query, True, True, 0)
        self.finder.add(button("go-up", "Previous", lambda: self.step(-1)))
        self.finder.add(button("go-down", "Next", lambda: self.step(1)))
        self.finder.add(button("window-close", "Done", self.end_find))
        self.progress = Gtk.ProgressBar()
        content.add(self.progress)
        overlay = Gtk.Overlay()
        content.pack_start(overlay, True, True, 0)
        self.pages = Gtk.Stack()
        overlay.add(self.pages)
        self.blank = Gtk.Box(name="blank")
        self.pages.add(self.blank)
        self.entry = Gtk.Entry(name="address", width_chars=36, halign=Gtk.Align.CENTER,
                               valign=Gtk.Align.CENTER, placeholder_text="Search or enter address")
        self.entry.set_icon_from_icon_name(Gtk.EntryIconPosition.PRIMARY, "edit-find-symbolic")
        self.entry.connect("activate", self.navigate)
        self.entry.connect("focus-out-event", self.blur)
        overlay.add_overlay(self.entry)
        self.matches = Gtk.ListStore(str, str)
        completion = Gtk.EntryCompletion()
        completion.set_model(self.matches)
        completion.set_text_column(0)
        completion.set_match_func(lambda c, key, it: key in self.matches[it][1].casefold())
        self.entry.set_completion(completion)
        root.show_all()
        self.finder.hide()
        self.progress.hide()

    def start(self, args):
        for value in args:
            url = resolve(value)
            if url:
                self.new(url)
        if not self.current:
            if self.tabs:
                self.select(self.tabs[min(self.store.active, len(self.tabs)-1)])
            else:
                self.new()

    def incognito(self):
        GLib.spawn_async([sys.executable, str(Path(__file__).resolve()), "--private"])

    def save(self):
        self.pending = 0
        self.store.tabs = [t.record() for t in self.tabs]
        self.store.active = self.tabs.index(self.current)
        if self.store.save() is False:
            print("Search could not save this session", file=sys.stderr)
        return False

    def shutdown(self, *_):
        if self.pending:
            GLib.source_remove(self.pending)
        self.save()
        return False

    def new(self, url=""):
        tab = Tab(url)
        self.tabs.append(tab)
        self.select(tab)

    def select(self, tab):
        self.end_find()
        self.current = tab
        if tab.url and not tab.view:
            tab.view = self.engine.view(self.new)
            self.pages.add(tab.view)
            tab.view.show()
            tab.view.connect("load-changed", self.loaded, tab)
            tab.view.connect("notify::title", self.titled, tab)
            tab.view.connect("notify::uri", self.uri_changed, tab)
            tab.view.connect("notify::estimated-load-progress", self.loading)
            tab.view.connect("close", lambda _: self.close_tab(tab))
            tab.view.load_uri(tab.url)
        self.pages.set_visible_child(tab.view or self.blank)
        if tab.view:
            self.entry.hide()
            tab.view.grab_focus()
        else:
            self.address()
        self.refresh()

    def uri_changed(self, view, _, tab):
        if view.get_uri():
            tab.url = view.get_uri()
            self.refresh()

    def titled(self, view, _, tab):
        tab.title = view.get_title() or ""
        if tab.title and self.store.history and self.store.history[0]["url"] == tab.url:
            self.store.history[0]["title"] = tab.title
        self.refresh()

    def loaded(self, view, event, tab):
        if event == WebKit2.LoadEvent.FINISHED and view.get_uri():
            self.store.visit(view.get_uri(), view.get_title() or tab.title)
        self.refresh()

    def loading(self, view, *_):
        if view is self.current.view:
            self.progress.set_visible(bool(view and view.is_loading() and view.get_estimated_load_progress() < 1))
            if view:
                self.progress.set_fraction(view.get_estimated_load_progress())

    def run_view(self, method):
        if self.current.view:
            getattr(self.current.view, method)()

    def close_tab(self, tab):
        if tab not in self.tabs:
            return
        index = self.tabs.index(tab)
        self.tabs.remove(tab)
        if self.current is tab:
            self.end_find()
        if tab.url:
            self.closed = (self.closed + [tab.record()])[-30:]
        if tab.view:
            tab.view.destroy()
        if not self.tabs:
            self.new()
        elif tab is self.current:
            self.select(self.tabs[min(index, len(self.tabs)-1)])
        else:
            self.refresh()

    def reopen(self):
        if self.closed:
            tab = Tab(**self.closed.pop())
            self.tabs.append(tab)
            self.select(tab)

    def pin(self, tab):
        tab.pinned = not tab.pinned
        self.refresh()

    def tab_click(self, widget, event, tab):
        if event.button == 2:
            self.close_tab(tab)
        elif event.button == 3:
            self.popup = menu([
                ("Unpin" if tab.pinned else "Pin", lambda: self.pin(tab)),
                ("Duplicate", lambda: self.new(tab.url)),
                ("Close", lambda: self.close_tab(tab)),
            ])
            self.popup.popup_at_pointer(event)
        else:
            return False
        return True

    def refresh(self):
        if not self.current:
            return
        if not self.pending:
            self.pending = GLib.timeout_add(350, self.save)
        for child in self.rows.get_children():
            child.destroy()
        pins = Gtk.Grid(column_spacing=5, row_spacing=5, halign=Gtk.Align.START, column_homogeneous=True)
        self.rows.add(pins)
        n = 0
        for t in self.tabs:
            title = t.title or urlsplit(t.url).hostname or t.url or "New tab"
            b = Gtk.Button()
            b.set_tooltip_text(title + "\n" + t.url)
            b.connect("clicked", lambda _, tab=t: self.select(tab))
            b.connect("button-press-event", self.tab_click, t)
            if t.pinned:
                b.set_name("pin")
                b.set_size_request(34, 34)
                b.set_label(title[0].upper())
                pins.attach(b, n % 5, n // 5, 1, 1)
                n += 1
            else:
                row = Gtk.Box()
                label = Gtk.Label(label=title, xalign=0, ellipsize=Pango.EllipsizeMode.END,
                                  max_width_chars=18)
                content = Gtk.Box(spacing=8)
                letter = Gtk.Label(label=title[0].upper() if t.url else "○", name="initial")
                letter.set_size_request(18, 18)
                content.add(letter)
                content.pack_start(label, True, True, 0)
                b.add(content)
                row.pack_start(b, True, True, 0)
                if t is self.current:
                    row.add(button("window-close", "Close  Ctrl+W", lambda tab=t: self.close_tab(tab)))
                self.rows.add(row)
            if t is self.current:
                b.set_name("selected")
                self.set_title(title + (" — Private Search" if self.private else " — Search"))
        add = button("list-add", "New tab  Ctrl+T", self.new)
        add.set_label("New tab")
        add.set_always_show_image(True)
        add.set_halign(Gtk.Align.START)
        self.rows.add(add)
        self.rows.show_all()
        v, url = self.current.view, self.current.url
        self.back.set_sensitive(bool(v and v.can_go_back()))
        self.forward.set_sensitive(bool(v and v.can_go_forward()))
        self.loading(v)
        host = urlsplit(url).hostname or ("Local" if url else "Search")
        if url.startswith("http://"):
            host = "http://" + host
        self.origin.set_text(("Private · " if self.private else "") + host)
        self.origin.set_tooltip_text(url)
        marked = any(item["url"] == url for item in self.store.bookmarks)
        self.star.get_image().set_from_icon_name("starred-symbolic" if marked else "non-starred-symbolic", Gtk.IconSize.MENU)

    def address(self):
        self.matches.clear()
        for item in (self.store.bookmarks + self.store.history)[:500]:
            self.matches.append([item["url"], item["title"] + " " + item["url"]])
        self.entry.set_text(self.current.url)
        self.entry.show()
        self.entry.grab_focus()
        self.entry.select_region(0, -1)

    def blur(self, entry, event):
        if self.current and self.current.view:
            entry.hide()
        return False

    def navigate(self, entry):
        url = resolve(entry.get_text())
        if not url:
            entry.select_region(0, -1)
            self.error_bell()
            return
        tab = self.current
        if tab.view:
            entry.hide()
            tab.view.grab_focus()
            tab.view.load_uri(url)
        else:
            tab.url = url
            self.select(tab)

    def bookmark(self):
        if self.current.url:
            self.store.toggle(self.current.url, self.current.title)
            self.refresh()

    def find(self):
        if self.current.view:
            self.entry.hide()
            self.finder.show()
            self.query.grab_focus()
            self.query.select_region(0, -1)
            self.search_page(self.query)

    def search_page(self, entry):
        ctrl = self.current.view.get_find_controller()
        ctrl.search_finish()
        if entry.get_text():
            opts = WebKit2.FindOptions
            ctrl.search(entry.get_text(), opts.CASE_INSENSITIVE | opts.WRAP_AROUND, 1000)

    def step(self, direction):
        ctrl = self.current.view.get_find_controller()
        if self.query.get_text():
            ctrl.search_next() if direction > 0 else ctrl.search_previous()

    def end_find(self):
        if self.finder.get_visible():
            self.finder.hide()
            self.current.view.get_find_controller().search_finish()
            self.current.view.grab_focus()

    def library(self, kind):
        dialog = Gtk.Dialog(title=kind, transient_for=self, modal=True)
        dialog.set_default_size(570, 440)
        box = dialog.get_content_area()
        box.set_border_width(12)
        box.set_spacing(8)
        query = Gtk.SearchEntry(placeholder_text="Search " + kind.lower())
        box.add(query)
        scroll = Gtk.ScrolledWindow()
        box.pack_start(scroll, True, True, 0)
        rows = Gtk.ListBox()
        scroll.add(rows)
        items = ([t.record() for t in self.tabs] if kind == "Tabs"
                 else getattr(self.store, kind.lower()))

        def populate(*_):
            for row in rows.get_children():
                row.destroy()
            for i, item in enumerate(items):
                title, url = item["title"], item["url"]
                if query.get_text().casefold() not in (title + url).casefold():
                    continue
                row = Gtk.ListBoxRow()
                row.position = i
                row.add(Gtk.Label(label=(title or "New tab") + "\n" + url,
                                  ellipsize=Pango.EllipsizeMode.END, xalign=0, margin=7))
                rows.add(row)
                if len(rows.get_children()) >= 100:
                    break
            rows.show_all()
            rows.select_row(rows.get_row_at_index(0))

        query.connect("changed", populate)
        query.connect("activate", lambda _: dialog.response(Gtk.ResponseType.OK))
        rows.connect("row-activated", lambda *_: dialog.response(Gtk.ResponseType.OK))
        populate()
        dialog.show_all()
        query.grab_focus()
        result = dialog.run()
        row = rows.get_selected_row()
        index = row.position if row else None
        dialog.destroy()
        if result == Gtk.ResponseType.OK and index is not None:
            if kind == "Tabs":
                self.select(self.tabs[index])
            else:
                self.new(items[index]["url"])

    def key(self, _, event):
        k = Gdk.keyval_name(event.keyval)
        mods = event.state & Gtk.accelerator_get_default_mod_mask()
        ctrl, shift = Gdk.ModifierType.CONTROL_MASK, Gdk.ModifierType.SHIFT_MASK
        if k == "Escape":
            if self.entry.get_visible() and self.current.view:
                self.entry.hide()
                self.current.view.grab_focus()
            elif self.finder.get_visible():
                self.end_find()
            else:
                self.run_view("stop_loading")
            return True
        if mods == Gdk.ModifierType.MOD1_MASK and k in ("Left", "Right"):
            self.run_view("go_back" if k == "Left" else "go_forward")
            return True
        if mods not in (ctrl, ctrl | shift):
            return False
        if k in ("Tab", "ISO_Left_Tab"):
            idx = self.tabs.index(self.current) + (-1 if mods & shift else 1)
            self.select(self.tabs[idx % len(self.tabs)])
            return True
        if k in ("plus", "equal", "minus", "0") and self.current.view:
            view = self.current.view
            scale = view.get_zoom_level() * (1/1.15 if k == "minus" else 1.15)
            view.set_zoom_level(1 if k == "0" else max(.3, min(4, scale)))
            return True
        actions = {
            "t": self.new, "w": lambda: self.close_tab(self.current),
            "l": self.address, "r": lambda: self.run_view("reload"),
            "d": self.bookmark, "f": self.find, "q": self.close,
            "y": lambda: self.library("History"), "k": lambda: self.library("Tabs"),
        } if mods == ctrl else {
            "t": self.reopen, "n": self.incognito, "o": lambda: self.library("Bookmarks"),
            "j": lambda: self.engine.downloads(self),
        }
        action = actions.get((k or "").lower())
        if action:
            action()
            return True
        return False


def main():
    private = "--private" in sys.argv[1:]
    flags = Gio.ApplicationFlags.HANDLES_COMMAND_LINE
    if private:
        flags |= Gio.ApplicationFlags.NON_UNIQUE
    app = Gtk.Application(application_id="org.officecommun.SearchLinux", flags=flags)

    def startup(app):
        GLib.set_application_name("Search")
        base = Path(__file__).resolve().parent
        Gtk.Window.set_default_icon_from_file(str(base / "search-browser.svg"))
        css = Gtk.CssProvider()
        css.load_from_path(str(base / "style.css"))
        Gtk.StyleContext.add_provider_for_screen(Gdk.Screen.get_default(), css,
                                                Gtk.STYLE_PROVIDER_PRIORITY_APPLICATION)

    def launch(app, command):
        win = next((w for w in app.get_windows() if isinstance(w, Browser)), None)
        if not win:
            win = Browser(app, private)
        win.start(command.get_arguments()[1:])
        win.present()
        return 0

    app.connect("startup", startup)
    app.connect("command-line", launch)
    return app.run([sys.argv[0]] + [a for a in sys.argv[1:] if a != "--private"])


if __name__ == "__main__":
    sys.exit(main())
