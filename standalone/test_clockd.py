"""Exercise the real HTTP handlers, scheduler and alarm state without touching hardware."""
import copy
import http.client
import io
import json
import os
from pathlib import Path
import random
import sys
import tempfile
import threading
import unittest
from datetime import datetime
from unittest import mock

ROOT = Path(__file__).resolve().parent
USR = ROOT / "overlay/usr/local"
sys.path[:0] = [str(USR / "bin"), str(USR / "lib/smartclock")]
import clockd as d


class TestClock(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        for key, val in list(vars(d).items()):
            if isinstance(val, str) and val.startswith(("/data/", "/run/clock/")):
                self.replace(key, temp.name + "/" + os.path.basename(val))
        self.replace("BUILTINS", str(ROOT.parent / "rootfs-overlay/usr/local/share/clock/sounds"))
        self.replace("get_volume", lambda: 41)
        self.replace("recover_player", mock.Mock(return_value=False))
        self.replace("set_volume", mock.Mock())
        self.replace("get_wlan_ip", lambda: "")
        self.replace("spotify_api", mock.Mock(return_value=(204, None)))
        self.real_worker = d.ring_worker
        self.replace("ring_worker", mock.Mock())
        self.replace("alarm_runtime", dict(d.alarm_runtime))
        self.replace("config", copy.deepcopy(d.DEFAULT_CONFIG))
        self.replace("sessions", {})
        self.replace("PAIR_UNTIL", d.time.monotonic() + 300)
        self.replace("pair_attempts", [])
        self.replace("pending", [])
        self.replace("fired", set())
        self.replace("sleeping", [])
        os.mkdir(d.SOUNDS_DIR)
        self.server = d.ReusableTCPServer(("127.0.0.1", 0), d.ClockHandler)
        self.server.local = True
        self.addCleanup(self.server.server_close)
        threading.Thread(target=self.server.serve_forever, args=(.01,), daemon=True).start()
        self.addCleanup(self.server.shutdown)

    def replace(self, key, val):
        patch = mock.patch.object(d, key, val)
        patch.start()
        self.addCleanup(patch.stop)

    def request(self, path, body=None, headers=None, expected=200):
        conn = http.client.HTTPConnection(*self.server.server_address, timeout=4)
        self.addCleanup(conn.close)
        conn.request("GET" if body is None else "POST", "/api/" + path,
                     None if body is None else json.dumps(body),
                     {"Content-Type": "application/json", **(headers or {})})
        res = conn.getresponse()
        self.cookie = res.getheader("Set-Cookie")
        data = json.loads(res.read())
        self.assertEqual(res.status, expected, data)
        return data

    def test_math(self):
        rng = random.Random(321)
        for k, count in d.math_challenge.COUNT.items():
            for _ in range(1000):
                items = d.math_challenge.make_challenge(k, rng)
                self.assertEqual(len(items), count)
                self.assertEqual(len({v for _, v in items}), count)
                for q, v in items:
                    self.assertGreater(v, 0)
                    self.assertLess(v, 1000)
                    self.assertEqual(eval(q.replace("×", "*").replace("−", "-")), v)

    def test_snooze_then_solve(self):
        d.trigger_alarm(dict(d.config["alarms"][0], math="hard"))
        self.assertFalse(d.stop_alarm()["ok"])
        self.assertTrue(d.snooze_alarm()[0])
        self.assertEqual(d.alarm_runtime["snoozes_left"], 0)
        self.assertFalse(d.stop_alarm()["ok"])
        when = datetime.fromtimestamp(d.alarm_runtime["snooze_until"])
        d.scheduler_tick(when)
        self.assertFalse(d.snooze_alarm()[0])
        self.assertFalse(d.trigger_alarm(d.config["alarms"][2]))
        first = d.alarm_runtime["math_problems"][0]
        for _ in range(3):
            self.assertFalse(d.submit_math_answer(0)["correct"])
        self.assertNotEqual(d.alarm_runtime["math_problems"][0], first)
        for i, (_, value) in enumerate(list(d.alarm_runtime["math_problems"])):
            self.assertEqual(d.submit_math_answer(value)["done"], i == 2)
        self.assertEqual(d.alarm_runtime["state"], "idle")
        d.set_volume.assert_called_with(41, from_player=False)

    def test_wifi_local_only(self):
        self.server.local = False
        self.request("ui/wifi", {"action": "scan"}, expected=401)
        self.request("pair", {"code": d.PAIR_CODE})
        self.request("ui/wifi", {"action": "connect"}, {"Cookie": self.cookie.split(";")[0]}, 403)

    def test_phone_stop(self):
        d.trigger_alarm(dict(d.config["alarms"][0], math="medium"))
        body = {"action": "stop", "source": "web", "occurrence": d.alarm_runtime["occurrence"]}
        self.assertFalse(self.request("alarms/action", body)["ok"])
        self.server.local = False
        self.request("state", expected=401)
        self.request("alarms/action", body, expected=401)
        self.request("pair", {"code": "invalid"}, expected=403)
        code = d.PAIR_CODE
        self.assertTrue(self.request("pair", {"code": code})["ok"])
        cookie = {"Cookie": self.cookie.split(";")[0]}
        self.request("alarms/action", body, {**cookie, "Origin": "https://example.com"}, 403)
        self.assertTrue(self.request("alarms/action", body, cookie)["ok"])
        self.assertEqual(d.alarm_runtime["state"], "idle")

    def test_builtin_timeout_and_unlimited_snooze(self):
        d.trigger_alarm(d.config["alarms"][0])
        for _ in range(3):
            self.assertTrue(d.snooze_alarm()[0])
            d.scheduler_tick(datetime.fromtimestamp(d.alarm_runtime["snooze_until"]))
        expires = d.alarm_runtime["expires_at"]
        self.assertAlmostEqual(expires - d.time.time(), 1800, delta=2)
        d.scheduler_tick(datetime.fromtimestamp(expires))
        self.assertEqual(d.alarm_runtime["state"], "idle")

    def test_music_rings_until_manual_snooze_or_stop(self):
        for fields in ({"source_type": "spotify", "spotify_uri": "spotify:track:x"},
                       {"source_type": "spotify", "spotify_uri": "spotify:playlist:x"},
                       {"sound_file": "Morning.mp3"}):
            with self.subTest(fields=fields):
                a = dict(d.config["alarms"][0], **fields)
                self.assertTrue(d.trigger_alarm(a))
                later = int(d.time.time())
                for action in ("snooze", "stop"):
                    later += 7200
                    occurrence = d.alarm_runtime["occurrence"]
                    event = d.alarm_runtime["stop_event"]
                    d.scheduler_tick(datetime.fromtimestamp(later))
                    self.assertEqual(d.alarm_runtime["state"], "ringing")
                    self.assertEqual(d.alarm_runtime["occurrence"], occurrence)
                    self.assertFalse(event.is_set())
                    with mock.patch.object(d.time, "time", return_value=later):
                        result = self.request("alarms/action", {"action": action, "occurrence": occurrence})
                    self.assertTrue(result["ok"])
                    self.assertTrue(event.is_set())
                    d.scheduler_tick(datetime.fromtimestamp(later + 539))
                    if action == "snooze":
                        self.assertEqual(d.alarm_runtime["state"], "snoozed")
                        d.scheduler_tick(datetime.fromtimestamp(later + 540))
                        self.assertEqual(d.alarm_runtime["state"], "ringing")
                        self.assertNotEqual(d.alarm_runtime["occurrence"], occurrence)
                d.scheduler_tick(datetime.fromtimestamp(later + 540))
                self.assertEqual(d.alarm_runtime["state"], "idle")

    def test_unanswered_music_does_not_queue_itself_or_stack_missed_days(self):
        first, second, old = d.config["alarms"]
        first.update(enabled=True, days="Every day", hour=7, minute=0,
                     source_type="spotify", spotify_uri="spotify:playlist:x")
        second.update(enabled=True, days="Every day", hour=7, minute=5)
        old.update(enabled=True, days="Mon", hour=7, minute=10)
        for day in (5, 6, 7):  # Monday through Wednesday
            for minute in (0, 5, 10):
                d.scheduler_tick(datetime(2026, 1, day, 7, minute))
                self.assertEqual(d.alarm_runtime["alarm_id"], 1)
        self.assertTrue(d.stop_alarm()["ok"])
        now = datetime(2026, 1, 7, 7, 11)
        d.scheduler_tick(now)
        self.assertEqual(d.alarm_runtime["alarm_id"], 2)
        self.assertTrue(d.stop_alarm()["ok"])
        d.scheduler_tick(now)
        self.assertEqual(d.alarm_runtime["state"], "idle")
        d.scheduler_tick(datetime(2026, 1, 8, 7, 0))
        self.assertEqual(d.alarm_runtime["alarm_id"], 1)

    def test_next_day_trigger_during_music_does_not_undo_stop(self):
        d.config["alarms"][0].update(enabled=True, days="Every day", hour=7, minute=0,
                                     sound_file="Morning.mp3")
        d.scheduler_tick(datetime(2026, 1, 1, 7))
        d.scheduler_tick(datetime(2026, 1, 2, 7))
        self.assertTrue(d.stop_alarm()["ok"])
        d.scheduler_tick(datetime(2026, 1, 2, 7, 0, 1))
        self.assertEqual(d.alarm_runtime["state"], "idle")

    def test_case_taps_do_not_snooze_music(self):
        path = ROOT / "overlay/etc/clock/keys.conf"
        actions = dict(line.split("=", 1) for line in path.read_text().splitlines()
                       if line and not line.startswith("#"))
        for tap in ("TAP", "DOUBLE_TAP"):
            self.assertNotIn("clock-alarm", actions[tap])
        self.assertIn("autobright", actions["DOUBLE_TAP"])
        for button in ("VOLUP", "VOLDOWN", "BOTH"):
            self.assertIn("clock-alarm button", actions[button])

    def test_once_and_simultaneous(self):
        for a in d.config["alarms"][:2]:
            a.update(enabled=True, days="Once", hour=7, minute=30)
        now = datetime(2026, 1, 1, 7, 30)
        for i in (1, 2):
            d.scheduler_tick(now)
            self.assertEqual(d.alarm_runtime["alarm_id"], i)
            self.assertFalse(d.config["alarms"][i-1]["enabled"])
            d.stop_alarm()
        d.scheduler_tick(now)
        self.assertEqual(d.alarm_runtime["state"], "idle")

    def test_bad_input_and_roundtrip(self):
        for field in ({"hour": 24}, {"volume": "loud"}, {"math": "wrong"}, {"minute": -2},
                      {"days": "xxx"}, {"source_type": "spotify"}, {"sound_file": "../bad.wav"}):
            self.request("alarms", {"id": 1, **field}, expected=400)
        self.request("alarms", {"id": 1, "math": "easy", "volume": 35})
        self.request("alarms", {"id": 1, "enabled": True})
        for face in d.VALID_FACES:
            self.request("settings", {"face": face, "clock_anim": False})
            self.assertIn("face=" + face + "\n", Path(d.UI_SETTINGS_FILE).read_text())
        self.assertEqual(len(d.VALID_FACES), 71)
        for value, kept in (("tl,off,bl,br", True), ("tl,tl,bl,br", False), ("tl,tr,bl", False), ("xx,tr,bl,br", False),
                            (7, False), ("auto\nface=float", False), ("off,off,off,off", True), ("auto", True)):
            before = d.config["info"]
            self.request("settings", {"info": value})
            self.assertEqual(d.config["info"], value if kept else before)
            self.assertIn(f"info={d.config['info']}\n", Path(d.UI_SETTINGS_FILE).read_text())
        self.assertTrue(d.TWO_VERSIONS < d.VALID_FACES)
        self.assertIn("|easy|35|30", Path(d.UI_ALARMS_FILE).read_text())
        d.load_config()
        self.assertTrue(d.config["alarms"][0]["enabled"])
        self.assertFalse(d.config["clock_anim"])
        self.assertEqual(d.config["alarms"][0]["volume"], 35)
        for _ in range(3):
            self.request("alarms", {"id": 0})
        self.request("alarms", {"id": 0}, expected=400)

    def test_versions(self):
        def shown():
            return next(line for line in Path(d.UI_SETTINGS_FILE).read_text().splitlines() if line.startswith("v2_faces="))
        self.request("settings", {"face": "ferro"})
        self.assertEqual(shown(), "v2_faces=")  # nothing changes with an update
        for face in ("sand", "ferro", "ferro"):
            self.request("settings", {"face": face, "version": 2})
        self.assertEqual((d.config["face"], shown()), ("ferro", "v2_faces=ferro,sand"))
        self.request("settings", {"face": "sand"})  # each one remembers
        self.request("settings", {"accent": "#ffffff"})
        self.request("settings", {"face": "ferro", "version": 1})
        d.load_config()
        self.assertEqual((d.config["face"], d.config["v2_faces"], shown()), ("ferro", ["sand"], "v2_faces=sand"))
        for wrong in ({"face": "nixie", "version": 2}, {"version": 2}, {"face": "sand", "version": 3}, {"face": "sand", "version": "2"}):
            self.request("settings", wrong, expected=400)
        self.assertEqual((d.config["face"], d.config["v2_faces"]), ("ferro", ["sand"]))
        for broken in ("ferro", None, ["x\nface=koi", 7, [], "sand"]):  # an edited or damaged file
            d.config["v2_faces"] = broken
            d.save_config_locked()
            self.assertEqual(shown(), "v2_faces=sand" if isinstance(broken, list) else "v2_faces=")
        page = (ROOT / "overlay/usr/local/share/smartclock/web_ui.html").read_text()
        self.assertEqual(set(page.split("TWO_VERSIONS = '")[1].split("'")[0].split()), d.TWO_VERSIONS)
        thumbs = ROOT / "overlay/usr/local/share/clock/thumbs"
        for face in d.TWO_VERSIONS:
            for kind in ("", "_v2", "_large", "_v2_large"):
                self.assertTrue((thumbs / f"{face}{kind}.png").is_file())

    def test_spotify(self):
        self.assertFalse(self.request("spotify/like", {"track_uri": "spotify:track:x"})["ok"])
        d.spotify_api.return_value = (200, {"items": [{"uri": "spotify:playlist:x", "can_edit": True}]})
        self.assertTrue(self.request("spotify/playlists")["items"][1]["can_edit"])
        stop = threading.Event()
        def call(path, *args, **kwargs):
            if path == "/player/play":
                stop.set()
            return 200, {}
        d.spotify_api.reset_mock()
        d.spotify_api.side_effect = call
        d.spotify_alarm({"spotify_uri": "spotify:playlist:x", "daily_new_song": True}, stop)
        self.assertEqual([c.args[0] for c in d.spotify_api.call_args_list],
                         ["/player/repeat_track", "/player/shuffle_context", "/player/play"])

    def test_offline_and_broken_audio_fallback(self):
        self.replace("volume_ramp_worker", mock.Mock())
        stop = threading.Event()
        sounds = []
        def play(name, event):
            sounds.append(name)
            if name == "chime.wav":
                event.set()
                return True
            return False
        self.replace("play_local_sound_once", play)
        a = dict(d.config["alarms"][0], source_type="spotify", spotify_uri="spotify:playlist:test",
                 fallback_sound="missing.mp3")
        self.real_worker(a, stop)
        self.assertEqual(sounds, ["missing.mp3", "chime.wav"])

    def test_mid_song_stall(self):
        a = dict(d.config["alarms"][0], source_type="spotify", spotify_uri="spotify:track:test")
        stop = mock.Mock()
        stop.wait.return_value = False
        stop.is_set.return_value = False
        status = (200, {"track": {"uri": a["spotify_uri"], "position": 300}})
        d.spotify_api.side_effect = [(200, {}), status, (200, {}), status, (200, {}), (200, {"paused": True})]
        with mock.patch.object(d.time, "monotonic", side_effect=[0, 1, 2, 8, 9]):
            d.spotify_alarm(a, stop)
            self.assertTrue(d.prepare_local_audio(stop))
        self.assertEqual([c.args[0] for c in d.spotify_api.call_args_list],
                         ["/player/play", "/status", "/player/repeat_track", "/status", "/player/pause", "/status"])
        self.assertTrue(d.alarm_runtime["started_spotify"])
        d.spotify_api.side_effect = [(200, {}), (200, {"paused": True}), (200, {})]
        with d.alarm_lock:
            self.assertTrue(d.silence_locked())
        self.assertEqual(d.spotify_api.call_args.args, ("/player/repeat_track", "POST", {"repeat_track": False}))
        self.assertIsNone(d.alarm_runtime["spotify_repeat"])

    def test_snooze_does_not_block_a_second_alarm(self):
        d.trigger_alarm(dict(d.config["alarms"][0], math="hard"))
        self.assertTrue(d.snooze_alarm()[0])
        first_deadline = d.alarm_runtime["snooze_until"]
        second = datetime.fromtimestamp(first_deadline - 240)
        d.config["alarms"][1].update(enabled=True, days="Once", hour=second.hour, minute=second.minute)
        d.scheduler_tick(second)
        self.assertEqual(d.alarm_runtime["alarm_id"], 2)
        self.assertTrue(d.stop_alarm()["ok"])
        self.assertEqual(d.alarm_runtime["state"], "snoozed")
        d.scheduler_tick(datetime.fromtimestamp(first_deadline))
        self.assertEqual(d.alarm_runtime["state"], "ringing")
        self.assertEqual(d.alarm_runtime["alarm_id"], 1)
        self.assertEqual(d.alarm_runtime["snoozes_left"], 0)
        self.assertFalse(d.stop_alarm()["ok"])

    def test_changed_queue_and_stale_stop(self):
        for a in d.config["alarms"]:
            a.update(enabled=True, days="Every day", hour=7, minute=30)
        now = datetime(2026, 1, 1, 7, 30)
        d.scheduler_tick(now)
        stale = {"action": "stop", "occurrence": d.alarm_runtime["occurrence"]}
        self.request("alarms/action", stale)
        self.request("alarms/delete", {"id": 2})
        self.request("alarms", {"id": 3, "enabled": False})
        d.scheduler_tick(now)
        self.assertEqual(d.alarm_runtime["state"], "idle")
        d.trigger_alarm(d.config["alarms"][0])
        self.request("alarms/action", stale, expected=400)
        self.assertEqual(d.alarm_runtime["state"], "ringing")

    def test_failed_pause_retains_ownership(self):
        d.trigger_alarm(dict(d.config["alarms"][0], source_type="spotify",
                             spotify_uri="spotify:playlist:x", math="easy"))
        d.alarm_runtime["started_spotify"] = True
        d.spotify_api.return_value = (200, {"stopped": False, "paused": False})
        self.assertFalse(d.snooze_alarm()[0])
        self.assertFalse(d.alarm_runtime["stop_event"].is_set())
        self.assertEqual(d.alarm_runtime["snoozes_left"], 1)
        self.assertFalse(d.stop_alarm(True)["ok"])
        self.assertTrue(d.alarm_runtime["started_spotify"])
        self.assertEqual(d.alarm_runtime["state"], "ringing")
        d.spotify_api.return_value = (200, {"paused": True})
        self.assertTrue(d.stop_alarm(True)["ok"])
        self.assertFalse(d.alarm_runtime["started_spotify"])

    def test_play_command_loses_priority_to_alarm(self):
        def start_alarm(path, *args, **kwargs):
            if path == "/player/shuffle_context":
                d.trigger_alarm(d.config["alarms"][0])
            return 200, {}
        d.spotify_api.side_effect = start_alarm
        self.request("spotify/play", {"uri":"spotify:playlist:x", "shuffle":True}, expected=400)
        self.assertNotIn("/player/play", [call.args[0] for call in d.spotify_api.call_args_list])

    def test_track_names_wait_for_visible_rows(self):
        tracks = [{"uri": "spotify:track:" + str(i), "track": {"name": str(i)}} for i in range(16)]
        partial = copy.deepcopy(tracks)
        partial[15]["track"] = None
        d.spotify_api.side_effect = [(200, {"ready": True, "tracks": t}) for t in [partial, tracks]]
        with mock.patch.object(d.time, "sleep"):
            names = d.fetch_context_tracks("spotify:playlist:example")
        self.assertEqual(names[-1]["name"], "15")
        self.assertEqual(d.spotify_api.call_count, 2)

    def test_spotify_cold_start_and_context_aliases(self):
        for requested, reported in [
            ("spotify:collection:tracks", "spotify:user:listener:collection"),
            ("spotify:playlist:abc", "spotify:user:listener:playlist:abc"),
        ]:
            with self.subTest(uri=requested):
                stop = mock.Mock()
                stop.wait.side_effect = [False, False, False, True]
                stop.is_set.side_effect = lambda: stop.wait.call_count >= 4
                def status(position):
                    return 200, {"context_uri": reported,
                                 "track": {"uri": "spotify:track:t", "position": position}}
                d.spotify_api.reset_mock()
                d.spotify_api.side_effect = [(200, {})] * 3 + [
                    (200, {"buffering": True}), status(100), (200, {}), status(1100)]
                with mock.patch.object(d.time, "monotonic", side_effect=[0, 9, 12, 12, 16, 16]):
                    d.spotify_alarm({"spotify_uri": requested, "daily_new_song": True}, stop)
                self.assertEqual(stop.wait.call_count, 4)
                self.assertEqual(d.spotify_api.call_args_list[0].args[2], {"repeat_track": False})
                self.assertEqual(d.spotify_api.call_args_list[2].kwargs["timeout"], 10)
                self.assertEqual(d.spotify_uri(reported), requested)

    def test_phone_search_errors(self):
        for status in (204, 404, 429, 503):
            d.spotify_api.return_value = status, {}
            response = self.request("spotify/search?q=test", expected=503)
            self.assertEqual(response["error"], d.search_error(status))

    def test_power_loss_recovery(self):
        d.config["alarms"][0]["enabled"] = True
        d.save_config_locked()
        p = Path(d.CONFIG_FILE)
        p.write_bytes(b"{")
        d.load_config()
        self.assertTrue(d.config["alarms"][0]["enabled"])
        self.assertTrue(list(p.parent.glob(p.name + ".bad-*")))
        Path(d.PAIR_FILE).write_bytes(b"")
        d.load_sessions()
        self.assertEqual(d.sessions, {})

    def test_expired_code_and_pairing_limits(self):
        self.server.local = False
        d.PAIR_UNTIL = 0
        for _ in range(6):
            self.request("pair", {"code": d.PAIR_CODE}, expected=403)
        self.request("pair", {"code": d.PAIR_CODE}, expected=429)
        self.assertFalse(d.sessions)

    def test_sessions(self):
        self.server.local = False
        phones = []
        for name in ["Red", "Blue"]:
            self.request("pair", {"code": d.PAIR_CODE, "name": name})
            self.assertIn("Secure; HttpOnly; SameSite=Strict", self.cookie)
            phones.append({"Cookie": self.cookie.split(";")[0]})
        self.assertNotEqual(*phones)
        self.assertNotIn(phones[0]["Cookie"].split("=")[1], Path(d.PAIR_FILE).read_text())
        d.load_sessions()
        self.request("state", headers=phones[0])
        device = next(iter(d.sessions.values()))["id"]
        self.request("phones/revoke", {"id": device}, phones[1], 404)
        self.server.local = True
        self.request("phones/revoke", {"id": device})
        self.server.local = False
        self.request("state", headers=phones[0], expected=401)
        self.request("state", headers=phones[1])
        with mock.patch.object(d.time, "time", return_value=d.time.time() + d.SESSION_TTL):
            self.request("state", headers=phones[1], expected=401)
        self.request("logout", {}, phones[1])
        self.request("state", headers=phones[1], expected=401)

    def test_weather_opt_in(self):
        self.replace("http_json", mock.Mock())
        self.assertFalse(d.fetch_weather_once())
        d.http_json.assert_not_called()
        self.request("settings", {"location": {"lat": 21.1234, "lon": 35.9123, "city": "Test"}})
        self.assertEqual(d.config["location"]["lat"], 21.12)
        self.request("settings", {"weather_off": True})
        self.assertFalse(d.fetch_weather_once())
        d.http_json.assert_not_called()

    def test_weather_off_discards_cache_and_in_flight_response(self):
        self.request("settings", {"location": {"lat": 15, "lon": 10, "city": "Test"}})
        paths = [Path(p) for p in (d.WEATHER_FILE, d.FORECAST_FILE, d.SUN_FILE, d.HOURLY_FILE, d.WX_NOW_FILE)]
        for path in paths:
            path.write_text("old")
        def response(*args, **kwargs):
            self.request("settings", {"weather_off": True})
            return 200, {"current": {"temperature_2m": 19, "weather_code": 0}}
        self.replace("http_json", response)
        self.assertFalse(d.fetch_weather_once())
        self.assertFalse(any(path.exists() for path in paths))
        self.assertEqual(self.request("state")["weather"], [])

    def test_log_limit(self):
        with tempfile.TemporaryDirectory() as folder:
            log = Path(folder) / "clockd.log"
            log.write_bytes(b"a" * 600000)
            d.limit_logs(folder)
            self.assertEqual(log.stat().st_size, 0)
            self.assertEqual(Path(str(log)+".prev").stat().st_size, 128 * 1024)

    def test_large_rejected_upload_delivers_error(self):
        path = Path(d.SOUNDS_DIR) / "Morning.wav"
        path.write_bytes(b"saved sound")
        prefix = b'--test\r\nContent-Disposition: form-data; name="file"; filename="Morning.wav"\r\n\r\n'
        suffix = b"\r\n--test--\r\n"
        block = b"x" * 65536
        count = 640  # 40 MiB streamed, with a duplicate name
        conn = http.client.HTTPConnection(*self.server.server_address, timeout=6)
        self.addCleanup(conn.close)
        conn.putrequest("POST", "/api/sounds/upload")
        conn.putheader("Content-Type", "multipart/form-data; boundary=test")
        conn.putheader("Content-Length", str(len(prefix) + len(block) * count + len(suffix)))
        conn.endheaders()
        conn.send(prefix)
        for _ in range(count):
            conn.send(block)
        conn.send(suffix)
        res = conn.getresponse()
        self.assertEqual(res.status, 400)
        self.assertIn("already exists", json.loads(res.read())["error"])
        self.assertEqual(path.read_bytes(), b"saved sound")

    def test_streamed_upload_boundaries(self):
        class Stream(io.BytesIO):
            def read(self, count):
                if not 0 < count <= 65536:
                    raise AssertionError("Unbounded upload read")
                return super().read(count)
        audio = b"sample" * 50000
        suffix = b"\r\n--marker--"
        for i, trailer in enumerate((b"", b"\r\n")):
            data = audio + suffix + trailer
            with mock.patch.object(d.subprocess, "Popen") as popen:
                decoder = popen.return_value.__enter__.return_value
                decoder.returncode = 0
                decoder.communicate.return_value = (b"pcm", b"")
                d.save_upload(f"track{i}.wav", Stream(data), len(data), suffix)
            self.assertEqual((Path(d.SOUNDS_DIR) / f"track{i}.wav").read_bytes(), audio)
        with self.assertRaises(ValueError):
            d.save_upload("broken.wav", Stream(audio), len(audio) + 5, suffix)
        self.assertFalse((Path(d.SOUNDS_DIR) / "broken.wav").exists())

    def test_failed_snooze_keeps_fallback_alive_until_stop(self):
        self.replace("ring_worker", self.real_worker)
        self.replace("volume_ramp_worker", mock.Mock())
        self.replace("watch_fallback", mock.Mock())
        self.replace("spotify_alarm", mock.Mock())
        self.replace("ensure_quiet", mock.Mock(side_effect=[True, False, True]))
        playing = threading.Event()
        def play(name, stop):
            playing.set()
            stop.wait(3)
            return True
        self.replace("play_local_sound_once", play)
        a = dict(d.config["alarms"][0], source_type="spotify", spotify_uri="spotify:track:t")
        d.trigger_alarm(a)
        event, worker = d.alarm_runtime["stop_event"], d.alarm_runtime["ringer_thread"]
        self.addCleanup(event.set)
        self.assertTrue(playing.wait(1))
        d.alarm_runtime["started_spotify"] = True
        self.assertFalse(d.snooze_alarm()[0])
        self.assertFalse(event.is_set())
        self.assertTrue(worker.is_alive())
        due = datetime.fromtimestamp(d.time.time() + 3600)
        d.config["alarms"][1].update(enabled=True, days="Once", hour=due.hour, minute=due.minute)
        self.replace("ring_worker", mock.Mock())
        d.scheduler_tick(due)
        self.assertFalse(event.is_set())
        self.assertTrue(worker.is_alive())
        self.assertEqual(d.alarm_runtime["alarm_id"], 1)
        self.assertTrue(d.stop_alarm()["ok"])
        worker.join(timeout=1)
        d.scheduler_tick(due)
        self.assertFalse(worker.is_alive())
        self.assertEqual(d.alarm_runtime["alarm_id"], 2)
        self.assertEqual(d.alarm_runtime["state"], "ringing")

    def test_local_alarm_checks_other_playback(self):
        stop = threading.Event()
        d.spotify_api.return_value = (200, {"paused": False, "stopped": False})
        with mock.patch.object(stop, "wait", side_effect=lambda *_: stop.set()):
            self.assertFalse(d.prepare_local_audio(stop))
        self.assertTrue(d.alarm_runtime["started_spotify"])
        self.assertEqual([c.args[0] for c in d.spotify_api.call_args_list][:4],
                         ["/player/pause", "/status", "/player/stop", "/status"])

    def test_stuck_player_status_cannot_block_local_tone_forever(self):
        stop = mock.Mock()
        stop.is_set.return_value = False
        d.spotify_api.return_value = (200, {"paused": False, "stopped": False,
                                            "track": {"uri": "spotify:track:test", "position": 120}})
        with mock.patch.object(d.time, "monotonic", side_effect=[0, 1, 2, 8]):
            self.assertTrue(d.prepare_local_audio(stop))
        self.assertTrue(d.alarm_runtime["started_spotify"])
        self.assertEqual(stop.wait.call_count, 1)

    def test_rejected_edits_leave_live_config_unchanged(self):
        d.save_config_locked()
        before = copy.deepcopy(d.config)
        with mock.patch.object(d, "atomic_write", side_effect=OSError("disk full")):
            for path, body in [("alarms", {"id": 1, "enabled": True}),
                               ("alarms", {"id": 0}), ("alarms/delete", {"id": 1}),
                               ("settings", {"face": "nixie"})]:
                self.request(path, body, expected=503)
                self.assertEqual(d.config, before)
        self.assertEqual(json.loads(Path(d.CONFIG_FILE).read_text()), before)

    def test_manual_playback_and_song_selection(self):
        d.spotify_api.return_value = (200, {"items": [{"uri":"spotify:user:listener:playlist:abc"}]})
        playlist = self.request("spotify/playlists")["items"][1]
        self.assertEqual(playlist["uri"], "spotify:playlist:abc")
        d.spotify_api.reset_mock()
        d.spotify_api.side_effect = [(200, {})] * 3 + [
            (200, {"context_uri": "spotify:user:listener:playlist:abc",
                   "track": {"uri": "spotify:track:x", "position": pos}}) for pos in (0, 300)]
        with mock.patch.object(d.time, "sleep"):
            self.assertTrue(self.request("spotify/play", {"uri":playlist["uri"], "shuffle":True})["ok"])
        self.assertEqual(d.spotify_api.call_args_list[2].args[0], "/player/play")
        self.assertEqual(d.spotify_api.call_args_list[2].kwargs["timeout"], 10)
        song = self.request("alarms", {"id":1, "source_type":"spotify", "spotify_uri":"spotify:track:test",
                                       "daily_new_song":True})["alarms"][0]
        self.assertFalse(song["daily_new_song"])

    def test_play_now_requires_selected_track_progress(self):
        uri = "spotify:track:song"
        def state(track, pos, **values):
            return 200, dict(track={"uri": track, "position": pos}, **values)
        d.spotify_api.side_effect = [(200, None)] * 2 + [
            state(uri, 0, buffering=True), state("spotify:track:old", 400),
            state(uri, 0), state(uri, 0), state(uri, 300)]
        with mock.patch.object(d.time, "sleep"):
            self.assertTrue(self.request("spotify/play", {"uri": uri, "shuffle": False})["ok"])
        self.assertEqual(d.spotify_api.call_count, 7)

    def test_play_now_stops_only_stuck_local_queue(self):
        for origin in ("go-librespot", "Spotify"):
            d.spotify_api.reset_mock()
            d.spotify_api.return_value = 200, {"context_uri": "spotify:station:track:song",
                                               "play_origin": origin, "buffering": True}
            with mock.patch.object(d.time, "monotonic", side_effect=[0, 1, 12]), mock.patch.object(d.time, "sleep"):
                self.assertFalse(self.request("spotify/play", {"uri": "spotify:track:song"})["ok"])
            self.assertEqual(d.spotify_api.call_args.args[0], "/player/stop" if origin == "go-librespot" else "/status")

    def test_soloist_player(self):
        uri = "spotify:track:song"
        song = {"uri": uri, "decorations": {"identity": {"name": "Song"},
                "playback": {"duration_ms": 180000},
                "creators": [{"entity": {"decorations": {"identity": {"name": "Band"}}}}]}}
        snapshot = {"status":"playing", "item": song, "is_active":True, "position":{"position_ms":800}}
        with mock.patch.object(d.soloist, "ctl", return_value=json.dumps(snapshot)) as ctl:
            d.soloist.api("/player/play", {"uri":"spotify:playlist:p", "skip_to_uri":uri}, 10)
            ctl.assert_called_once_with("play", uri, timeout=10)
            code, status = d.soloist.api("/status", None, 1)
            self.assertEqual(code, 200)
            self.assertEqual(status["track"]["artist_names"], ["Band"])
            self.assertEqual(status["track"]["position"], 800)
            self.assertEqual(status["track"]["duration"], 180000)
            self.assertTrue(d.soloist.status(dict(snapshot, is_active=False))["stopped"])
            ctl.side_effect = ConnectionError()
            self.assertEqual(d.soloist.api("/player/play", {"uri":uri}, 10)[0], 204)

    def test_soloist_playlist_repeat(self):
        with mock.patch.object(d.soloist, "ctl") as ctl:
            for enabled, mode in ((True, "context"), (False, "off")):
                code, _ = d.soloist.api("/player/repeat_context", {"repeat_context": enabled}, 1)
                self.assertEqual(code, 200)
                ctl.assert_called_with("repeat", mode, timeout=1)
                status = d.soloist.status({"options": {"repeat": mode}})
                self.assertEqual(status["repeat_context"], enabled)
                self.assertFalse(status["repeat_track"])

    def test_song_repeat_retries_and_clears_on_snooze(self):
        uri = "spotify:track:song"
        a = dict(d.config["alarms"][0], source_type="spotify", spotify_uri=uri)
        d.trigger_alarm(a)
        stop = d.alarm_runtime["stop_event"]

        def playing(position, repeat):
            return 200, {"track": {"uri": uri, "position": position}, "repeat_track": repeat}

        # The first repeat request fails. The player later resets repeat on wrap.
        d.spotify_api.side_effect = [
            (200, {}), playing(100, False), (503, None), playing(1100, False), (200, {}),
            playing(2100, True), playing(100, False), (200, {}),
            (200, {}), (200, {"paused": True}), (200, {})]
        with mock.patch.object(stop, "wait", side_effect=[False] * 4 + [True]):
            d.spotify_alarm(a, stop)
        self.assertTrue(d.snooze_alarm()[0])
        calls = [c.args[2]["repeat_track"] for c in d.spotify_api.call_args_list
                 if c.args[0] == "/player/repeat_track"]
        self.assertEqual(calls, [True, True, True, False])
        self.assertTrue(stop.is_set())

    def test_soloist_alarm_waits_for_track_before_repeat(self):
        uri = "spotify:track:song"
        stop = mock.Mock()
        stop.is_set.return_value = False
        stop.wait.side_effect = [False, False, True]
        d.spotify_api.side_effect = [
            (200, {"ready": False, "tracks": []}),
            (200, {"tracks": [{"uri": uri}]}),
            (200, None), (200, {"buffering": True}),
            (200, {"track": {"uri": uri, "position": 250}}), (200, None)]
        with mock.patch.object(d.soloist, "ENABLED", Path(d.SOUNDS_DIR)), mock.patch.object(d.time, "sleep"):
            d.spotify_alarm({"spotify_uri": "spotify:collection:tracks", "daily_new_song": True}, stop)
        calls = d.spotify_api.call_args_list
        self.assertEqual([c.args[0] for c in calls[2:]], ["/player/play", "/status", "/status", "/player/repeat_track"])
        self.assertEqual(calls[2].args[2], {"uri": uri})
        self.assertEqual(calls[-1].args[2], {"repeat_track": True})

    def test_playlist_loops_as_a_playlist_on_both_players(self):
        uri = "spotify:playlist:abc"
        for official in (False, True):
            with self.subTest(official=official), mock.patch.object(
                    d.soloist, "ENABLED", Path(d.SOUNDS_DIR if official else d.CONFIG_FILE)):
                a = dict(d.config["alarms"][0], source_type="spotify", spotify_uri=uri)
                d.trigger_alarm(a)
                stop = d.alarm_runtime["stop_event"]
                tracks = iter(["first", "last", "first"])

                def player(path, *args, **kwargs):
                    if path == "/status":
                        song = next(tracks, None)
                        if song is None:
                            return 200, {"paused": True}
                        track = {"uri": "spotify:track:" + song, "position": 100}
                        return 200, {"context_uri": uri, "track": track}
                    return 200, {}

                d.spotify_api.reset_mock()
                d.spotify_api.side_effect = player
                with mock.patch.object(stop, "wait", side_effect=[False, False, False, True]):
                    d.spotify_alarm(a, stop)
                self.assertTrue(d.stop_alarm()["ok"])
                calls = [(c.args[0], c.args[2]) for c in d.spotify_api.call_args_list if len(c.args) > 2]
                self.assertIn(("/player/play", {"uri": uri}), calls)
                self.assertIn(("/player/shuffle_context", {"shuffle_context": True}), calls)
                self.assertEqual([payload for path, payload in calls if path == "/player/repeat_context"],
                                 [{"repeat_context": True}, {"repeat_context": False}])

    def test_soloist_shuffle_start_and_recovery(self):
        uri = "spotify:playlist:abc"

        def status(pos, repeat, shuffle, song="first"):
            return 200, {"context_uri": uri, "repeat_context": repeat, "shuffle_context": shuffle,
                         "track": {"uri": "spotify:track:" + song, "position": pos}}

        ok = (200, None)
        stop = threading.Event()
        d.spotify_api.side_effect = [
            ok, status(100, False, False), ok, (503, None),  # shuffle failed
            status(350, True, False), ok, status(600, True, True), ok,  # advance once
            status(100, False, False, "second"), ok, ok,  # recover both settings
            status(1100, True, True, "second")]
        with mock.patch.object(d.soloist, "ENABLED", Path(d.SOUNDS_DIR)), \
                mock.patch.object(stop, "wait", side_effect=[False] * 5 + [True]):
            d.spotify_alarm({"spotify_uri": uri, "daily_new_song": True}, stop)
        self.assertEqual([c.args[0] for c in d.spotify_api.call_args_list], [
            "/player/play", "/status", "/player/repeat_context", "/player/shuffle_context",
            "/status", "/player/shuffle_context", "/status", "/player/next",
            "/status", "/player/repeat_context", "/player/shuffle_context", "/status"])

    def test_soloist_never_skips_on_late_shuffle_confirmation(self):
        uri = "spotify:playlist:abc"
        stop = threading.Event()
        state = {"context_uri": uri, "track": {"uri": "spotify:track:x", "position": 3000},
                 "repeat_context": True, "shuffle_context": True}
        d.spotify_api.side_effect = [(200, None), (200, state)]
        with mock.patch.object(d.soloist, "ENABLED", Path(d.SOUNDS_DIR)), \
                mock.patch.object(stop, "wait", side_effect=[False, True]):
            d.spotify_alarm({"spotify_uri": uri, "daily_new_song": True}, stop)
        self.assertEqual([c.args[0] for c in d.spotify_api.call_args_list], ["/player/play", "/status"])

    def test_playlist_corrects_stale_player_settings(self):
        uri = "spotify:playlist:abc"
        for official in (False, True):
            with self.subTest(official=official), mock.patch.object(
                    d.soloist, "ENABLED", Path(d.SOUNDS_DIR if official else d.CONFIG_FILE)):
                stop = threading.Event()

                def player(path, *args, **kwargs):
                    if path == "/status":
                        return 200, {"context_uri": uri, "repeat_track": True, "shuffle_context": True,
                                     "track": {"uri": "spotify:track:first", "position": 100}}
                    if path == "/player/repeat_track":
                        return 503, None
                    return 200, None

                d.spotify_api.reset_mock()
                d.spotify_api.side_effect = player
                with mock.patch.object(stop, "wait", side_effect=[False, True]):
                    d.spotify_alarm({"spotify_uri": uri, "daily_new_song": False}, stop)
                calls = d.spotify_api.call_args_list
                after_status = calls[next(i for i, c in enumerate(calls) if c.args[0] == "/status") + 1:]
                settings = [c.args[2] for c in after_status]
                self.assertIn({"shuffle_context": False}, settings)
                self.assertIn({"repeat_context": True}, settings)
                if not official:
                    self.assertIn({"repeat_track": False}, settings)

    def test_stop_during_playlist_start_does_not_change_repeat_or_skip(self):
        uri = "spotify:playlist:abc"
        a = dict(d.config["alarms"][0], source_type="spotify", spotify_uri=uri)
        d.trigger_alarm(a)
        stop = d.alarm_runtime["stop_event"]

        def playing(path, *args, **kwargs):
            if path == "/status":
                self.assertTrue(d.stop_alarm()["ok"])
                return 200, {"context_uri": uri, "track": {"uri": "spotify:track:x", "position": 50},
                             "repeat_context": True, "shuffle_context": True}
            return 200, None

        d.spotify_api.side_effect = playing
        with mock.patch.object(d.soloist, "ENABLED", Path(d.SOUNDS_DIR)), \
                mock.patch.object(stop, "wait", return_value=False), mock.patch.object(d, "ensure_quiet", return_value=True):
            d.spotify_alarm(a, stop)
        self.assertEqual([c.args[0] for c in d.spotify_api.call_args_list], ["/player/play", "/status"])
        self.assertTrue(stop.is_set())

    def test_soloist_alarm_selection_can_be_cancelled(self):
        stop = threading.Event()
        def loading(*args, **kwargs):
            stop.set()
            return 200, {"tracks": [{"uri": "spotify:track:song"}]}
        d.spotify_api.side_effect = loading
        with mock.patch.object(d.soloist, "ENABLED", Path(d.SOUNDS_DIR)):
            d.spotify_alarm({"spotify_uri": "spotify:collection:tracks", "daily_new_song": True}, stop)
        self.assertEqual(d.spotify_api.call_count, 1)

    def test_weather(self):
        d.config["location"] = {"lat": 0, "lon": 0, "city": "Test"}
        daily = {k: [value]*5 for k, value in {"time": "2026-01-01", "weather_code": 71,
                 "temperature_2m_max": 20, "temperature_2m_min": 3, "sunrise": "2026-01-01T07:00",
                 "sunset": "2026-01-01T17:00"}.items()}
        self.replace("http_json", lambda *_a, **_k: (200, {"current": {"weather_code": 71, "temperature_2m": 19}, "daily": daily}))
        self.assertTrue(d.fetch_weather_once())
        self.assertEqual(len(Path(d.FORECAST_FILE).read_text().splitlines()), 5)
        self.assertIn("snowy", Path(d.WEATHER_FILE).read_text())
        self.assertIn("07:00|17:00", Path(d.SUN_FILE).read_text())
        self.assertFalse(Path(d.HOURLY_FILE).exists())  # the details are optional

    def test_weather_details(self):
        now = {"wind_speed_10m": 12.6, "wind_direction_10m": 270, "relative_humidity_2m": 81, "cloud_cover": 40}
        hours = 30
        hourly = {"time": [f"2026-01-0{1 + h // 24}T{h % 24:02}:00" for h in range(hours)],
                  "weather_code": [71] * hours, "is_day": [0] * hours, "temperature_2m": [-1.6] * hours,
                  "precipitation_probability": [None] + [55] * (hours - 1), "wind_speed_10m": [9.4] * hours}
        d.publish_weather_details(now, hourly, 3600)
        self.assertEqual(Path(d.WX_NOW_FILE).read_text(), "13|270|81|40\n")
        rows = Path(d.HOURLY_FILE).read_text().splitlines()
        self.assertEqual(len(rows), 24)
        # Midnight at UTC+1 is 23:00 UTC the day before.
        self.assertEqual(rows[0], "1767222000|snowy|-2|-1|9")
        self.assertEqual(rows[1], "1767225600|snowy|-2|55|9")
        # Without valid details the old ones go, each file on its own.
        d.publish_weather_details(now, {"time": ["nonsense"]}, None)
        self.assertTrue(Path(d.WX_NOW_FILE).exists())
        self.assertFalse(Path(d.HOURLY_FILE).exists())
        d.publish_weather_details({k: float("inf") for k in now}, hourly, 0)
        self.assertFalse(Path(d.WX_NOW_FILE).exists())
        self.assertTrue(Path(d.HOURLY_FILE).exists())
        d.publish_weather_details(now, {**hourly, "temperature_2m": [float("inf")] * hours}, 0)
        d.publish_weather_details({}, {}, 0)
        self.assertFalse(Path(d.WX_NOW_FILE).exists() or Path(d.HOURLY_FILE).exists())

    def test_new_place_or_unit_discards_weather(self):
        files = [Path(p) for p in (d.WEATHER_FILE, d.FORECAST_FILE, d.SUN_FILE, d.HOURLY_FILE, d.WX_NOW_FILE)]
        unit = "C" if d.config["temp_unit"] == "F" else "F"
        for body, kept in (({"temp_unit": d.config["temp_unit"]}, True), ({"temp_unit": unit}, False),
                           ({"location": {"city": "Oslo", "lat": 59.91, "lon": 10.75}}, False)):
            for file in files:
                file.write_text("old")
            self.request("settings", body)
            self.assertEqual([f.exists() for f in files], [kept] * len(files), body)


if __name__ == "__main__":
    unittest.main()
