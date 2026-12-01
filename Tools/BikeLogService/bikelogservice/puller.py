"""Pull the logs from the bike computer as soon as it shows up on the network.

The bike computer serves its SD card (``/log/<day>/<file>``) and a list of it, so
at home the service fetches: no credentials needed, no retry logic on the device.
A bike computer parked elsewhere uploads instead (its push, collected by
inbox.py). So that no file travels twice, a pull tells the device what is held
here already and makes the push wait meanwhile (Have), and takes in the push
inbox before it fetches anything.

When to pull:

* **mDNS probes** (the main trigger): the firmware calls ``MDNS.begin("TRGB-BC")``
  after every WiFi connect, and before announcing itself the ESP32 *probes* for
  its name (RFC 6762 8.1: queries for ``TRGB-BC.local`` with the proposed records
  in the authority section). Only a device claiming its name does that, i.e. a
  boot or a reconnect -- exactly when LogSessions has just finished a session.
  ProbeListener sniffs for these on its own socket. Observed 2026-09-27: four
  probes within a second of the device joining the WiFi.
  The ServiceBrowser alone is not enough: it reports only services it does not
  have cached, and a quick reboot keeps the entry in its cache (PTR TTL 75 min).
* **Polling** as a safety net: every ``pull_interval_s`` one multicast address
  query (no traffic to the device if it is away). If it answers and was absent
  before -- or the last pull is older than RESYNC_S -- it pulls. (The firmware
  finishes a log session when the ride session is ended or the WLAN connects,
  so a session can appear while the device stays online.)

Triggered pulls wait BOOT_SETTLE_S: right after boot the device is busy (BLE,
LogSessions moving the last session out of CUR/). While CUR/ still holds more
than the running session, the pull is repeated every WORKDIR_RETRY_S.

A target given with a DNS name or an address (a device in another network, where
mDNS does not reach) counts as present when its web server accepts a connection,
and is polled every DNS_POLL_S.

What to pull: every file in the listing that is not held yet (or whose size
changed), except the running session's working directory and sessions that were
deleted here. New sessions only appear on the device at boot (LogSessions moves
them out of CUR/), so a pull that finds nothing costs one listing request.
"""

from __future__ import annotations

import datetime
import http.client
import ipaddress
import json
import logging
import re
import socket
import threading
import time
import urllib.error
import urllib.parse
import urllib.request
from dataclasses import asdict, dataclass, field
from typing import Callable

from . import analysis, archive, exporter, nextcloud, sdlayout
from .sdlayout import SdFile

log = logging.getLogger("bikelog.pull")

#: Pull again after this long even without a new appearance -- covers a reboot
#: fast enough to fall between two polls without the announcement being seen.
RESYNC_S = 600
#: mDNS announcements come in bursts (the firmware's plus retransmissions).
TRIGGER_DEBOUNCE_S = 15
#: Delay between a probe/announcement and the pull.
BOOT_SETTLE_S = 10
#: Pull again this soon while CUR/ holds a finished session not moved yet, or
#: after a triggered pull failed (web server not up yet) ...
WORKDIR_RETRY_S = 60
#: ... at most this many times in a row.
MAX_RETRIES = 10
MDNS_GROUP = "224.0.0.251"
MDNS_PORT = 5353
#: Pause between file downloads: every request costs the ESP32 several KB of
#: internal heap, and its web server sheds load (503) when that runs low.
DOWNLOAD_PAUSE_S = 0.2
#: Poll interval for a target with a DNS name or address: nothing announces it, and
#: its push starts a minute after it connected (firmware LogPush::SETTLE_MS).
DNS_POLL_S = 30
HTTP_PORT = 80
CONNECT_TIMEOUT_S = 3.0
#: POST /push/have: the device's limits for one request, and its longest path
#: (LogPushCore.h REL_MAX) ...
HAVE_MAX_LINES = 100
HAVE_MAX_BYTES = 4096
PUSH_PATH_MAX = 47
#: ... how long its push is asked to wait while a pull runs (it expires by itself if
#: the service goes away; the device takes at most 900) ...
HOLD_S = 600
#: ... renewed this often during a long pull, together with what has arrived since.
HAVE_EVERY_S = 60
#: 503 = the device's upload run is walking the card, which takes a moment.
HAVE_TRIES = 4
HAVE_RETRY_S = 2.5
POST_TIMEOUT_S = 10.0


