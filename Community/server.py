#!/usr/bin/env python3
"""Optional TiltShade peer leaderboard; scores are NOT authoritative.

Run on localhost or a trusted private network. If publishing externally, use an
HTTPS reverse proxy with authentication/rate limiting; see README.
"""
from __future__ import annotations

import argparse
from dataclasses import dataclass
import json
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
import re
import sqlite3
from pathlib import Path
import time
from urllib.parse import parse_qs, urlsplit

MAX_CODE = 120
MAX_BODY = 512
MAX_ROWS = 64
MAX_SCORE = 10_000_000
MAX_PERIOD = 2_932_896
ALIAS_RE = re.compile(r"[A-Za-z0-9_-]{1,16}\Z")
UINT_RE = re.compile(r"(?:0|[1-9][0-9]{0,9})\Z")


def checksum(payload: str) -> str:
    h = 2166136261
    for b in payload.encode("ascii"):
        h = ((h ^ b) * 16777619) & 0xFFFFFFFF
    return f"{h:08x}"


def parse_uint(text: str) -> int:
    if not UINT_RE.fullmatch(text):
        raise ValueError("Invalid integer")
    value = int(text)
    if value > 0xFFFFFFFF:
        raise ValueError("Integer out of bounds")
    return value


def current_period(kind: str, now: int | None = None) -> int:
    if kind not in ("D", "W"):
        raise ValueError("Use D (daily) or W (weekly)")
    day = int(time.time() if now is None else now) // 86400
    return day if kind == "D" else (day + 3) // 7 # Monday UTC


