"""The puller: what it fetches from the device, and when."""

import http.server
import json
import threading
import urllib.parse

import pytest

from bikelogservice import puller as pullmod
from bikelogservice.config import Settings
from bikelogservice.puller import Have, HttpError, Puller, Target, parse_html_listing, sync
from bikelogservice.storage import Storage

# Trimmed from a real /logfiles/ page (BCLogger::getAllFileLinks).
HTML = b"""
<h3>In progress</h3><table><tbody>
<tr><td>#0860<br><span class="badge badge-info">running</span></td><td>
<a class="badge badge-info" href="/log/CUR/L_0860.bin">DATA 1.2 kB</a></td><td></td></tr>
</tbody></table>
<h3>2026-09-27</h3><table><tbody>
<tr><td>16:45:45</td><td><a class="badge badge-info" href="/log/20260927/L_164545.bin">DATA 3 kB</a>
<a class="badge badge-debug" href="/log/20260927/D_164545.log">DEBUG 1 kB</a></td>
<td><a class="btn btn-ghost" href="#" onclick="del(this,['20260927/I_164545.txt','20260927/T_164545.txt','20260927/L_164545.bin','20260927/D_164545.log']);return false;">DEL</a></td></tr>
</tbody></table>
<h3>NO_TIME</h3><table><tbody>
<tr><td>#7</td><td><a class="badge badge-info" href="/log/NO_TIME/L0007.bin">DATA 1 kB</a></td>
<td><a href="#" onclick="del(this,['NO_TIME/L0007.bin']);return false;">DEL</a></td></tr>
</tbody></table>
"""


class FakeDevice:
    """Stands in for Http: serves a file dict, optionally with a JSON listing."""

    def __init__(self, files: dict[str, bytes], json_listing=True, fail=(), have=True):
        self.files = files
        self.json_listing = json_listing
        self.fail = set(fail)
        self.requests: list[str] = []
        self.have = have                        # False: firmware without /push/have
        self.busy = 0                           # that many POSTs are answered 503
        self.manifest: dict[str, int] = {}
        self.posts: list[tuple[int | None, list[str]]] = []     # (hold, lines)
        self.events: list[str] = []             # GETs and POSTs in order

    def post(self, url: str, body: bytes) -> bytes:
        """POST /push/have as the firmware answers it (LogPush.cpp)."""
        parts = urllib.parse.urlsplit(url)
        assert parts.path == "/push/have", url
        if not self.have:
            raise HttpError(url, 404, "Not Found")
        if self.busy:
            self.busy -= 1
            raise HttpError(url, 503, "busy")
        query = urllib.parse.parse_qs(parts.query)
        hold = int(query["hold"][0]) if "hold" in query else None
        lines = body.decode("ascii").splitlines()
        assert len(lines) <= 100 and len(body) <= 4096 and (hold is None or 0 <= hold <= 900)
        counts = {"marked": 0, "known": 0, "ignored": 0}
        for line in lines:
            path, size = line.rsplit(" ", 1)
            if self.manifest.get(path) == int(size):
                counts["known"] += 1
            elif path in self.files and len(self.files[path]) == int(size):
                self.manifest[path] = int(size)
                counts["marked"] += 1
            else:
                counts["ignored"] += 1
        self.posts.append((hold, lines))
        self.events.append(f"post {hold}")
        return json.dumps(dict(counts, hold=hold or 0)).encode()

    def get(self, url: str) -> bytes:
        path = url.split("//", 1)[1].split("/", 1)[1]
        self.requests.append(path)
        self.events.append("get " + path)
        if path == "logfiles.json":
            if not self.json_listing:
                raise HttpError(url, 404, "Not Found")
            return json.dumps({"files": [{"path": p, "size": len(b)}
                                         for p, b in self.files.items()]}).encode()
        if path == "logfiles/":
            return HTML
        if path.startswith("log/"):
            rel = path[4:]
            if rel in self.fail or rel not in self.files:
                raise HttpError(url, 404, "Not Found")
            return self.files[rel]
        raise HttpError(url, 404, "Not Found")


