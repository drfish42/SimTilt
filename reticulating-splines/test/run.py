#!/usr/bin/env python3
"""Play the official game with SimTilt beside it, on a private display with software rendering.

usage: run.py GAME_FOLDER SIMTILT_ZIP [PICTURE_FOLDER]

GAME_FOLDER is an unpacked official Linux release. The test works on a copy. It presses the real keys,
drags a real ring and checks that no game file changed. Needs Xvfb, xdotool, Mesa and Pillow.
"""
import hashlib, io, json, math, os, shutil, subprocess as sp, sys, tempfile, time, urllib.error, urllib.request, zipfile
from pathlib import Path
from PIL import Image

HERE = Path(__file__).resolve().parent
PORT, DISPLAY, SIZE = 9240, ":77", (1280, 800)
work = Path(tempfile.mkdtemp(prefix="simtilt-"))
game = work / "game"
shutil.copytree(sys.argv[1], game)
pictures = Path(sys.argv[3]) if len(sys.argv) > 3 else None
program = next(p for p in sorted(game.iterdir()) if p.with_suffix(".pck").exists() and p.suffix != ".pck")
program.chmod(0o755)
hashes = lambda: {p.relative_to(game): hashlib.sha256(p.read_bytes()).hexdigest() for p in game.rglob("*") if p.is_file()}
before = hashes()
assert not (game / "override.cfg").exists()
zipfile.ZipFile(sys.argv[2]).extractall(game)
shutil.copy(HERE / "test.gd", game / "SimTilt/test.gd")
with open(game / "override.cfg", "a") as f:
    f.write('SimTiltTest="*res://SimTilt/test.gd"\n')

env = dict(os.environ, DISPLAY=DISPLAY, HOME=str(work), LIBGL_ALWAYS_SOFTWARE="1")
# The game's API runs in an empty profile of its own, so show it the graphics that came with the release.
for pack in game.glob("data/graphic/*/pack.json"):
    env.setdefault("OPENSC2K_GRAPHICS_PACK", str(pack.parent))
print("graphics:", env.get("OPENSC2K_GRAPHICS_PACK"), "| release holds", sorted(str(p.relative_to(game)) for p in game.glob("data/*/*"))[:12])
display = sp.Popen(["Xvfb", DISPLAY, "-nolisten", "tcp", "-screen", "0", "%dx%dx24" % SIZE, "-noreset"], stderr=sp.DEVNULL)
time.sleep(2)
log = open(work / "game.log", "w")
player = sp.Popen([str(program), "--audio-driver", "Dummy", "--windowed", "--resolution", "%dx%d" % SIZE, "--position", "0,0",
                   "--log-file", str(work / "engine.log"), "--", "--api-test-profile=simtilt", f"--api={PORT}"], cwd=game, env=env, stdout=log, stderr=sp.STDOUT)


def api(source):
    try:
        with urllib.request.urlopen(f"http://127.0.0.1:{PORT}/eval?timeout=120000", source.encode(), timeout=130) as r:
            answer = json.load(r)
    except urllib.error.HTTPError as e:
        raise RuntimeError(e.read()[:600])
    assert answer["ok"], answer
    return answer.get("value")


def ask(what="look"):
    """Send a command to test.gd and return SimTilt's state."""
    answer, part = Path("/tmp/simtilt-answer"), Path("/tmp/simtilt-ask.part")
    answer.unlink(missing_ok=True)
    part.write_text(what)
    part.rename("/tmp/simtilt-ask")
    for _ in range(400):
        if answer.exists():
            return json.loads(answer.read_text())
        time.sleep(0.05)
    raise RuntimeError("no answer from SimTilt")


def close_windows():
    for _ in range(8):
        time.sleep(1)
        if not api("game.state().windows.length"):
            return
        api("ui.close();await game.frames(3);true")
    raise RuntimeError(api("game.state()"))


def wait(**check):
    for _ in range(80):
        state = ask()
        if all(state.get(k) == v for k, v in check.items()):
            return state
        time.sleep(0.25)
    raise RuntimeError((check, state))


def x(*args):
    sp.run(["xdotool", *map(str, args)], env=env, check=True, stdout=sp.DEVNULL)


def key(name, **check):
    x("key", name)
    print("key", name, check)
    return wait(**check)


def screen(name):
    data = urllib.request.urlopen(f"http://127.0.0.1:{PORT}/screenshot", timeout=60).read()
    if pictures:
        pictures.mkdir(parents=True, exist_ok=True)
        (pictures / f"{name}.png").write_bytes(data)
    return Image.open(io.BytesIO(data)).convert("RGB")