class HttpError(Exception):
    def __init__(self, url: str, status: int | None, reason: str):
        super().__init__(f"{url}: {status or ''} {reason}".strip())
        self.status = status


class Http:
    """Minimal GET with retries -- urllib, so the service needs no HTTP client dep."""

    def __init__(self, timeout: float = 30.0, retries: int = 3, backoff_s: float = 2.0):
        self.timeout = timeout
        self.retries = retries
        self.backoff_s = backoff_s

    def get(self, url: str) -> bytes:
        attempt = 0
        while True:
            try:
                with urllib.request.urlopen(url, timeout=self.timeout) as resp:
                    body = resp.read()
                    expected = resp.headers.get("Content-Length")
                    if expected is not None and int(expected) != len(body):
                        raise HttpError(url, None, f"truncated ({len(body)}/{expected} byte)")
                    return body
            except urllib.error.HTTPError as exc:
                # 503 = the device's low-heap load shedding: worth another try.
                if exc.code != 503 or attempt >= self.retries:
                    raise HttpError(url, exc.code, exc.reason) from exc
            except (urllib.error.URLError, OSError, HttpError) as exc:
                if attempt >= self.retries:
                    if isinstance(exc, HttpError):
                        raise
                    raise HttpError(url, None, str(getattr(exc, "reason", exc))) from exc
            attempt += 1
            time.sleep(self.backoff_s * attempt)

    def post(self, url: str, body: bytes) -> bytes:
        """One POST of plain text, no retries: the caller knows which answers are worth one."""
        request = urllib.request.Request(url, data=body, method="POST",
                                         headers={"Content-Type": "text/plain"})
        try:
            with urllib.request.urlopen(request, timeout=min(self.timeout, POST_TIMEOUT_S)) as resp:
                return resp.read()
        except urllib.error.HTTPError as exc:
            raise HttpError(url, exc.code, exc.reason) from exc
        except (urllib.error.URLError, OSError, http.client.HTTPException) as exc:
            raise HttpError(url, None, str(getattr(exc, "reason", exc))) from exc


# --- listing ------------------------------------------------------------

@dataclass(frozen=True)
class Listed:
    file: SdFile
    size: int | None        # None: the listing did not say (HTML fallback)


_DEL_ARRAY = re.compile(r"del\(this,\[([^\]]*)\]\)")
_QUOTED = re.compile(r"'([^']+)'")
_HREF = re.compile(r'href="/log/([^"]+)"')


def parse_json_listing(body: bytes) -> list[Listed]:
    """``/logfiles.json``: {"files": [{"path": "20260920/L_143012.bin", "size": 1234}]}"""
    data = json.loads(body)
    return _valid((entry["path"], entry.get("size")) for entry in data.get("files", []))


def parse_html_listing(body: bytes) -> list[Listed]:
    """``/logfiles/`` as rendered by BCLogger::getAllFileLinks(). The badges link
    only the downloadable types; the row's DEL button carries every file of the
    session (I_ and T_ included), so both are collected. Sizes are shown rounded
    there and are not used."""
    text = body.decode("utf-8", "replace")
    paths = set(_HREF.findall(text))
    for array in _DEL_ARRAY.findall(text):
        paths.update(_QUOTED.findall(array))
    return _valid((path, None) for path in sorted(paths))


def _valid(entries) -> list[Listed]:
    out = []
    for path, size in entries:
        try:
            out.append(Listed(sdlayout.parse_path(path), size))
        except sdlayout.BadPath:
            log.debug("ignoring listed path %r", path)
    return out


def fetch_listing(http: Http, base_url: str) -> list[Listed]:
    try:
        return parse_json_listing(http.get(base_url + "/logfiles.json"))
    except HttpError as exc:
        if exc.status != 404:
            raise
    # Firmware without the JSON endpoint: read the HTML page.
    return parse_html_listing(http.get(base_url + "/logfiles/"))


# --- telling the device what is held ----------------------------------------

def have_lines(sizes: dict[str, int]) -> list[str]:
    """{path: size} -> the lines of POST /push/have ("<path> <size>", as in the device's
    /bcpush.txt). What the device could not take is left out: one bad line fails a request."""
    return [f"{path} {size}" for path, size in sorted(sizes.items())
            if 0 < size <= 0xFFFFFFFF and len(path) <= PUSH_PATH_MAX]