@pytest.fixture
def store(tmp_path):
    s = Storage(Settings(data_dir=tmp_path / "state"))
    yield s
    s.close()


FILES = {
    "20260927/L_164545.bin": b"\xff" * 128,
    "20260927/I_164545.txt": b"start=1758983412\ndist_m=1000\n",
    "20260927/D_164545.log": b"debug\n",
    "CUR/L_0860.bin": b"growing",
}


def test_html_listing_takes_badges_and_delete_arrays():
    paths = {entry.file.path for entry in parse_html_listing(HTML)}
    assert paths == {"CUR/L_0860.bin", "NO_TIME/L0007.bin", "20260927/D_164545.log",
                     "20260927/I_164545.txt", "20260927/L_164545.bin",
                     "20260927/T_164545.txt"}


def test_sync_fetches_everything_but_the_running_session(store):
    device = FakeDevice(FILES)
    result = sync(store, "trgb", "http://bc", device, pause_s=0)
    assert (result.listed, result.fetched, result.failed) == (3, 3, 0)
    assert "log/CUR/L_0860.bin" not in device.requests
    [session] = store.list()
    assert session.summary["dist_m"] == 1000
    assert len(session.files) == 3


def test_second_sync_only_lists(store):
    sync(store, "trgb", "http://bc", FakeDevice(FILES), pause_s=0)
    device = FakeDevice(FILES)
    result = sync(store, "trgb", "http://bc", device, pause_s=0)
    assert (result.fetched, result.skipped) == (0, 3)
    assert device.requests == ["logfiles.json"]


def test_size_change_is_fetched_again(store):
    sync(store, "trgb", "http://bc", FakeDevice(FILES), pause_s=0)
    changed = dict(FILES, **{"20260927/I_164545.txt": b"start=1758983412\ndist_m=12000\n"})
    result = sync(store, "trgb", "http://bc", FakeDevice(changed), pause_s=0)
    assert result.replaced == 1
    assert store.list()[0].summary["dist_m"] == 12000


def test_deleted_session_is_not_fetched_again(store):
    sync(store, "trgb", "http://bc", FakeDevice(FILES), pause_s=0)
    store.delete(store.list()[0].id)
    device = FakeDevice(FILES)
    result = sync(store, "trgb", "http://bc", device, pause_s=0)
    assert result.fetched == 0
    assert store.count() == 0


def test_session_deleted_during_the_pull_is_not_revived(store):
    sync(store, "trgb", "http://bc", FakeDevice(FILES), pause_s=0)
    changed = dict(FILES, **{"20260927/I_164545.txt": b"start=1758983412\ndist_m=12000\n"})

    class Meanwhile(FakeDevice):
        def get(self, url):
            if "/log/" in url:
                store.delete(store.list()[0].id)
            return super().get(url)

    result = sync(store, "trgb", "http://bc", Meanwhile(changed), pause_s=0)
    assert (result.fetched, result.replaced, result.failed) == (0, 0, 0)
    assert store.count() == 0


def test_failed_download_is_retried_on_the_next_sync(store):
    first = sync(store, "trgb", "http://bc",
                 FakeDevice(FILES, fail={"20260927/D_164545.log"}), pause_s=0)
    assert (first.fetched, first.failed) == (2, 1)
    second = sync(store, "trgb", "http://bc", FakeDevice(FILES), pause_s=0)
    assert second.fetched == 1


def test_html_fallback_when_there_is_no_json_listing(store):
    files = {"20260927/L_164545.bin": b"\xff" * 128, "20260927/D_164545.log": b"d\n",
             "20260927/I_164545.txt": b"start=1\n", "20260927/T_164545.txt": b"start 0\n",
             "NO_TIME/L0007.bin": b"\xff" * 64}
    device = FakeDevice(files, json_listing=False)
    result = sync(store, "trgb", "http://bc", device, pause_s=0)
    assert (result.fetched, result.failed) == (5, 0)
    # Without sizes, a known file is not fetched again.
    device = FakeDevice(files, json_listing=False)
    assert sync(store, "trgb", "http://bc", device, pause_s=0).fetched == 0
    assert device.requests == ["logfiles.json", "logfiles/"]