@dataclass(frozen=True)
class Receipt:
    kind: str
    period: int
    alias: str
    score: int
    stages: int
    health_tenths: int
    milliseconds: int

    @property
    def rank(self) -> tuple:
        return (self.stages, self.score, self.health_tenths, -self.milliseconds)

    def code(self) -> str:
        payload = f"TSR1|{self.kind}|{self.period}|{self.alias}|{self.score}|{self.stages}|{self.health_tenths}|{self.milliseconds}|G"
        return f"{payload}|{checksum(payload)}"

    def public(self) -> dict:
        return {"alias": self.alias, "score": self.score, "stages": self.stages,
                "healthTenths": self.health_tenths, "milliseconds": self.milliseconds,
                "code": self.code(), "gearFreeClaim": True}

    @classmethod
    def parse(cls, code: str) -> "Receipt":
        if not isinstance(code, str) or len(code) > MAX_CODE or not code.isascii():
            raise ValueError("Malformed receipt")
        pieces = code.split("|")
        if len(pieces) != 10 or pieces[0] != "TSR1" or pieces[1] not in ("D", "W") or pieces[8] != "G":
            raise ValueError("Not a gear-free challenge receipt")
        if pieces[-1] != checksum("|".join(pieces[:-1])):
            raise ValueError("Receipt checksum mismatch")
        kind, alias = pieces[1], pieces[3]
        period, score, stages, hp, ms = map(parse_uint, (pieces[2], *pieces[4:8]))
        weekly = kind == "W"
        if not (ALIAS_RE.fullmatch(alias) and period <= ((MAX_PERIOD + 3) // 7 if weekly else MAX_PERIOD)
                and score <= MAX_SCORE and 1 <= stages <= (5 if weekly else 1)
                and hp <= 1000 and 1 <= ms <= (432_000_000 if weekly else 86_400_000)
                and (hp > 0 or weekly and stages < 5)):
            raise ValueError("Receipt fields out of bounds")
        return cls(kind, period, alias, score, stages, hp, ms)


class Leaderboard:
    def __init__(self, db_path: str):
        self.db_path = db_path
        with self.connect() as db:
            db.execute("""CREATE TABLE IF NOT EXISTS scores(
                kind TEXT NOT NULL, period INTEGER NOT NULL, identity TEXT NOT NULL,
                alias TEXT NOT NULL, score INTEGER NOT NULL, stages INTEGER NOT NULL,
                health INTEGER NOT NULL, milliseconds INTEGER NOT NULL,
                PRIMARY KEY(kind,period,identity))""")
            db.execute("CREATE INDEX IF NOT EXISTS ordering ON scores(kind,period,stages DESC,score DESC,health DESC,milliseconds ASC,identity ASC)")

    def connect(self) -> sqlite3.Connection:
        return sqlite3.connect(self.db_path, timeout=5)

    def submit(self, code: str, now: int | None = None) -> Receipt:
        receipt = Receipt.parse(code)
        current = current_period(receipt.kind, now)
        if not current - 1 <= receipt.period <= current:
            raise ValueError("Only the current or previous contest accepts scores")
        key = receipt.alias.lower()
        with self.connect() as db:
            db.execute("BEGIN IMMEDIATE")
            existing = db.execute(
                "SELECT stages, score, health, milliseconds FROM scores WHERE kind=? AND period=? AND identity=?",
                (receipt.kind, receipt.period, key)).fetchone()
            if existing is None or receipt.rank > (existing[0], existing[1], existing[2], -existing[3]):
                db.execute("""INSERT INTO scores VALUES(?,?,?,?,?,?,?,?)
                ON CONFLICT(kind,period,identity) DO UPDATE SET alias=excluded.alias, score=excluded.score,
                stages=excluded.stages, health=excluded.health, milliseconds=excluded.milliseconds""",
                           (receipt.kind, receipt.period, key, receipt.alias, receipt.score, receipt.stages,
                            receipt.health_tenths, receipt.milliseconds))
            # Bounded archival and per-contest storage; current + previous only.
            for kind in ("D", "W"):
                db.execute("DELETE FROM scores WHERE kind=? AND period<?", (kind, current_period(kind, now) - 1))
            db.execute("""DELETE FROM scores WHERE kind=? AND period=? AND identity NOT IN
                (SELECT identity FROM scores WHERE kind=? AND period=?
                ORDER BY stages DESC,score DESC,health DESC,milliseconds ASC,identity ASC LIMIT ?)""",
                       (receipt.kind, receipt.period, receipt.kind, receipt.period, MAX_ROWS))
        return receipt

    def rankings(self, kind: str, period: int, now: int | None = None) -> list[dict]:
        current = current_period(kind, now)
        if not current - 1 <= period <= current:
            raise ValueError("Only the current or previous contest is available")
        with self.connect() as db:
            rows = db.execute("""SELECT alias,score,stages,health,milliseconds FROM scores
                WHERE kind=? AND period=? ORDER BY stages DESC,score DESC,health DESC,milliseconds ASC,identity ASC
                LIMIT ?""", (kind, period, MAX_ROWS)).fetchall()
        return [Receipt(kind, period, *row).public() for row in rows]


class Handler(BaseHTTPRequestHandler):
    server_version = "TiltShadeCommunity/1"

    def log_message(self, format, *args):
        # Do not write peer IP addresses/requests into logs.
        pass

    def respond(self, status: int, payload: bytes, content_type: str):
        self.send_response(status)
        self.send_header("Content-Type", content_type)
        self.send_header("Content-Length", str(len(payload)))
        self.send_header("Cache-Control", "no-store")
        self.send_header("X-Content-Type-Options", "nosniff")
        self.send_header("Referrer-Policy", "no-referrer")
        self.send_header("Content-Security-Policy", "default-src 'none'; style-src 'self'; script-src 'self'; connect-src 'self'; base-uri 'none'; frame-ancestors 'none'; form-action 'none'")
        self.end_headers()
        self.wfile.write(payload)

    def reply(self, status: int, obj: dict):
        self.respond(status, json.dumps(obj, separators=(",", ":")).encode(), "application/json; charset=utf-8")

    def do_GET(self):
        try:
            request = urlsplit(self.path)
            if not request.query and request.path in ("/", "/leaderboard.js", "/style.css"):
                filename, content_type = {"/": ("index.html", "text/html"), "/leaderboard.js": ("leaderboard.js", "text/javascript"),
                                          "/style.css": ("style.css", "text/css")}[request.path]
                self.respond(200, Path(__file__).with_name(filename).read_bytes(), content_type + "; charset=utf-8")
                return
            if request.path == "/v1/periods" and not request.query:
                self.reply(200, {"daily": current_period("D"), "weekly": current_period("W"),
                                 "verified": False})
                return
            if request.path == "/v1/leaderboard":
                query = parse_qs(request.query, strict_parsing=True, max_num_fields=2)
                if set(query) != {"kind", "period"} or any(len(v) != 1 for v in query.values()):
                    raise ValueError("Provide one kind and one period")
                kind, period = query["kind"][0], parse_uint(query["period"][0])
                rows = self.server.board.rankings(kind, period)
                self.reply(200, {"kind": kind, "period": period, "verified": False, "entries": rows})
                return
            self.reply(404, {"error": "Not found"})
        except (ValueError, UnicodeError) as err:
            self.reply(400, {"error": str(err)})
        except sqlite3.Error:
            self.reply(503, {"error": "Scoreboard unavailable"})

    def do_POST(self):
        try:
            if self.path != "/v1/receipt":
                self.reply(404, {"error": "Not found"})
                return
            if self.headers.get_content_type() != "application/json":
                self.reply(415, {"error": "JSON required"})
                return
            size = self.headers.get("Content-Length", "")
            if not size.isdecimal() or not 1 <= int(size) <= MAX_BODY:
                self.reply(413, {"error": "Receipt body too large or missing"})
                return
            body = json.loads(self.rfile.read(int(size)))
            if not isinstance(body, dict) or set(body) != {"code"}:
                raise ValueError("Expected a single code")
            receipt = self.server.board.submit(body["code"])
            self.reply(200, {"accepted": True, "kind": receipt.kind, "period": receipt.period, "verified": False})
        except (ValueError, UnicodeError, RecursionError) as err:
            self.reply(400, {"error": str(err)})
        except sqlite3.Error:
            self.reply(503, {"error": "Scoreboard unavailable"})


def make_server(host: str, port: int, db_path: str) -> ThreadingHTTPServer:
    server = ThreadingHTTPServer((host, port), Handler)
    server.board = Leaderboard(db_path)
    return server


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--host", default="127.0.0.1", help="Bind address (default: localhost only)")
    parser.add_argument("--port", type=int, default=8765)
    parser.add_argument("--db", default="community.sqlite3")
    args = parser.parse_args()
    with make_server(args.host, args.port, args.db) as server:
        print(f"TiltShade peer scoreboard: http://{args.host}:{server.server_port} (unverified scores)", flush=True)
        try:
            server.serve_forever()
        except KeyboardInterrupt:
            pass


if __name__ == "__main__":
    main()