def have_batches(lines: list[str]) -> list[list[str]]:
    """Split into requests the device accepts."""
    batches: list[list[str]] = []
    size = 0
    for line in lines:
        length = len(line) + 1
        if not batches or len(batches[-1]) >= HAVE_MAX_LINES or size + length > HAVE_MAX_BYTES:
            batches.append([])
            size = 0
        batches[-1].append(line)
        size += length
    return batches


class Have:
    """``POST /push/have``: tell the bike computer which files it need not push -- the ones
    held here, and those of sessions deleted here -- and ask its push to wait while a pull
    runs (doc/LOGSERVICE.md "Push and pull together"). The device takes a line only if the
    file on its card has exactly that size, so a changed file is still pushed.

    Best effort: nothing here fails a pull. Firmware without the endpoint answers 404 and is
    left alone. ``told`` collects the lines the device has answered, so a caller that keeps
    it sends only what is new.
    """

    def __init__(self, http, base_url: str, told: set[str] | None = None,
                 sleep: Callable[[float], None] = time.sleep):
        self.http = http
        self.url = base_url + "/push/have"
        self.told = set() if told is None else told
        self.supported = True
        self.holding = False            # a hold was asked for and not released yet
        self._sleep = sleep

    def send(self, sizes: dict[str, int] | None = None, hold: int | None = None) -> None:
        """Report {path: size}. ``hold`` > 0: the push starts no new file for that many
        seconds; 0: it may go on (sent with the last lines, so that it knows them first)."""
        batches = have_batches([x for x in have_lines(sizes or {}) if x not in self.told])
        if not batches and hold is not None:
            batches = [[]]
        for i, batch in enumerate(batches):
            last = i == len(batches) - 1
            if not self._post(batch, hold if hold or last else None):
                if hold == 0 and not last:
                    self._post([], 0)           # release it even so
                return
            self.told.update(batch)

    def _post(self, lines: list[str], hold: int | None) -> bool:
        if not self.supported:
            return False
        url = self.url if hold is None else f"{self.url}?hold={hold}"
        body = "".join(line + "\n" for line in lines).encode("ascii")
        if hold:
            self.holding = True         # also if the answer gets lost: release it later
        for attempt in range(1, HAVE_TRIES + 1):
            try:
                answer = self.http.post(url, body)
                break
            except HttpError as exc:
                if exc.status == 404:
                    self.supported = False
                    log.debug("%s: not there (older firmware)", self.url)
                    return False
                if exc.status != 503 or attempt == HAVE_TRIES:
                    log.warning("%d file(s) not reported to the device: %s", len(lines), exc)
                    return False
                self._sleep(HAVE_RETRY_S)
        if hold == 0:
            self.holding = False
        if lines:
            try:
                counts = json.loads(answer)
                log.info("%s: %d file(s) reported: %d newly marked, %d known, %d ignored",
                         self.url, len(lines), counts["marked"], counts["known"], counts["ignored"])
            except (ValueError, KeyError, TypeError):
                log.warning("%s: unexpected answer %r", self.url, answer[:80])
        return True


def _held(storage, device: str, listing: list[Listed]) -> dict[str, int]:
    """Of the files on the card, those held (or deleted) here, with the size held."""
    sizes = storage.held_sizes(device)
    return {e.file.path: sizes[e.file.path] for e in listing
            if e.file.day != sdlayout.WORKDIR and e.file.path in sizes}


# --- one pull -----------------------------------------------------------

@dataclass
class SyncResult:
    listed: int = 0
    fetched: int = 0
    replaced: int = 0
    skipped: int = 0
    failed: int = 0
    bytes: int = 0
    errors: list[str] = field(default_factory=list)
    #: Sessions (stems) seen in CUR/: the running one plus any that LogSessions
    #: has not moved yet. More than one = pull again shortly.
    workdir_sessions: int = 0
    #: index rows of deleted/archived sessions dropped: their files left the card
    purged: int = 0
    #: idle sessions archived because they were deleted on the device itself
    archived_gone: int = 0
    #: files taken from the push inbox before fetching, so they did not have to be
    from_inbox: int = 0

    def summary(self) -> str:
        return (f"{self.listed} listed, {self.fetched} fetched ({self.bytes} byte), "
                f"{self.replaced} replaced, {self.failed} failed"
                + (f", {self.purged} tombstone(s) dropped (gone from the card)" if self.purged else "")
                + (f", {self.archived_gone} idle session(s) archived (deleted on the device)"
                   if self.archived_gone else "")
                + (f", {self.from_inbox} taken from the push inbox first" if self.from_inbox else ""))