# --- when to pull ---

class FakeResolver:
    def __init__(self):
        self.address = None

    def __call__(self, host):
        return self.address


@pytest.fixture
def bc(store, monkeypatch):
    resolver = FakeResolver()
    settings = Settings(pull=True, pull_mdns=False, pull_targets=["trgb=TRGB-BC"])
    p = Puller(store, settings, http=FakeDevice(FILES), resolver=resolver)
    monkeypatch.setattr(pullmod, "DOWNLOAD_PAUSE_S", 0)
    return p, resolver, Target("trgb", "TRGB-BC")


def test_target_spec():
    assert Target.parse("gravel=TRGB-BC") == Target("gravel", "TRGB-BC")
    assert Target.parse("TRGB-BC") == Target("TRGB-BC", "TRGB-BC")


def test_offline_device_is_not_contacted(bc):
    p, resolver, target = bc
    assert p.check(target) is None
    assert p.http.requests == []
    assert p.status["trgb"].online is False


def test_appearing_device_is_pulled_once(bc):
    p, resolver, target = bc
    resolver.address = "192.168.0.171"
    assert p.check(target).fetched == 3
    st = p.status["trgb"]
    assert st.online and st.address == "192.168.0.171" and st.last_sync_ok
    # Still there at the next poll: nothing to do until it goes away and comes back.
    assert p.check(target) is None
    resolver.address = None
    p.check(target)
    resolver.address = "192.168.0.171"
    assert p.check(target) is not None


def test_mdns_trigger_pulls_even_if_already_online_but_debounced(bc, monkeypatch):
    p, resolver, target = bc
    resolver.address = "192.168.0.171"
    p.check(target)
    # Announcement burst right after the pull: ignored.
    assert p.check(target, forced=True) is None
    p._mono_attempt["trgb"] -= pullmod.TRIGGER_DEBOUNCE_S + 1
    assert p.check(target, forced=True) is not None


def test_mdns_callback_matches_the_instance_name(bc):
    p, resolver, target = bc

    class State:
        name = "Added"
    p._on_service(None, "_http._tcp.local.", "Shelly._http._tcp.local.", State)
    assert not p._due
    p._on_service(None, "_http._tcp.local.", "trgb-bc._http._tcp.local.", State)
    assert set(p._due) == {"trgb"}


# --- probes: the reboot signal ---

def _probe_packet(host="TRGB-BC", response=False, authority=1):
    """What the ESP32 sent on boot (2026-09-27): questions for the service
    instance and the host, ANY/IN, with the claimed records as authority."""
    import struct

    def name(*labels):
        return b"".join(bytes([len(l)]) + l.encode() for l in labels) + b"\0"
    flags = 0x8400 if response else 0
    q1 = name(host, "_http", "_tcp", "local") + struct.pack("!HH", 255, 1)
    host_off = 12 + len(q1)
    q2 = name(host, "local") + struct.pack("!HH", 255, 1)
    q3 = struct.pack("!H", 0xC000 | host_off) + struct.pack("!HH", 255, 1)   # compressed
    head = struct.pack("!6H", 0, flags, 3, 0, authority, 0)
    return head + q1 + q2 + q3 + b"\xc0\x0c" + b"\x00" * 10


def test_probe_is_recognised():
    assert pullmod.probed_names(_probe_packet()) == {"trgb-bc._http._tcp.local", "trgb-bc.local"}


def test_ordinary_queries_and_responses_are_not_probes():
    assert pullmod.probed_names(_probe_packet(authority=0)) == set()
    assert pullmod.probed_names(_probe_packet(response=True)) == set()
    assert pullmod.probed_names(b"\x00" * 5) == set()
    assert pullmod.probed_names(_probe_packet()[:20]) == set()      # truncated


def test_probe_schedules_a_delayed_pull(bc):
    p, resolver, target = bc
    p._on_probe({"shelly.local"}, "192.168.0.9")
    assert not p._due
    p._on_probe({"trgb-bc.local", "trgb-bc._http._tcp.local"}, "192.168.0.171")
    import time
    assert p._due["trgb"] - time.monotonic() > pullmod.BOOT_SETTLE_S - 1


