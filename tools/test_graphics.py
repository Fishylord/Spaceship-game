"""Checks the graphics engine in the real game: live shader and data reload, crash report, leaks and validation errors.
Works on a temporary copy of data/ and shaders/. Usage: python tools/test_graphics.py [--window] (shows a window and resizes it)"""
import ctypes, json, os, shutil, sys, tempfile, time

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(ROOT, "tools", "mcp"))
import server

failures = 0


def explain(kind, error, trace):
    sys.__excepthook__(kind, error, trace)
    if isinstance(error, server.Problem): print("FAIL  " + json.dumps(error.data, indent=1), flush=True)


sys.excepthook = explain


def check(name, good, detail=""):
    global failures
    failures += not good
    print(("ok   " if good else "FAIL ") + name + ("" if good else f"   {str(detail)[:700]}"), flush=True)


def start(folder, *more, mode="offscreen"):
    server.ROOT, server.RUNS = folder, os.path.join(folder, "runs")
    keep = server.subprocess.Popen
    server.subprocess.Popen = lambda args, **k: keep(args + list(more), **k)
    try: server.games.start(mode, "dev", checks=True)
    finally: server.subprocess.Popen = keep
    return server.games.current


run = lambda cmd, args=None: server.one(cmd, args)
value = lambda path: run("query.get", {"paths": path})["result"]["rows"][0]["value"]
events = lambda kind: run("event.find", {"types": kind})["result"]["events"]
picture = lambda: run("render.screenshot", {"width": 320, "height": 180})["result"]["stats"]["mean_colour"]


def wait(test, seconds=6):
    begin = time.monotonic()
    while time.monotonic() - begin < seconds:
        got = test()
        if got: return got, time.monotonic() - begin
        time.sleep(0.02)
    return None, seconds


def replace(path, old, new):
    with open(path, encoding="utf-8") as f: text = f.read()
    assert text.count(old) >= 1, (path, old)
    with open(path, "w", encoding="utf-8", newline="\n") as f: f.write(text.replace(old, new, 1))