Progress = Callable[..., None]


def _needs_fetch(entry: Listed, known: dict) -> bool:
    if entry.file.day == sdlayout.WORKDIR:
        return False
    if entry.file.path in known:
        have = known[entry.file.path]
        if have is None or entry.size is None or have == entry.size:
            return False
    return True


def sync(storage, device: str, base_url: str, http: Http | None = None,
         pause_s: float = DOWNLOAD_PAUSE_S, progress: Progress | None = None,
         have: Have | None = None,
         before_fetch: Callable[[], int] | None = None) -> SyncResult:
    """Fetch everything from one device that is not stored yet.

    ``progress(phase=..., ...)`` is told what is going on, for the status page: phase
    "listing", then "downloading" with name/index/total/bytes_done/bytes_total.
    ``have`` tells the device what is held and makes its push wait meanwhile.
    ``before_fetch`` is called once if something is to be fetched, to take in what has
    arrived another way (the push inbox); it returns how many files it stored.
    """
    http = http or Http()
    note = progress or (lambda **_: None)
    result = SyncResult()
    listing: list[Listed] = []

    def tell(hold: int | None) -> None:
        if have:
            have.send(_held(storage, device, listing), hold)

    tell(HOLD_S)            # before the listing: the push may be about to start
    try:
        note(phase="listing")
        listing = fetch_listing(http, base_url)
        if listing:
            # Tombstones of sessions that are gone from the card are not needed any more.
            # (An empty listing is more likely a card problem than an empty card.)
            on_card = {e.file.path for e in listing}
            result.purged = storage.purge_gone(device, on_card)
            # Idle sessions removed on the device itself (its cleanup): archived without a
            # delete request, which would only fail. Rides gone from the card stay -- keeping
            # them is what the service is for.
            result.archived_gone = archive.archive_gone_idle(storage, device, on_card)
        result.workdir_sessions = len({e.file.stem for e in listing
                                       if e.file.day == sdlayout.WORKDIR})
        known = storage.known_files(device)
        todo = [e for e in listing if _needs_fetch(e, known)]
        if todo and before_fetch:
            result.from_inbox = before_fetch()
            known = storage.known_files(device)
            todo = [e for e in listing if _needs_fetch(e, known)]
        tell(HOLD_S if todo else 0)
        told_at = time.monotonic()
        total_bytes = sum(e.size or 0 for e in todo)
        if todo:
            sessions = len({(e.file.day, e.file.stem) for e in todo})
            log.info("%s: %d file(s) of %d session(s) to fetch%s", device, len(todo), sessions,
                     f", {total_bytes / 1e6:.1f} MB" if total_bytes else "")
        index = 0
        for entry in listing:
            sdfile = entry.file
            if sdfile.day == sdlayout.WORKDIR:
                continue
            result.listed += 1
            if not _needs_fetch(entry, known):
                result.skipped += 1
                continue
            if time.monotonic() - told_at >= HAVE_EVERY_S:
                tell(HOLD_S)
                told_at = time.monotonic()
            index += 1
            note(phase="downloading", name=sdfile.path, index=index, total=len(todo),
                 bytes_done=result.bytes, bytes_total=total_bytes)
            try:
                payload = http.get(f"{base_url}/log/{sdfile.path}")
            except HttpError as exc:
                result.failed += 1
                result.errors.append(str(exc))
                log.warning("%s: %s", device, exc)
                continue
            if entry.size is not None and len(payload) != entry.size:
                # Listed size is from the same moment as the file -- a mismatch means
                # the file changed in between; the next pull takes it.
                result.failed += 1
                result.errors.append(f"{sdfile.path}: size {len(payload)} != listed {entry.size}")
                continue
            if not payload:
                result.skipped += 1
                continue
            put = storage.put_file(device, sdfile, payload, source=base_url, revive=False)
            if put.status == "deleted":     # since the listing: deleted or archived meanwhile
                result.skipped += 1
                continue
            result.bytes += len(payload)
            if put.status == "replaced":
                result.replaced += 1
            elif put.status == "new":
                result.fetched += 1
            log.info("%s: %s %s (%d byte, %d/%d)", device, put.status, sdfile.path, len(payload),
                     index, len(todo))
            if pause_s:
                time.sleep(pause_s)
    finally:
        # What arrived is reported also after a failure, and the push may go on.
        tell(0 if have and have.holding else None)
    return result