def test_unmoved_session_in_workdir_means_pull_again(bc, store):
    p, resolver, target = bc
    resolver.address = "192.168.0.171"
    p.http = FakeDevice(dict(FILES, **{"CUR/L_0859.bin": b"old", "CUR/D_0859.log": b"d"}))
    result = p.check(target)
    assert result.workdir_sessions == 2          # running 0860 + finished 0859
    assert "trgb" in p._due                      # retry scheduled
    p._due.clear()
    p._mono_attempt["trgb"] -= 100
    p.http = FakeDevice(FILES)                   # LogSessions has moved it
    assert p.check(target, forced=True).workdir_sessions == 1
    assert not p._due


def test_failed_pull_is_retried(bc):
    p, resolver, target = bc
    resolver.address = "192.168.0.171"

    class Down:
        def get(self, url):
            raise HttpError(url, None, "connection refused")

        def post(self, url, body):
            raise HttpError(url, None, "connection refused")
    p.http = Down()
    assert p.check(target) is None
    assert "trgb" in p._due


def test_sync_reports_what_it_is_doing(store):
    seen = []
    sync(store, "trgb", "http://bc", FakeDevice(FILES), pause_s=0, progress=lambda **kw: seen.append(kw))
    assert seen[0]["phase"] == "listing"
    downloads = [s for s in seen if s["phase"] == "downloading"]
    assert [d["index"] for d in downloads] == [1, 2, 3]
    assert all(d["total"] == 3 for d in downloads)
    assert downloads[-1]["bytes_total"] == sum(len(b) for p, b in FILES.items() if not p.startswith("CUR/"))


def test_a_second_sync_downloads_nothing_to_report(store):
    sync(store, "trgb", "http://bc", FakeDevice(FILES), pause_s=0)
    seen = []
    sync(store, "trgb", "http://bc", FakeDevice(FILES), pause_s=0, progress=lambda **kw: seen.append(kw))
    assert [s["phase"] for s in seen] == ["listing"]


def test_the_page_shows_a_running_pull_and_refreshes_itself():
    from bikelogservice import webui
    pull = {"targets": [{"device": "trgb", "host": "TRGB-BC", "online": True, "syncing": True,
                         "last_sync_ok": None, "last_error": None, "last_result": None,
                         "activity": {"phase": "downloading", "name": "20261004/L_122743.bin",
                                      "index": 2, "total": 5, "bytes_done": 1_000_000, "bytes_total": 4_000_000}}]}
    html = webui.index([], pull)
    assert "Abruf l" in html and "Datei 2/5" in html and "L_122743.bin" in html
    assert 'http-equiv="refresh"' in html
    idle = {"targets": [{**pull["targets"][0], "syncing": False, "activity": None}]}
    assert 'http-equiv="refresh"' not in webui.index([], idle)


# --- telling the device what is held (POST /push/have) ------------------------

HELD = {p: len(b) for p, b in FILES.items() if not p.startswith("CUR/")}


def _sync(store, device, **kw):
    return sync(store, "trgb", "http://bc", device, pause_s=0,
                have=Have(device, "http://bc", sleep=lambda _: None), **kw)


def _holds(device):
    return [hold for hold, _ in device.posts]


def test_push_is_held_before_the_listing_and_released_after_the_report(store):
    device = FakeDevice(FILES)
    _sync(store, device)
    assert device.events[:2] == ["post 600", "get logfiles.json"]
    assert device.events[-1] == "post 0"
    assert device.manifest == HELD                      # not the running session
    assert _holds(device)[-1] == 0


def test_what_is_held_already_is_reported_before_fetching_the_rest(store):
    sync(store, "trgb", "http://bc", FakeDevice(FILES), pause_s=0)
    more = dict(FILES, **{"20260928/L_100000.bin": b"\xff" * 64})
    device = FakeDevice(more)
    _sync(store, device)
    download = device.events.index("get log/20260928/L_100000.bin")
    assert device.events[download - 1] == "post 600"
    assert [len(lines) for _, lines in device.posts] == [0, 3, 1]
    assert device.posts[-1] == (0, ["20260928/L_100000.bin 64"])