folder = tempfile.mkdtemp(prefix="ssg_graphics_")
try:
    for part in ("data", "shaders"): shutil.copytree(os.path.join(ROOT, part), os.path.join(folder, part))
    sky, common = (os.path.join(folder, "shaders", f) for f in ("sky.slang", "common.slang"))

    if "--window" in sys.argv:
        os.makedirs(os.path.join(folder, "runs", "settings"))
        with open(os.path.join(folder, "runs", "settings", "sound.json"), "w", encoding="utf-8") as f: json.dump({"muted": True}, f)  # tests make no noise
        start(folder, "--free-mouse", mode="window")  # so that the test never catches the mouse of whoever is working here
        user32 = ctypes.windll.user32
        user32.PostMessageW.argtypes = [ctypes.c_void_p, ctypes.c_uint, ctypes.c_size_t, ctypes.c_ssize_t]
        # Only the window of the game started here: whoever works at this computer may have one of their own open, which must not be touched.
        user32.GetWindowThreadProcessId.argtypes = [ctypes.c_void_p, ctypes.POINTER(ctypes.c_ulong)]
        mine = []

        @ctypes.WINFUNCTYPE(ctypes.c_bool, ctypes.c_void_p, ctypes.c_void_p)
        def look(handle, _):
            owner, name = ctypes.c_ulong(), ctypes.create_unicode_buffer(64)
            user32.GetWindowThreadProcessId(handle, ctypes.byref(owner))
            user32.GetClassNameW(ctypes.c_void_p(handle), name, 64)
            if owner.value == server.games.current.process.pid and name.value == "ssg_window": mine.append(handle)
            return True

        user32.EnumWindows(look, None)
        if not mine: sys.exit("FAIL the game started here has no window")
        window = ctypes.c_void_p(mine[0])
        wait(lambda: run("query.get", {"paths": "/ui"})["ok"], 5)  # the first picture is out
        user32.MonitorFromWindow.restype = ctypes.c_void_p
        check("the window is on the second monitor, if there is one", user32.GetSystemMetrics(80) < 2 or user32.MonitorFromWindow(window, 2) != user32.MonitorFromWindow(None, 1))
        check("the starting scene, the flight display and the keys are there", value("/ui")["screens"] == ["hud"] and value("/input")["flying"] == "/ships/red_1" and not value("/input")["problems"], value("/input"))
        sound = wait(lambda: value("/audio/stats").get("ready") and value("/audio/stats"), 8)[0]
        check("sound runs, muted here", sound and value("/audio")["on"] and value("/audio")["muted"] and not value("/audio")["problems"] and sound["mix_ms"] < 2 and sound["gaps"] < 5, value("/audio"))
        for i in range(60): user32.PostMessageW(window, 0x101 if i % 2 else 0x100, 0x41, 0x1E0001 | (0xC0000000 if i % 2 else 0)); time.sleep(0.031 + 0.0013 * (i % 13))
        time.sleep(0.6)
        late = value("/render/stats/input_to_picture")
        limit = 1000 / 60 + value("/render/stats/frame")["frame"]["median_ms"] + 6  # one tick, one picture at this screen's rate, and some room
        check(f"a key shows in the picture after {late['time']['median_ms']:.1f} ms (95%: {late['time']['p95_ms']:.1f} ms, limit {limit:.1f})", late["samples"] >= 25 and late["time"]["p95_ms"] < limit, late)
        for i in range(24): user32.SetWindowPos(window, None, 0, 0, 700 + i * 37, 500 + i * 19, 0x16); time.sleep(0.03)
        time.sleep(0.4)
        size = value("/render/stats/frame")
        check("the window can be resized", size["width"] > 1400, size)
        user32.ShowWindow(window, 6); time.sleep(0.3)
        check("pictures work while minimised", run("render.screenshot")["ok"])
        before = value("/render/stats/frame")["frames"]
        user32.ShowWindow(window, 9); time.sleep(0.6)
        after = value("/render/stats/frame")
        check("it draws again after being restored", after["frames"] > before, after)
        check("no validation errors", after["validation_errors"] == 0, after)
        user32.PostMessageW(window, 0x10, 0, 0)  # the close button
        check("closing the window ends the game", server.games.current.process.wait(10) == 0)
        sys.exit(1 if failures else 0)

    game = start(folder)
    good = picture()
    replace(sky, "return float4(colour * 1.3, 1);", "return float4(color * 1.3, 1);")
    failed, _ = wait(lambda: events("render.shader_failed"))
    line = [i for i, l in enumerate(open(sky, encoding="utf-8"), 1) if "(color " in l][0]
    check("a broken shader is reported with file and line", failed and failed[0]["data"]["file"] == "shaders/sky.slang" and failed[0]["data"]["line"] == line, (failed, line))
    first = value("/render/stats/frame")["frames"]
    time.sleep(0.4)
    check("frames go on with the old shader", value("/render/stats/frame")["frames"] > first and picture() == good)
    replace(sky, "(color ", "((colour.bgr * 0.5 + 0.1) ")
    changed, took = wait(lambda: picture() != good)
    check(f"the corrected shader shows after {took:.2f} s", changed and took < 2)
    count = len(events("render.shader_failed"))
    replace(common, "c = saturate(c);", "c = saturate(c)")
    failed, _ = wait(lambda: len(events("render.shader_failed")) > count and events("render.shader_failed"))
    check("a mistake in a shared file names that file", failed and "common.slang" in failed[0]["data"]["file"], failed)
    r = run("asset.reload")
    check("asset.reload returns the mistake", not r["ok"] and r["error"]["code"] == "shader_failed", r)
    replace(common, "c = saturate(c)", "c = saturate(c);")
    r, _ = wait(lambda: run("asset.reload")["ok"])
    check("and works once it is fixed", r)

    layout = os.path.join(folder, "data", "ships", "tie_ln", "layout.json")
    replace(layout, '"name":', '"name" oops:')
    failed, _ = wait(lambda: events("data.load_failed"))
    check("a broken ship file is reported and the old values stay", failed and value("/data/ships/tie_ln")["name"], failed)
    replace(layout, '"name" oops:', '"name":')

    for screen in ("hud", "inspector", "keys"): run("ui.open", {"screen": screen})
    run("ship.spawn", {"type": "x_wing_t65b", "id": "red_1"})
    tree, _ = wait(lambda: (t := value("/ui")["tree"]) and any(e["id"] == "kill_engine_s_d" for e in t) and t)
    ids = [e["id"] for e in tree or []]
    check("the screens fill in, with every id used once and no mistakes", tree and len(ids) == len(set(ids)) and not value("/ui")["errors"], (ids, value("/ui")["errors"]))
    run("ui.close", {"screen": "keys"})
    r, _ = wait(lambda: run("ui.click", {"element": "kill_engine_s_d"})["ok"])
    dead, _ = wait(lambda: value("/ships/red_1/panel")["alive"] == 3)
    check("clicking Destroy in the inspector destroys that engine", r and dead)
    check("the camera can look at a ship, and a wrong camera is explained", run("render.screenshot", {"camera": {"orbit": "/ships/red_1"}})["ok"] and not run("render.screenshot", {"camera": "red_1"})["ok"])
    run("ui.close", {"screen": "inspector"})
    run("viewer.open", {"ship": "isd_imperial_1"})
    there, _ = wait(lambda: any(e["id"] == "part_bridge" for e in value("/ui")["tree"]))
    run("ui.click", {"element": "part_bridge"})
    run("ui.click", {"element": "mode_components"})
    picked, _ = wait(lambda: value("/viewer")["part"] == "bridge" and value("/viewer")["mode"] == "components")
    ids = [e["id"] for e in value("/ui")["tree"]]
    check("the ship viewer opens over the game, lists the parts and lets one be picked", there and picked and value("/ui")["screens"] == ["viewer"] and len(ids) == len(set(ids)) and not value("/ui")["errors"], (value("/viewer").get("part"), value("/ui")["screens"], value("/ui")["errors"]))
    seen = [run("render.screenshot", {"width": 640, "height": 360})["ok"] for mode in ("real", "solid") if run("viewer.set_mode", {"mode": mode})["ok"]]
    run("viewer.pull_apart", {"share": 1})
    run("ui.click", {"element": "close_viewer"})
    back, _ = wait(lambda: value("/ui")["screens"] == ["hud"])
    check("the viewer draws every view, and closing it brings the flight display back", all(seen) and len(seen) == 2 and back, value("/ui")["screens"])
    check("every key does something that exists", not value("/input")["problems"], value("/input"))

    # A corvette that is whole, then burst open by its reactor, then without its neck and all that hung on it.
    far = {"right_m": 0, "up_m": 9000, "fwd_m": 0}
    run("ship.spawn", {"type": "cr90_corvette", "id": "hurt", "at": far})
    shot = lambda: run("render.screenshot", {"width": 640, "height": 360, "camera": {"orbit": "/ships/hurt"}})["result"]["stats"]["mean_colour"]
    looks = [shot()]
    def changed():  # a flash may hide it for a moment, and a busy computer takes longer: look until it shows
        now = shot()
        return sum(abs(a - b) for a, b in zip(looks[-1], now)) > 0.002 and now
    run("damage.destroy_module", {"ship": "/ships/hurt", "module": "reactor"})
    burst, _ = wait(lambda: events("module.exploded"))
    time.sleep(0.6); looks.append(wait(changed, 5)[0] or shot())
    run("damage.detach_zone", {"ship": "/ships/hurt", "zone": "neck"})
    broke, _ = wait(lambda: events("ship.broke"))
    time.sleep(0.6); looks.append(wait(changed, 5)[0] or shot())
    apart = [sum(abs(a - b) for a, b in zip(x, y)) for x, y in zip(looks, looks[1:])]
    check("holes burst open and missing pieces show in the picture", burst and broke and min(apart) > 0.002, (bool(burst), bool(broke), looks))
    run("ship.despawn", {"ship": "/ships/hurt"})

    # A battle with the battle screen open, long enough for pilots to dodge missiles and fly home.
    for cmd, args in (("battle.open", {}), ("battle.clear", {}), ("battle.choose", {"type": "x_wing_t65b", "side": "rebel", "stance": "hostile", "count": 15}), ("battle.add", {}),
                      ("battle.choose", {"type": "yt1300_falcon", "side": "empire", "stance": "hostile", "count": 15}), ("battle.add", {}), ("battle.start", {}), ("sim.set_speed", {"factor": 8})): run(cmd, args)
    seen = set()
    check("starting the fight puts the set-up away and leaves the view from above", wait(lambda: value("/ui")["screens"] == ["command"] and value("/camera")["mode"] == "command")[0], (value("/ui")["screens"], value("/camera")["mode"]))
    def dodged():
        seen.update(s["doing"].split(" ")[0] for s in value("/battle")["ships"])
        return "dodging" in seen
    check("30 fighters fight while the battle screen lists them", wait(dodged, 15)[0], seen)
    for cmd, args in (("sim.set_speed", {"factor": 1}), ("battle.clear", {})): run(cmd, args)
    # Orders with the mouse: choose, place with a direction, add to the route from a height, attack; then through the eyes of one side.
    for name, kind, side, forward in (("cap", "isd_imperial_1", "empire", 0), ("foe", "mc_cruiser", "rebel", 30000)):
        run("ship.spawn", {"type": kind, "id": name, "side": side, "at": {"right_m": 0, "up_m": 0, "fwd_m": forward}})
    run("sim.pause", {"paused": False})
    look = lambda name: run("command.look", {"ship": f"/ships/{name}", "away_m": 5000, "yaw_deg": 0, "pitch_deg": -60})
    mouse = lambda x, y, button="none", act="move": run("command.mouse", {"x": x, "y": y, "button": button, "act": act})
    key = lambda name, on=1: run("input.inject", {"input": f"key:{name}", "value": on, "ticks": 36000})
    kinds = lambda: [o["kind"] for o in value("/orders")]
    wait(lambda: value("/battle")["total"] == 2); time.sleep(0.6)  # clearing the battle moves the camera a moment later
    look("cap"); mouse(0.5, 0.5, "left", "click")
    chosen, _ = wait(lambda: value("/command")["one"]["name"] == "Cap")
    mouse(0.6, 0.5); mouse(0.6, 0.5, "right", "press"); mouse(0.9, 0.5)
    picture(); mouse(0.9, 0.5, "right", "release")
    first, _ = wait(lambda: value("/orders"))
    check("a click chooses, the right button places and turns", chosen and first and first[0]["faces"] and abs(first[0]["face"]["yaw_deg"] - 90) < 2, first)
    key("lctrl"); key("m"); mouse(0.6, 0.6); key("lshift"); mouse(0.6, 0.4); key("lshift", 0); mouse(0.6, 0.4, "left", "click")
    mouse(0.6, 0.25); time.sleep(0.1); mouse(0.6, 0.25, "left", "click"); key("lctrl", 0); key("m", 0); key("esc"); key("esc", 0)
    route, _ = wait(lambda: len(value("/orders")) == 2)
    check("Ctrl adds to the route, and Shift sets the height", route and value("/orders")[1]["at"]["up_m"] > 300, value("/orders"))
    check("a second click points the bow, up and down as well", route and value("/orders")[1]["faces"] and abs(value("/orders")[1]["face"]["pitch_deg"]) > 10, value("/orders"))
    # The ship list: a click chooses, Ctrl one more, Shift a range, a small button acts on its row, Delete on all that are chosen.
    for i in range(4): run("ship.spawn", {"type": "tie_ln", "id": f"wing_{i + 1}", "side": "empire", "stance": "none", "at": {"right_m": 3000 + 60 * i, "up_m": 0, "fwd_m": 0}})
    row = lambda label: next((r["id"] for f in value("/command")["fleets"] for r in f["rows"] if r["label"] == label), "")
    count = lambda n: wait(lambda: value("/command")["count"] == n)[0]
    click = lambda name: wait(lambda: run("ui.click", {"element": name})["ok"], 2)  # the page draws a new row a moment after /command has it
    wait(lambda: row("TIE fighter"))
    click("unfold_" + row("TIE fighter")); unfolded, _ = wait(lambda: row("Wing 4"))
    click("row_" + row("Wing 1")); one = count(1)
    key("lshift"); click("row_" + row("Wing 3")); key("lshift", 0); ranged = count(3)
    key("lctrl"); click("row_" + row("Wing 2")); key("lctrl", 0); without = count(2)
    check("the ship list opens a group and chooses one, a range, and without one", unfolded and one and ranged and without, (unfolded, one, ranged, without))
    click("pilot_passive"); minds, _ = wait(lambda: sum(r["mind"] == "Passive" and r["child"] for f in value("/command")["fleets"] for r in f["rows"]) == 2)
    key("delete"); key("delete", 0); gone, _ = wait(lambda: not row("Wing 1") and not row("Wing 3") and row("Wing 2"))
    click("row_" + row("Wing 2")); click("row_" + row("Wing 2")); kept = bool(row("Wing 2"))
    last = row("Wing 2")  # the list may still be closing up under the pointer, and the buttons show only on the row pointed at
    wait(lambda: run("ui.click", {"element": "row_" + last})["ok"] and run("ui.click", {"element": "remove_" + last})["ok"], 3); single, _ = wait(lambda: not row("Wing 2"))
    click("row_" + row("Wing 4")); key("delete"); key("delete", 0); wait(lambda: value("/battle")["total"] == 2)
    check("pilots and removing go for what is chosen, and the buttons of a row for that row", minds and gone and kept and single, (minds, gone, kept, single))
    run("command.select", {"ships": "/ships/cap"})
    look("foe"); mouse(0.5, 0.5, "right", "click")
    check("the right button on an enemy attacks", wait(lambda: kinds() == ["attack"])[0], value("/orders"))
    run("command.set_role", {"role": "player", "side": "empire"})
    limited, _ = wait(lambda: len(value("/command")["fleets"]) == 2 and "hull" not in (run("command.select", {"ships": "/ships/foe"}) and value("/command")["one"]))
    check("a commander sees an enemy from outside only, and cannot fly it", limited and not run("control.take", {"paths": "/ships/foe"})["ok"], value("/command")["one"])
    # F9 as a player offers the change to spectator command, and F6 leaves nothing of the ship's display on the picture.
    tap = lambda name: (key(name), time.sleep(0.1), key(name, 0))
    screens = lambda: value("/ui")["screens"]
    run("control.take", {"paths": "/ships/cap"}); run("ui.open", {"screen": "hud"})
    aboard, _ = wait(lambda: "hud" in screens())
    tap("f6"); outside, _ = wait(lambda: screens() == [] and value("/camera")["mode"] == "free")
    tap("f6"); again, _ = wait(lambda: "hud" in screens() and value("/camera")["mode"] == "chase")
    check("the free camera hides the flight display, and flying brings it back", aboard and outside and again, (aboard, outside, again, screens()))
    # The squadron panel: Caps frees the mouse for it, its buttons give orders, and the right button says whom to attack or protect.
    run("ship.spawn", {"type": "vsd_victory_1", "id": "carrier", "side": "empire", "stance": "none", "at": {"right_m": 0, "up_m": 3000, "fwd_m": 0}})
    run("ship.spawn", {"type": "isd_imperial_1", "id": "prey", "side": "rebel", "stance": "none", "at": {"right_m": 0, "up_m": 3000, "fwd_m": 7000}})
    wait(lambda: run("control.take", {"paths": "/ships/carrier"})["ok"])
    wing = lambda n: next(x for x in value("/squadrons") if x["ship"] == "/ships/carrier" and x["squadron"] == n)
    quiet, _ = wait(lambda: screens() == ["hud", "squadrons"] and value("/squadron_panel")["open"] and not value("/squadron_panel")["free"])
    tap("caps"); free, _ = wait(lambda: value("/squadron_panel")["free"])
    check("a ship with fighters shows its squadrons, and Caps frees the mouse", quiet and free, (quiet, free, screens()))
    press = lambda name: wait(lambda: run("ui.click", {"element": name})["ok"], 3)
    press("squad_s1"); press("tell_circle"); circling, _ = wait(lambda: wing(1)["order"] == "circle")
    key("lctrl"); press("squad_s2"); key("lctrl", 0); both, _ = wait(lambda: value("/squadron_panel")["chosen"] == 2)
    press("squads_none"); press("squad_s2"); run("weapon.clear_target", {"ship": "/ships/carrier"})
    press("tell_attack"); picking, _ = wait(lambda: value("/squadron_panel")["picking"])
    def hit(button):  # clicks its way over the middle of the picture until something is under the pointer
        for y in (0.5, 0.48, 0.46, 0.52, 0.44, 0.54):
            for x in (0.5, 0.49, 0.51, 0.48, 0.52):
                if run("squadron.click", {"x": x, "y": y, "button": button})["result"]["order"] and not value("/squadron_panel")["picking"]: return True
    told = hit("left"); attacks, _ = wait(lambda: wing(2)["order"] == "attack" and wing(2)["target"] == "/ships/prey")
    check("squadrons are told to circle and to attack, one chosen on the picture", circling and both and picking and told and attacks, (circling, both, picking, told, attacks, wing(1), wing(2)))
    press("tell_home"); home, _ = wait(lambda: wing(2)["order"] == "home")
    pointed = hit("right"); again, _ = wait(lambda: wing(2)["order"] == "attack")
    tap("caps"); caught, _ = wait(lambda: not value("/input")["mouse_free"])
    tap("f6"); away, _ = wait(lambda: screens() == []); tap("f6"); back, _ = wait(lambda: screens() == ["hud", "squadrons"])
    check("they come home, the right button attacks, and Caps and F6 put the panel away", home and pointed and again and caught and away and back, (home, pointed, again, caught, away, back, wing(2), value("/ui")["errors"]))
    run("control.take", {"paths": "/ships/cap"}); run("ship.despawn", {"ship": "/ships/carrier"}); run("ship.despawn", {"ship": "/ships/prey"})
    tap("f9"); asked, _ = wait(lambda: value("/command")["switching"] and value("/command")["open"] and not value("/battle")["open"])
    run("ui.click", {"element": "role_spectator"}); set_up, _ = wait(lambda: value("/battle")["open"] and "battle" in screens())
    tap("f9"); closed, _ = wait(lambda: screens() == ["command"] and not value("/battle")["open"])
    check("F9 as a player offers spectator command and then the set-up", asked and set_up and closed, (asked, set_up, closed, screens()))
    run("command.set_role", {"role": "player", "side": "empire"}); wait(lambda: value("/command")["player"])
    refused = run("battle.open", {})
    check("a player cannot set up the battle or change the speed of time", not refused["ok"] and value("/command")["player"] and value("/command")["speeds"] == [], refused)
    run("ship.set_kinematics", {"ship": "/ships/foe", "at": {"right_m": 0, "up_m": 0, "fwd_m": 400000}})
    check("what is too far away leaves the picture", wait(lambda: len(value("/command")["fleets"]) == 1 and value("/command")["contacts"])[0], value("/command")["fleets"])
    check("the panels of the command view have no mistakes", not value("/ui")["errors"], value("/ui")["errors"])
    for cmd, args in (("command.set_role", {"role": "spectator"}), ("battle.clear", {}), ("command.open", {"toggle": True})): run(cmd, args)
    picture(); time.sleep(1)  # so that the numbers include every size of picture taken so far
    memory = value("/render/stats/memory")
    for _ in range(40): picture()
    wait(lambda: value("/render/stats/frame")["frames"] > 600, 12)
    after, stats = value("/render/stats/memory"), value("/render/stats/frame")
    check(f"no memory growth over {stats['frames']} frames and 40 pictures", after["used_mb"] - memory["used_mb"] < 8, (memory, after))
    check("no validation errors", stats["validation_errors"] == 0, stats)
    passes = value("/render/stats/passes")
    check("every pass is timed", {"rays", "sky", "ships", "glow", "resolve", "bloom", "post", "panels", "total"} <= set(passes), passes)
    server.games.stop(game)

    start(folder, "--fail-gpu-after", "2.5")  # late enough for pictures before it, on a busy computer too
    lost, _ = wait(lambda: events("render.device_lost"))
    check("a lost graphics card is noticed", lost)
    report = json.load(open(os.path.join(folder, lost[0]["data"]["file"]), encoding="utf-8")) if lost else {}
    check("the report has the reason, passes and shaders", report.get("reason") and {"rays", "sky", "ships", "glow", "resolve", "bloom", "post", "panels"} <= {p["pass"] for p in report["details"]["passes"]} and report["details"]["shaders"], report)
    r = run("render.screenshot")
    check("the game still answers and says what happened", not r["ok"] and r["error"]["code"] == "device_lost", r)
    server.games.stop(server.games.current)
finally:
    for g in list(server.games.mine):
        if g.alive(): g.process.kill(); g.process.wait(5)
    shutil.rmtree(folder, ignore_errors=True)
print(f"{failures} failed")
sys.exit(1 if failures else 0)
