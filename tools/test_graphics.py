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
    triangle, common = (os.path.join(folder, "shaders", f) for f in ("triangle.slang", "common.slang"))

    if "--window" in sys.argv:
        start(folder, mode="window")
        user32 = ctypes.windll.user32
        user32.FindWindowW.restype = ctypes.c_void_p
        window = ctypes.c_void_p(user32.FindWindowW("ssg_window", None))
        time.sleep(1)
        for i in range(24): user32.SetWindowPos(window, None, 100, 100, 700 + i * 37, 500 + i * 19, 0x14); time.sleep(0.03)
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
    replace(triangle, "return float4(to_srgb(p.colour), 1);", "return float4(to_srgb(p.color), 1);")
    failed, _ = wait(lambda: events("render.shader_failed"))
    line = [i for i, l in enumerate(open(triangle, encoding="utf-8"), 1) if "p.color)" in l][0]
    check("a broken shader is reported with file and line", failed and failed[0]["data"]["file"] == "shaders/triangle.slang" and failed[0]["data"]["line"] == line, (failed, line))
    first = value("/render/stats/frame")["frames"]
    time.sleep(0.4)
    check("frames go on with the old shader", value("/render/stats/frame")["frames"] > first and picture() == good)
    replace(triangle, "p.color)", "p.colour.bgr * 0.5)")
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

    memory = value("/render/stats/memory")
    for _ in range(40): picture()
    wait(lambda: value("/render/stats/frame")["frames"] > 600, 12)
    after, stats = value("/render/stats/memory"), value("/render/stats/frame")
    check(f"no memory growth over {stats['frames']} frames and 40 pictures", after["used_mb"] - memory["used_mb"] < 8, (memory, after))
    check("no validation errors", stats["validation_errors"] == 0, stats)
    passes = value("/render/stats/passes")
    check("every pass is timed", {"background", "triangle", "panels", "total"} <= set(passes), passes)
    server.games.stop(game)

    start(folder, "--fail-gpu-after", "1.2")
    lost, _ = wait(lambda: events("render.device_lost"))
    check("a lost graphics card is noticed", lost)
    report = json.load(open(os.path.join(folder, lost[0]["data"]["file"]), encoding="utf-8")) if lost else {}
    check("the report has the reason, passes and shaders", report.get("reason") and len(report["details"]["passes"]) == 3 and report["details"]["shaders"], report)
    r = run("render.screenshot")
    check("the game still answers and says what happened", not r["ok"] and r["error"]["code"] == "device_lost", r)
    server.games.stop(server.games.current)
finally:
    for g in list(server.games.mine):
        if g.alive(): g.process.kill(); g.process.wait(5)
    shutil.rmtree(folder, ignore_errors=True)
print(f"{failures} failed")
sys.exit(1 if failures else 0)