def test_nothing_to_fetch_releases_the_push_at_once(store):
    sync(store, "trgb", "http://bc", FakeDevice(FILES), pause_s=0)
    device = FakeDevice(FILES)
    _sync(store, device)
    assert _holds(device) == [600, 0]
    assert device.manifest == HELD


def test_deleted_session_is_reported_too(store):
    sync(store, "trgb", "http://bc", FakeDevice(FILES), pause_s=0)
    store.delete(store.list()[0].id)
    device = FakeDevice(FILES)
    _sync(store, device)
    assert device.manifest == HELD


def test_the_held_size_is_reported_so_a_changed_file_is_still_pushed(store):
    sync(store, "trgb", "http://bc", FakeDevice(FILES, json_listing=False), pause_s=0)
    files = {"20260927/L_164545.bin": b"\xff" * 128, "20260927/D_164545.log": b"d\n"}
    sync(store, "trgb", "http://bc", FakeDevice(files), pause_s=0)
    # The summary-like case: the card's file changed, the HTML listing has no sizes.
    device = FakeDevice(dict(files, **{"20260927/D_164545.log": b"changed since\n"}),
                        json_listing=False)
    _sync(store, device)
    assert "20260927/D_164545.log" not in device.manifest
    assert "20260927/L_164545.bin" in device.manifest


def test_failed_files_are_not_reported_and_the_push_is_released(store):
    device = FakeDevice(FILES, fail={"20260927/D_164545.log"})
    _sync(store, device)
    assert set(device.manifest) == set(HELD) - {"20260927/D_164545.log"}
    assert _holds(device)[-1] == 0


def test_the_push_is_released_when_the_pull_breaks(store):
    class Broken(FakeDevice):
        def get(self, url):
            raise HttpError(url, None, "connection lost")

    device = Broken(FILES)
    with pytest.raises(HttpError):
        _sync(store, device)
    assert _holds(device) == [600, 0]


def test_older_firmware_is_asked_once_and_pulled_as_before(store):
    class Counting(FakeDevice):
        asked = 0

        def post(self, url, body):
            self.asked += 1
            return super().post(url, body)

    device = Counting(FILES, have=False)
    assert _sync(store, device).fetched == 3
    assert device.asked == 1


def test_busy_device_is_asked_again_and_a_pull_never_fails_over_it(store):
    device = FakeDevice(FILES)
    device.busy = 2
    _sync(store, device)
    assert device.manifest == HELD
    deaf = FakeDevice(dict(FILES, **{"20260928/D_100000.log": b"x\n"}))
    deaf.busy = 1000
    result = _sync(store, deaf)
    assert (result.fetched, result.failed) == (1, 0)


def test_a_long_pull_renews_the_hold(store, monkeypatch):
    monkeypatch.setattr(pullmod, "HAVE_EVERY_S", 0)
    device = FakeDevice(FILES)
    _sync(store, device)
    assert _holds(device).count(600) >= 4               # start, listing, between the files
    assert _holds(device)[-1] == 0


def test_requests_stay_within_the_device_limits():
    sizes = {f"20260927/D_{i:06d}.log": 4_000_000_000 for i in range(250)}
    sizes["20260927/D_empty.log"] = 0
    sizes["d" * 60 + ".log"] = 5
    batches = pullmod.have_batches(pullmod.have_lines(sizes))
    assert sum(map(len, batches)) == 250
    assert all(len(b) <= 100 and sum(len(x) + 1 for x in b) <= 4096 for b in batches)
    # The longest lines there are: the byte limit splits before the line limit does.
    long = {f"{i:03d}".ljust(pullmod.PUSH_PATH_MAX, "x"): 4_000_000_000 for i in range(100)}
    batches = pullmod.have_batches(pullmod.have_lines(long))
    assert len(batches) == 2 and len(batches[0]) < 100
    assert all(sum(len(x) + 1 for x in b) <= 4096 for b in batches)