def drag(state, px, py, dx):
    left, top, size = state["lens"]
    x("mousemove", round(left + px * size), round(top + py * size)); time.sleep(0.6)
    x("mousedown", 1); time.sleep(0.6)
    for i in range(1, 5):
        x("mousemove", round(left + (px + dx * i / 4) * size), round(top + py * size)); time.sleep(0.4)
    x("mouseup", 1); time.sleep(0.6)
    return ask()["values"]


def same_colours(picture, state):
    """The view inside the aperture must be a small copy of the focus map in the middle of the screen."""
    w, h = picture.size
    left, top, size = state["lens"]
    ex, ey, radius = state["eye"]

    def kind(px, py):
        spot = picture.crop((round(px) - 1, round(py) - 1, round(px) + 2, round(py) + 2)).resize((1, 1), Image.BOX).getpixel((0, 0))
        return max(range(3), key=lambda i: spot[i])  # red in front, green sharp, blue behind

    pairs = []
    for ring in range(1, 9):
        for step in range(24):
            r, a = ring / 8 * 0.35, step * math.pi / 12
            u, v = r * math.cos(a), r * math.sin(a)
            pairs.append((kind(left + (ex + u * 2 * radius) * size, top + (ey + v * 2 * radius) * size), kind(w / 2 + u * h, h / 2 + v * h)))
    match = sum(a == b for a, b in pairs) / len(pairs)
    print("aperture view agrees with the focus map at %d%% of points" % round(match * 100))
    assert match > 0.8 and len({a for a, _ in pairs}) > 1


try:
    for _ in range(240):
        assert player.poll() is None, "the game closed"
        try:
            if api("game.state().screen") not in ("startup", None):
                break
        except (OSError, RuntimeError):
            pass
        time.sleep(1)
    print("game is up")
    for _ in range(60):  # the game refuses a new city until its start-up work is done
        try:
            api("game.newCity({name:'SimTilt',size:128,seed:21,hills:20,water:12,trees:14,expanded:true,discard:true});true")
            break
        except AssertionError as e:
            reason = e
            for window in api("game.state().windows"):
                if window["type"] != "MainMenuControl":
                    print("closing", window["title"], window["buttons"])
                    try:
                        api("ui.close();true")
                    except AssertionError as refused:
                        print(refused)
                    break
            time.sleep(1)
    else:
        raise reason
    close_windows()
    api("sim.pause();true")
    for _ in range(12):
        zoom = api("view.zoom")
        if zoom == 200:
            break
        api("view.zoomIn()" if zoom < 200 else "view.zoomOut()")
        api("await game.frames(8);true")
    state = wait(mode=2, zoom=200, shown=True)
    assert abs(state["values"][0] - 1.307) < 0.001, "default look changed"
    for _ in range(90):
        if not ask()["covered"]:
            break
        time.sleep(1)
    windows = sp.check_output(["xdotool", "search", "--onlyvisible", "--name", ".+"], env=env, text=True).split()
    x("windowfocus", windows[-1])
    start = api("[view.screenOf(64,64).x,view.screenOf(64,64).y]")
    x("mousemove", 640, 400, "keydown", "Right"); time.sleep(3); x("keyup", "Right")
    assert start != api("[view.screenOf(64,64).x,view.screenOf(64,64).y]"), "the keyboard did not pan"
    assert ask()["late"] < 0.01, "the city moved after the night light was placed"
    print("keyboard pan leaves nothing behind")
    screen("lens")
    key("F7", shown=False); key("F7", shown=True); key("F9", aid=2); key("F10", aid=1); key("F10", aid=0); key("F8", mode=0); key("F8", mode=2)
    ask("rings 1"); api("await game.frames(4);true")
    old = ask(); new = drag(old, 208, 200, 40)
    print("rotation ring", old["values"][3], "to", new[3])
    assert abs(new[3] - old["values"][3]) > 5 and new[:3] == old["values"][:3]
    for focus, tilt, turn, stop in ((1.45, 7.5, -40, 4), (1.6, -9, 10, 8)):
        for i, v in ((0, focus), (2, tilt), (3, turn), (1, stop)):
            ask(f"set {i} {v}")
        ask("aid 2"); api("await game.frames(6);true"); time.sleep(1)
        same_colours(screen("focus-map"), ask())
    after = hashes()
    assert all(after.get(p) == h for p, h in before.items()), "a game file changed"
    log.flush()
    text = (work / "game.log").read_text(errors="replace")
    assert "SCRIPT ERROR" not in text and "SHADER ERROR" not in text, text[-3000:]
    print("All checks passed. No game file changed.")
except BaseException:
    log.flush(); print((work / "game.log").read_text(errors="replace")[-3000:]); raise
finally:
    player.kill(); player.wait(); display.kill()
    shutil.rmtree(work, ignore_errors=True)
