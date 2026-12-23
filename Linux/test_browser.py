"""Integration test. Run with a graphical display and an isolated data directory."""
import os
from pathlib import Path
import tempfile
import time
import unittest


class TestBrowser(unittest.TestCase):
    def test_session(self):
        with tempfile.TemporaryDirectory() as tmp:
            os.environ["XDG_DATA_HOME"] = os.environ["XDG_CACHE_HOME"] = tmp
            from main import Gtk, Browser, Store, GLib
            app = Gtk.Application()
            app.register()
            win = Browser(app, False)
            win.start([])
            win.show()
            self.assertTrue(win.entry.get_visible())
            page = Path(tmp) / "example.html"
            page.write_text("<title>Local test</title><p>Welcome</p>")
            win.entry.set_text(str(page))
            win.entry.emit("activate")
            deadline = time.monotonic() + 12
            while time.monotonic() < deadline:
                GLib.MainContext.default().iteration(False)
                if win.store.history and win.current.title == "Local test":
                    break
                time.sleep(.005)
            self.assertEqual(win.current.title, "Local test")
            self.assertEqual(win.store.history[0]["url"], page.as_uri())
            win.pin(win.current)
            win.bookmark()
            win.find()
            win.query.set_text("Welcome")
            win.end_find()
            win.new()
            win.select(win.tabs[0])
            win.close_tab(win.current)
            win.reopen()
            win.shutdown()
            win.destroy()
            saved = Store()
            self.assertTrue(saved.tabs[saved.active]["pinned"])
            self.assertEqual(saved.bookmarks[0]["url"], page.as_uri())
            private = Browser(app, True)
            private.start([])
            self.assertTrue(private.engine.context.is_ephemeral())
            self.assertFalse(private.store.history)
            private.shutdown()
            private.destroy()
            self.assertEqual(Store().tabs, saved.tabs)


if __name__ == "__main__":
    unittest.main()