def test_only_the_last_request_releases_the_push():
    files = {f"20260927/D_{i:06d}.log": b"x" for i in range(150)}
    device = FakeDevice(files)
    have = Have(device, "http://bc")
    have.send({p: 1 for p in files}, 600)
    assert _holds(device) == [600, 600]
    device.posts.clear()
    have.told.clear()
    have.send({p: 1 for p in files}, 0)
    assert _holds(device) == [None, 0]
    device.posts.clear()
    have.send({p: 1 for p in files})                    # all told already
    assert device.posts == []


def test_files_from_the_push_inbox_are_not_fetched(store):
    from bikelogservice.sdlayout import parse_path

    calls = []

    def inbox_pass():
        calls.append(True)
        for path in ("20260927/L_164545.bin", "20260927/D_164545.log"):
            store.put_file("trgb", parse_path(path), FILES[path], source="inbox:" + path)
        return 2

    device = FakeDevice(FILES)
    result = _sync(store, device, before_fetch=inbox_pass)
    assert (result.from_inbox, result.fetched) == (2, 1)
    assert [r for r in device.requests if r.startswith("log/")] == ["log/20260927/I_164545.txt"]
    assert device.manifest == HELD
    _sync(store, FakeDevice(FILES), before_fetch=inbox_pass)    # nothing missing: not asked
    assert len(calls) == 1


def test_puller_takes_the_inbox_first_and_processes_it(store, monkeypatch):
    from bikelogservice import analysis, exporter, inbox
    from bikelogservice.sdlayout import parse_path

    done = []
    monkeypatch.setattr(exporter, "export_pending", lambda s: done.append("export"))
    monkeypatch.setattr(analysis, "refresh", lambda s: done.append("analysis"))

    def run_once(s, process=True):
        assert process is False
        for path, payload in FILES.items():
            if not path.startswith("CUR/"):
                s.put_file("trgb", parse_path(path), payload, source="inbox:" + path)
        return inbox.InboxResult(files=3, stored=3)

    monkeypatch.setattr(inbox, "run_once", run_once)
    resolver = FakeResolver()
    resolver.address = "192.168.0.171"
    settings = Settings(pull=True, pull_mdns=False, nextcloud_url="https://cloud.example",
                        nextcloud_user="bike", nextcloud_password="pw", nextcloud_inbox="Inbox")
    p = Puller(store, settings, http=FakeDevice(FILES), resolver=resolver)
    result = p.check(Target("trgb", "TRGB-BC"))
    assert (result.from_inbox, result.fetched) == (3, 0)
    assert done == ["export", "analysis"]


def test_unreachable_inbox_does_not_stop_the_pull(store, monkeypatch):
    from bikelogservice import inbox

    def run_once(s, process=True):
        raise OSError("no Internet")

    monkeypatch.setattr(inbox, "run_once", run_once)
    resolver = FakeResolver()
    resolver.address = "192.168.0.171"
    settings = Settings(pull=True, pull_mdns=False, nextcloud_url="https://cloud.example",
                        nextcloud_user="bike", nextcloud_password="pw", nextcloud_inbox="Inbox")
    p = Puller(store, settings, http=FakeDevice(FILES), resolver=resolver)
    assert p.check(Target("trgb", "TRGB-BC")).fetched == 3


def test_reporting_can_be_switched_off(bc):
    p, resolver, target = bc
    p.settings.pull_mark = False
    resolver.address = "192.168.0.171"
    p.check(target)
    assert p.http.posts == []
    assert Settings.from_env({"BIKELOG_PULL_MARK": "0"}).pull_mark is False
    assert Settings.from_env({}).pull_mark is True


def test_everything_is_reported_again_after_the_device_was_away(bc):
    p, resolver, target = bc
    resolver.address = "192.168.0.171"
    p.check(target)
    assert p.http.manifest == HELD

    def pull_again():
        p.http.posts.clear()
        p._mono_sync_ok.clear()                         # as after RESYNC_S
        p._mono_attempt.clear()
        p.check(target)
        return sum(len(lines) for _, lines in p.http.posts)

    assert pull_again() == 0
    resolver.address = None
    p.check(target)
    resolver.address = "192.168.0.171"
    assert pull_again() == 3
    p._on_probe({"trgb-bc.local"}, "192.168.0.171")     # restarted
    assert pull_again() == 3


