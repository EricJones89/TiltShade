# TiltShade peer competitions (optional self-hosted leaderboard)

TiltShade's competition receipt is a short share code for a **gear-free Daily** or
**Weekly Gauntlet** result. The game's local scoreboard works without an Internet
connection: share a receipt directly and import one from another player. Entries
are de-duplicated case-insensitively by pseudonym and ranked by stages cleared,
score, remaining health, then shortest time. Contest IDs are UTC day (86,400-second
interval) or week (Monday UTC boundary, `(day + 3) // 7`) from Unix epoch.

**Important:** both local and hosted leaderboards are friendly, self-reported
competitions. A receipt checksum verifies copy integrity, not authenticity. Players
can forge scores or impersonate aliases. This is not a real-money competition,
authoritative server validation, account system, or anti-cheat implementation.

## Run an optional shared scoreboard

Requires Python 3.10 or newer (standard library only).

```bash
cd Community
python server.py --db community.sqlite3
```

Open `http://127.0.0.1:8765/` on the same computer. Paste a game receipt into the
web page; optionally copy another player's receipt back into the game. For a
trusted LAN, bind the actual LAN interface IP with `--host <LAN-IP>`; the owner
controls firewall access. For friends outside your network use a secured HTTPS
reverse proxy with authentication, request/rate limits, monitoring and backups.
**No service has been deployed and no server URL is built into the game.** Do not
expose the development server directly to the public Internet.

API (same-origin visitor page, or a future configured client):

- GET `/v1/periods`: current UTC-based contest IDs.
- POST `/v1/receipt`: JSON object `{"code": "<receipt>"}`.
- GET `/v1/leaderboard?kind=W&period=<id>` (W weekly, D daily): ranked receipts.

Only current and previous contests are accepted, 64 rows per contest. Old rows
are pruned on submissions; no personal info besides the visible pseudonym and
self-reported score is required. No analytics or default access logging; the web
server still receives IPs in the course of serving requests. A separately
deployed reverse proxy may log them; configure it according to your privacy goals.

## Tests

```bash
cd Community
python -m unittest -v test_server
```

Tests verify receipt parity with the game's C++ codec, de-duplication, ranking,
data bounds, persistent SQLite rows, contest periods, and live HTTP behavior.