# --- mDNS probes ------------------------------------------------------------

def _dns_name(buf: bytes, off: int) -> tuple[str, int]:
    """Read a (possibly compressed) DNS name; returns (name, offset after it)."""
    labels: list[str] = []
    end = None
    for _ in range(128):                    # bounded: no pointer loops
        length = buf[off]
        if length == 0:
            off += 1
            break
        if length & 0xC0 == 0xC0:
            if end is None:
                end = off + 2
            off = ((length & 0x3F) << 8) | buf[off + 1]
            continue
        labels.append(buf[off + 1:off + 1 + length].decode("utf-8", "replace"))
        off += 1 + length
    else:
        raise ValueError("DNS name too long")
    return ".".join(labels), (end if end is not None else off)


def probed_names(packet: bytes) -> set[str]:
    """Names a packet probes for (lower case, without trailing dot): an mDNS
    query with records in the authority section (RFC 6762 8.1). Empty for
    anything else, including malformed packets."""
    try:
        if len(packet) < 12:
            return set()
        flags, qdcount, _an, nscount = (int.from_bytes(packet[i:i + 2], "big")
                                        for i in (2, 4, 6, 8))
        if flags & 0x8000 or not nscount:   # response, or plain query
            return set()
        names, off = set(), 12
        for _ in range(qdcount):
            name, off = _dns_name(packet, off)
            off += 4                        # type, class
            names.add(name.lower().rstrip("."))
        return names
    except (IndexError, ValueError):
        return set()


class ProbeListener:
    """Passive mDNS sniffer on its own socket (SO_REUSEPORT: coexists with
    zeroconf and avahi, every member socket gets the multicast datagrams)."""

    def __init__(self, on_probe: Callable[[set[str], str], None]):
        self.on_probe = on_probe
        self._stop = threading.Event()
        self._sock: socket.socket | None = None
        self._thread: threading.Thread | None = None

    def start(self) -> bool:
        try:
            sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM, socket.IPPROTO_UDP)
            sock.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
            if hasattr(socket, "SO_REUSEPORT"):
                sock.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEPORT, 1)
            sock.bind(("", MDNS_PORT))
            sock.setsockopt(socket.IPPROTO_IP, socket.IP_ADD_MEMBERSHIP,
                            socket.inet_aton(MDNS_GROUP) + socket.inet_aton("0.0.0.0"))
            sock.settimeout(1.0)
        except OSError as exc:
            log.warning("mDNS probe listener unavailable: %s", exc)
            return False
        self._sock = sock
        self._thread = threading.Thread(target=self._run, name="bikelog-probe", daemon=True)
        self._thread.start()
        return True

    def stop(self) -> None:
        self._stop.set()
        if self._thread:
            self._thread.join(timeout=3)
        if self._sock:
            self._sock.close()

    def _run(self) -> None:
        while not self._stop.is_set():
            try:
                packet, (source, _port) = self._sock.recvfrom(9000)
            except socket.timeout:
                continue
            except OSError:
                return
            names = probed_names(packet)
            if names:
                try:
                    self.on_probe(names, source)
                except Exception:
                    log.exception("probe handler failed")


# --- when to pull ---------------------------------------------------------

def _is_address(host: str) -> bool:
    try:
        ipaddress.ip_address(host)
        return True
    except ValueError:
        return False


@dataclass
class Target:
    device: str
    host: str               # mDNS name ("TRGB-BC"), or a DNS name or IPv4 address

    @classmethod
    def parse(cls, spec: str) -> "Target":
        """"device=host", or just "host": filed under its network name."""
        device, sep, host = spec.partition("=")
        if sep:
            return cls(device.strip(), host.strip())
        target = cls("", spec.strip())
        target.device = target.name
        return target

    @property
    def is_address(self) -> bool:
        return _is_address(self.host)

    @property
    def mdns(self) -> bool:
        """Looked up by mDNS: a bare name, or one in .local. Anything else goes to DNS."""
        host = self.host.rstrip(".").lower()
        return "." not in host or host.endswith(".local")

    @property
    def name(self) -> str:
        """The device's network name -- what it probes for and what it pushes under: the
        first label of the host. (An address has none.)"""
        return self.host if self.is_address else self.host.split(".", 1)[0]

    @property
    def label(self) -> str:
        return self.name + ".local" if self.mdns else self.host