def test_http_post_sends_plain_text():
    seen = []

    class Handler(http.server.BaseHTTPRequestHandler):
        def do_POST(self):
            body = self.rfile.read(int(self.headers["Content-Length"]))
            seen.append((self.path, self.headers["Content-Type"], body))
            self.send_response(200 if self.path.startswith("/push/have") else 503)
            self.send_header("Content-Length", "2")
            self.end_headers()
            self.wfile.write(b"{}")

        def log_message(self, *args):
            pass

    server = http.server.HTTPServer(("127.0.0.1", 0), Handler)
    threading.Thread(target=server.serve_forever, daemon=True).start()
    base = f"http://127.0.0.1:{server.server_port}"
    try:
        client = pullmod.Http(timeout=5)
        assert client.post(base + "/push/have?hold=600", b"") == b"{}"
        client.post(base + "/push/have", b"a/b.log 1\n")
        with pytest.raises(HttpError) as exc:
            client.post(base + "/other", b"")
        assert exc.value.status == 503
    finally:
        server.shutdown()
        server.server_close()
    assert seen[0] == ("/push/have?hold=600", "text/plain", b"")
    assert seen[1] == ("/push/have", "text/plain", b"a/b.log 1\n")


# --- targets in other networks ------------------------------------------------

def test_targets_with_dns_names():
    bare = Target.parse("trgb=TRGB-BC")
    assert bare.mdns and bare.name == "TRGB-BC" and bare.label == "TRGB-BC.local"
    local = Target.parse("trgb=TRGB-BC.local")
    assert local.mdns and local.name == "TRGB-BC" and local.label == "TRGB-BC.local"
    dns = Target.parse("trgb=TRGB-BC.example.internal")
    assert not dns.mdns and dns.name == "TRGB-BC" and dns.label == "TRGB-BC.example.internal"
    assert Target.parse("TRGB-FL.example.internal").device == "TRGB-FL"
    address = Target.parse("trgb=192.0.2.7")
    assert address.is_address and not address.mdns and address.name == "192.0.2.7"


def test_pushed_files_of_a_dns_target_are_filed_under_its_device():
    from bikelogservice import inbox

    settings = Settings(pull_targets=["trgb=TRGB-BC.example.internal"])
    assert inbox.device_for(settings, "TRGB-BC") == "trgb"
    assert inbox.device_for(settings, "TRGB-FL") == "TRGB-FL"


def test_dns_targets_are_polled_more_often_and_probes_still_match(store):
    settings = Settings(pull=True, pull_mdns=False,
                        pull_targets=["trgb=TRGB-BC.example.internal", "fl=TRGB-FL"])
    p = Puller(store, settings, resolver=FakeResolver())
    dns, bare = p.targets
    assert (p.poll_interval(dns), p.poll_interval(bare)) == (pullmod.DNS_POLL_S, 120)
    p._on_probe({"trgb-bc.local"}, "192.0.2.7")
    assert set(p._due) == {"trgb"}


def test_a_dns_target_is_there_when_its_web_server_answers(monkeypatch):
    import socket

    listener = socket.socket()
    listener.bind(("127.0.0.1", 0))
    listener.listen()
    port = listener.getsockname()[1]
    assert pullmod.reachable("127.0.0.1", port, 2) == "127.0.0.1"
    listener.close()
    assert pullmod.reachable("127.0.0.1", port, 2) is None
    asked = []
    monkeypatch.setattr(pullmod, "reachable", lambda host: asked.append(host) or "192.0.2.7")
    p = Puller(None, Settings(pull_targets=["trgb=TRGB-BC.example.internal"]))
    assert p.resolve("TRGB-BC.example.internal") == "192.0.2.7"
    assert asked == ["TRGB-BC.example.internal"]
