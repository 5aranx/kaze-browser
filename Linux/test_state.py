import os
from pathlib import Path
import tempfile
import unittest
from unittest.mock import patch

from state import Store, resolve


class Addresses(unittest.TestCase):
    def test_addresses(self):
        for typed, expected in [
            (" example.org/a?b#c ", "https://example.org/a?b#c"),
            ("http://example.org/a b", "http://example.org/a%20b"),
            ("localhost:8000", "http://localhost:8000"),
            ("[::1]:80", "http://[::1]:80"),
            ("192.168.1.4", "http://192.168.1.4"),
            ("printer.local", "http://printer.local"),
            ("c++ & gtk", "https://www.google.com/search?q=c%2B%2B+%26+gtk"),
            ("about:blank", "about:blank"),
        ]:
            self.assertEqual(resolve(typed), expected)

    def test_rejected(self):
        for value in [" ", "javascript:alert(1)", "https://", "https://x:65536",
                      "http://[", "file://remote/path", "data:text/html,x",
                      "http://user:pass@example.com", "https://a\nb", "ssh://example.org"]:
            self.assertEqual(resolve(value), "", value)

    def test_file(self):
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "two words.html"
            self.assertEqual(resolve(str(path)), "")
            path.touch()
            self.assertEqual(resolve(str(path)), path.as_uri())


class Storage(unittest.TestCase):
    def setUp(self):
        directory = tempfile.TemporaryDirectory()
        self.addCleanup(directory.cleanup)
        env = patch.dict(os.environ, XDG_DATA_HOME=directory.name)
        env.start()
        self.addCleanup(env.stop)
        self.store = Store()

    def test_round_trip(self):
        store = self.store
        url = "https://example.org"
        store.visit(url, "old")
        store.visit(url, "new")
        self.assertTrue(store.toggle(url, "title"))
        store.tabs = [{"url": url, "title": "title", "pinned": True},
                      {"url": "", "title": "", "pinned": False}]
        store.active = 1
        self.assertTrue(store.save())
        self.assertEqual(store.path.stat().st_mode & 0o777, 0o600)
        restored = Store()
        self.assertEqual(restored.history, [{"url": url, "title": "new"}])
        self.assertEqual(restored.tabs, store.tabs)
        self.assertEqual(restored.active, 1)
        self.assertEqual(restored.bookmarks, store.bookmarks)
        self.assertFalse(restored.toggle(url, "title"))
        self.assertEqual(restored.bookmarks, [])

    def test_private(self):
        self.store.visit("https://example.org", "public")
        self.store.save()
        private = Store(private=True)
        self.assertEqual(private.history, [])
        private.visit("https://private.example.org", "private")
        private.save()
        self.assertEqual(Store().history, self.store.history)

    def test_invalid_state(self):
        self.store.save()
        for raw in ["{", "[]", '{"active":-1,"tabs":[{"url":"javascript:alert(1)"},0]}']:
            self.store.path.write_text(raw)
            self.assertEqual(Store().tabs, [])
            self.assertEqual(Store().active, 0)

    def test_failed_write_preserves_existing_file(self):
        self.store.save()
        self.store.visit("https://example.org", "new")
        with patch.object(Path, "replace", side_effect=OSError):
            self.assertFalse(self.store.save())
        self.assertEqual(Store().history, [])
        self.assertEqual(list(self.store.path.parent.iterdir()), [self.store.path])


if __name__ == "__main__":
    unittest.main()