def reachable(host: str, port: int = HTTP_PORT, timeout: float = CONNECT_TIMEOUT_S) -> str | None:
    """The address of a DNS name (or literal address) whose web server accepts a connection,
    else None. DNS knows the name also while the device is away."""
    try:
        found = socket.getaddrinfo(host, port, socket.AF_INET, socket.SOCK_STREAM)
    except OSError:
        return None
    for *_, address in found:
        try:
            with socket.create_connection(address, timeout):
                return address[0]
        except OSError:
            continue
    return None


@dataclass
class TargetStatus:
    device: str
    host: str
    online: bool = False
    address: str | None = None
    last_seen: str | None = None
    last_sync: str | None = None
    last_sync_ok: str | None = None
    last_result: dict | None = None
    last_error: str | None = None
    syncing: bool = False
    #: What the pull is doing right now (None when idle): phase "listing" |
    #: "downloading" (name, index, total, bytes_done, bytes_total) | "processing" (detail)
    activity: dict | None = None


def _now_iso() -> str:
    return datetime.datetime.now(datetime.timezone.utc).isoformat(timespec="seconds")


Resolver = Callable[[str], "str | None"]


class DeviceUnavailable(Exception):
    """The device cannot be asked right now (unknown, offline, or busy with a pull)."""


class Puller:
    """Background worker: one thread doing the pulls, zeroconf threads feeding it."""

    def __init__(self, storage, settings, http: Http | None = None,
                 resolver: Resolver | None = None):
        self.storage = storage
        self.settings = settings
        self.http = http or Http()
        self.targets = [Target.parse(spec) for spec in settings.pull_targets]
        self.status = {t.device: TargetStatus(t.device, t.host) for t in self.targets}
        self._resolver = resolver
        self._zc = None
        self._browser = None
        self._probes: ProbeListener | None = None
        self._wake = threading.Event()
        self._stop = threading.Event()
        self._due: dict[str, float] = {}           # device -> monotonic time of a triggered check
        self._retries: dict[str, int] = {}
        self._lock = threading.Lock()
        self._thread: threading.Thread | None = None
        self._mono_sync_ok: dict[str, float] = {}
        self._mono_attempt: dict[str, float] = {}
        #: lines each device has answered to since it appeared (Have.told)
        self._told: dict[str, set[str]] = {}
        self._inbox_stored = 0          # by _collect_inbox() during the running pull

    # --- lifecycle ---

    def start(self) -> None:
        if self.settings.pull_mdns or self._resolver is None:
            self._start_zeroconf()
        if self.settings.pull_mdns:
            probes = ProbeListener(self._on_probe)
            if probes.start():
                self._probes = probes
        self._thread = threading.Thread(target=self._run, name="bikelog-pull", daemon=True)
        self._thread.start()
        log.info("pulling from %s%s",
                 ", ".join(f"{t.device}={t.label} every {self.poll_interval(t):.0f} s"
                           for t in self.targets),
                 " and on mDNS probes/announcements" if self._probes else
                 " and on mDNS announcements" if self._browser else "")
        if self.settings.inbox_enabled:
            for t in self.targets:
                if t.is_address:
                    log.warning("%s: with an address as pull target, files from the push inbox are "
                                "filed under the device's network name, not here -- use its name",
                                t.device)

    def stop(self) -> None:
        self._stop.set()
        self._wake.set()
        if self._thread:
            self._thread.join(timeout=5)
        if self._probes:
            self._probes.stop()
        if self._zc:
            self._zc.close()

    def _start_zeroconf(self) -> None:
        try:
            from zeroconf import ServiceBrowser, Zeroconf
        except ImportError:
            log.warning("zeroconf not installed -- falling back to the system resolver, "
                        "no mDNS trigger")
            return
        self._zc = Zeroconf()
        if self.settings.pull_mdns:
            self._browser = ServiceBrowser(self._zc, "_http._tcp.local.", handlers=[self._on_service])

    def _on_service(self, zeroconf, service_type, name, state_change) -> None:
        # Runs on zeroconf's event loop: only note it and hand over, never block here.
        instance = name.split("." + service_type, 1)[0] if service_type in name else name
        for target in self.targets:
            if instance.lower() == target.name.lower() and state_change.name in ("Added", "Updated"):
                log.info("%s announced via mDNS (%s)", target.device, state_change.name)
                self.trigger(target.device, BOOT_SETTLE_S)

    def _on_probe(self, names: set[str], source: str) -> None:
        for target in self.targets:
            if target.name.lower() + ".local" in names:
                self._told.pop(target.device, None)     # restarted: maybe another card
                if target.device not in self._due:
                    log.info("%s probing for its mDNS name from %s -- (re)started, pulling in %d s",
                             target.device, source, BOOT_SETTLE_S)
                self._retries[target.device] = 0
                self.trigger(target.device, BOOT_SETTLE_S)

    # --- triggers ---

    def trigger(self, device: str | None = None, delay_s: float = 0.0) -> None:
        """Check (and pull from) one device, or all, in delay_s seconds."""
        due = time.monotonic() + delay_s
        with self._lock:
            for dev in ([device] if device else [t.device for t in self.targets]):
                self._due[dev] = min(self._due.get(dev, due), due)
        self._wake.set()

    def poll_interval(self, target: Target) -> float:
        interval = self.settings.pull_interval_s
        return interval if target.mdns else min(interval, DNS_POLL_S)

    def _run(self) -> None:
        next_poll = {t.device: 0.0 for t in self.targets}
        while not self._stop.is_set():
            with self._lock:
                wake_at = min([*next_poll.values(), *self._due.values()])
            self._wake.wait(max(0.0, wake_at - time.monotonic()))
            self._wake.clear()
            if self._stop.is_set():
                return
            now = time.monotonic()
            with self._lock:
                forced = {dev for dev, due in self._due.items() if due <= now}
                for dev in forced:
                    del self._due[dev]
            for target in self.targets:
                polling = now >= next_poll[target.device]
                if polling:
                    next_poll[target.device] = time.monotonic() + self.poll_interval(target)
                if polling or target.device in forced:
                    try:
                        self.check(target, forced=target.device in forced)
                    except Exception:           # never let one bad pull kill the thread
                        log.exception("%s: check failed", target.device)

    # --- one check ---

    def resolve(self, host: str) -> str | None:
        """The device's address, or None if it is not there."""
        if self._resolver:
            return self._resolver(host)
        target = Target(host, host)
        if not target.mdns:
            return reachable(host)
        if self._zc is not None:
            from zeroconf import AddressResolver
            resolver = AddressResolver(target.name + ".local.")
            if resolver.request(self._zc, 3000):
                addresses = resolver.parsed_addresses()
                ipv4 = [a for a in addresses if ":" not in a]
                return (ipv4 or addresses or [None])[0]
            return None
        try:
            return socket.gethostbyname(target.name + ".local")
        except OSError:
            return None

    def check(self, target: Target, forced: bool = False) -> SyncResult | None:
        st = self.status[target.device]
        now = time.monotonic()
        if forced and now - self._mono_attempt.get(target.device, -1e9) < TRIGGER_DEBOUNCE_S:
            return None
        address = self.resolve(target.host)
        if address is None:
            if st.online:
                log.info("%s went offline", target.device)
            st.online = False
            return None
        appeared = not st.online
        if appeared:
            self._told.pop(target.device, None)
        st.online, st.address, st.last_seen = True, address, _now_iso()
        stale = now - self._mono_sync_ok.get(target.device, -1e9) > RESYNC_S
        if not (forced or appeared or stale):
            return None
        result = self._pull(target, address)
        # Again soon if the pull failed (device still booting) or CUR/ still holds a
        # finished session LogSessions is about to move -- bounded, then polling.
        if result is None or result.failed or result.workdir_sessions > 1:
            tries = self._retries.get(target.device, 0)
            if tries < MAX_RETRIES:
                self._retries[target.device] = tries + 1
                self.trigger(target.device, WORKDIR_RETRY_S)
        else:
            self._retries[target.device] = 0
        return result

    def delete_files(self, device: str, paths: list[str]) -> list[tuple[str, bool, str]]:
        """Delete files on the device now (firmware: GET /del/<path below /BIKECOMP/>).
        Raises DeviceUnavailable unless the device answers at this moment -- nothing is
        queued. Returns (path, ok, message) per file. A file that is not on the card any
        more counts as deleted: the firmware answers 404 for it, older firmware 403 like
        for the running session's files -- then the device's listing decides."""
        target = next((t for t in self.targets if t.device == device), None)
        if target is None:
            raise DeviceUnavailable(f"{device}: no pull target for this device")
        st = self.status[device]
        if st.syncing:
            raise DeviceUnavailable(f"{device}: a pull is running, try again in a moment")
        address = self.resolve(target.host)
        if address is None:
            raise DeviceUnavailable(f"{device} ({target.label}) is not reachable")
        base = f"http://{address}"
        out = []
        listed: set[str] | None = None          # fetched on the first 403 only
        for path in paths:
            try:
                self.http.get(f"{base}/del/{urllib.parse.quote(path)}")
                out.append((path, True, "deleted"))
            except HttpError as exc:
                if exc.status is None:          # connection lost: the rest will fail too
                    raise DeviceUnavailable(str(exc)) from exc
                if exc.status == 404:
                    out.append((path, True, "already gone"))
                    continue
                if exc.status == 403 and listed is None:
                    try:
                        listed = {e.file.path for e in fetch_listing(self.http, base)}
                    except HttpError:
                        listed = set()
                if exc.status == 403 and listed and path not in listed:
                    out.append((path, True, "already gone"))
                    continue
                out.append((path, False, str(exc)))
        log.info("%s: deleted %d of %d file(s) on the device", device,
                 sum(1 for _, ok, _ in out if ok), len(out))
        return out

    def _collect_inbox(self) -> int:
        """Take in the push inbox now, so that the pull does not fetch what is already in the
        cloud. Export and analysis follow with those of the pull."""
        from . import inbox                     # imports this module

        try:
            result = inbox.run_once(self.storage, process=False)
        except Exception as exc:                # no Internet, say: fetch from the device
            log.warning("push inbox not collected before the pull: %s", exc)
            return 0
        self._inbox_stored = result.stored if result else 0
        return self._inbox_stored

    def _pull(self, target: Target, address: str) -> SyncResult | None:
        st = self.status[target.device]
        self._mono_attempt[target.device] = time.monotonic()
        st.syncing, st.last_sync = True, _now_iso()
        st.activity = {"phase": "listing", "since": _now_iso()}
        base = f"http://{address}"
        log.info("%s: pulling from %s", target.device, base)

        def note(**activity) -> None:
            st.activity = {"since": (st.activity or {}).get("since", _now_iso()), **activity}

        have = (Have(self.http, base, self._told.setdefault(target.device, set()))
                if self.settings.pull_mark else None)
        self._inbox_stored = 0
        result = None
        try:
            result = sync(self.storage, target.device, base, self.http, progress=note, have=have,
                          before_fetch=self._collect_inbox if self.settings.inbox_enabled else None)
        except Exception as exc:
            st.last_error = str(exc)
            log.warning("%s: pull failed: %s", target.device, exc)
        else:
            st.last_result = asdict(result)
            st.last_error = "; ".join(result.errors[:3]) or None
            if not result.failed:
                st.last_sync_ok = st.last_sync
                self._mono_sync_ok[target.device] = time.monotonic()
            log.info("%s: %s", target.device, result.summary())
        # Also after a failed pull: what came from the inbox is stored.
        changed = bool(self._inbox_stored or (result and (result.fetched or result.replaced)))
        try:
            if changed:
                note(phase="processing", detail="GPX-Export")
                exporter.export_pending(self.storage)
                note(phase="processing", detail="Nextcloud-Abgleich")
                nextcloud.sync_pending(self.storage)
        finally:
            st.syncing, st.activity = False, None
        if changed:
            log.info("%s: new data is ready -- the page asks about the Komoot upload", target.device)
            analysis.refresh(self.storage)
        return result

    def as_dict(self) -> dict:
        return {"enabled": True, "mdns": self._browser is not None,
                "probes": self._probes is not None,
                "interval_s": self.settings.pull_interval_s,
                "targets": [asdict(s) for s in self.status.values()]}
