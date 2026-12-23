"""Search Linux address bar and browser state. No GTK dependency."""
import ipaddress
import json
import os
from pathlib import Path
import re
import tempfile
from urllib.parse import quote_plus, urlsplit


def _web(url):
    try:
        parsed = urlsplit(url)
        if (parsed.scheme in ("http", "https") and parsed.hostname
                and parsed.username is None and "\\" not in parsed.netloc
                and not any(c.isspace() for c in parsed.netloc)):
            # Accessing port validates its range.
            _ = parsed.port
            return parsed
    except ValueError:
        pass
    return None


def _allowed(url):
    if not isinstance(url, str) or re.search(r"[\x00-\x1f\x7f]", url):
        return False
    if url.startswith("file:///"):
        return not url.startswith("file:////")
    return url == "about:blank" or _web(url) is not None


def resolve(text):
    """Resolve a committed entry. Never search rejected schemes or file paths."""
    text = text.strip()
    if not text or re.search(r"[\x00-\x1f\x7f]", text):
        return ""
    if text.startswith(("/", "~/")):
        try:
            path = Path(text).expanduser()
            return path.as_uri() if path.is_file() else ""
        except (OSError, RuntimeError):
            return ""
    if _allowed(text):
        return text.replace(" ", "%20")
    if not any(c.isspace() for c in text):
        parsed = _web("https://" + text)
        if parsed:
            host = parsed.hostname
            local = any(host == suffix or host.endswith("." + suffix) for suffix in
                        ("localhost", "local", "lan", "home", "home.arpa", "localdomain", "internal"))
            try:
                local = ipaddress.ip_address(host).is_private
            except ValueError:
                pass
            if local or "." in host or ":" in host:
                return ("http://" if local else "https://") + text
    if re.match(r"[a-zA-Z][a-zA-Z0-9+.-]*:", text):
        return ""
    return "https://www.google.com/search?q=" + quote_plus(text)


def _records(rows, tabs=False):
    if not isinstance(rows, list):
        return []
    result = []
    for row in rows:
        if not isinstance(row, dict):
            continue
        url = row.get("url")
        if not _allowed(url) and not (tabs and url == ""):
            continue
        title = row.get("title")
        record = {"url": url, "title": title if isinstance(title, str) else url}
        if tabs:
            record["pinned"] = row.get("pinned") is True
        result.append(record)
    return result


class Store:
    def __init__(self, private=False):
        self.private = private
        base = Path(os.environ.get("XDG_DATA_HOME", ""))
        if not base.is_absolute():
            base = Path.home() / ".local/share"
        self.path = base / "SearchLinux/state.json"
        data = {}
        if not private:
            try:
                raw = json.loads(self.path.read_text(encoding="utf-8"))
                if isinstance(raw, dict):
                    data = raw
            except (OSError, ValueError, RecursionError):
                pass
        self.tabs = _records(data.get("tabs"), tabs=True)
        index = data.get("active")
        self.active = index if type(index) is int and 0 <= index < len(self.tabs) else 0
        self.bookmarks = _records(data.get("bookmarks"))
        self.history = _records(data.get("history"))[:2000]

    def visit(self, url, title):
        if not _allowed(url) or url == "about:blank":
            return
        self.history = [{"url": url, "title": title or url}] + [
            item for item in self.history if item["url"] != url
        ][:1999]

    def toggle(self, url, title):
        if not _allowed(url) or url == "about:blank":
            return False
        for item in self.bookmarks:
            if item["url"] == url:
                self.bookmarks.remove(item)
                return False
        self.bookmarks.insert(0, {"url": url, "title": title or url})
        return True

    def save(self):
        if self.private:
            return True
        data = {"tabs": _records(self.tabs, tabs=True), "active": self.active,
                "history": self.history, "bookmarks": self.bookmarks}
        temp = None
        try:
            self.path.parent.mkdir(mode=0o700, parents=True, exist_ok=True)
            with tempfile.NamedTemporaryFile(mode="w", encoding="utf-8",
                                             dir=self.path.parent, delete=False) as stream:
                temp = Path(stream.name)
                json.dump(data, stream, ensure_ascii=False)
            temp.replace(self.path)
            return True
        except (OSError, UnicodeError):
            if temp:
                try:
                    temp.unlink(missing_ok=True)
                except OSError:
                    pass
            return False
