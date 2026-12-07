"""Persistent proposal metadata and exact-version remarks, outside disposable builds."""
from contextlib import contextmanager
from pathlib import Path
import sqlite3
from threading import RLock
from paths import LOCAL


class ViewerStorage:
    def __init__(self, directory=LOCAL):
        self.directory = Path(directory)
        self.directory.mkdir(parents=True, exist_ok=True)
        self.lock = RLock()
        self.connection = sqlite3.connect(self.directory / "viewer.sqlite", check_same_thread=False)
        self.connection.row_factory = sqlite3.Row
        self.connection.execute("PRAGMA journal_mode=WAL")
        self.connection.executescript("""
            CREATE TABLE IF NOT EXISTS publications(
                space_id TEXT, asset_id TEXT, body TEXT, PRIMARY KEY(space_id,asset_id));
            CREATE TABLE IF NOT EXISTS remarks(
                id TEXT PRIMARY KEY, asset_id TEXT, namespace TEXT, version INTEGER,
                body TEXT, capture TEXT, updated TEXT);
            CREATE INDEX IF NOT EXISTS remark_asset ON remarks(asset_id,namespace);
        """)

    @contextmanager
    def transaction(self):
        with self.lock, self.connection:
            yield self.connection

    def publications(self):
        with self.lock:
            return self.connection.execute("SELECT * FROM publications ORDER BY space_id,asset_id").fetchall()

    def remarks(self, asset=None, namespace="user"):
        with self.lock:
            return self.connection.execute("SELECT * FROM remarks WHERE namespace=? ORDER BY updated DESC", (namespace,)).fetchall()
