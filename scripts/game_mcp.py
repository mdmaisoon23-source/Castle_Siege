#!/usr/bin/env python3
"""Minimal stdio MCP server to drive the native game: start/stop, click, key, screenshot, record."""
import json, os, subprocess, sys, time, signal
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ENV = dict(os.environ, LIBGL_ALWAYS_SOFTWARE="1", MESA_GL_VERSION_OVERRIDE="3.3", MESA_GLSL_VERSION_OVERRIDE="330",
           DISPLAY=":99", XDG_RUNTIME_DIR="/tmp/xdg")
os.makedirs("/tmp/xdg", exist_ok=True)
game = None
rec = None
def sh(*a): return subprocess.run(a, env=ENV, capture_output=True, text=True)
def ensure_x():
    if sh("pgrep", "Xvfb").returncode != 0:
        subprocess.Popen(["Xvfb", ":99", "-screen", "0", "1280x720x24"], env=ENV, start_new_session=True,
                         stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL); time.sleep(1)
def start(a):
    global game
    stop({}); ensure_x()
    log = open("/tmp/game.log", "w")
    game = subprocess.Popen([os.path.join(ROOT, "build/CastleSiege")], cwd=ROOT, env=ENV, stdout=log, stderr=log)
    time.sleep(float(a.get("wait", 4)))
    return "started pid %d, alive=%s" % (game.pid, game.poll() is None)
def stop(a):
    global game
    if game and game.poll() is None: game.terminate(); game.wait(5)
    game = None; return "stopped"
def click(a):
    sh("xdotool", "mousemove", str(a["x"]), str(a["y"])); time.sleep(0.05); sh("xdotool", "click", "1"); time.sleep(float(a.get("wait", 0.6)))
    return "clicked %s,%s" % (a["x"], a["y"])
def drag(a):
    sh("xdotool", "mousemove", str(a["x1"]), str(a["y1"]), "mousedown", "1"); time.sleep(0.2)
    sh("xdotool", "mousemove", str(a["x2"]), str(a["y2"])); time.sleep(0.2); sh("xdotool", "mouseup", "1"); return "dragged"
def move(a):
    sh("xdotool", "mousemove", str(a["x"]), str(a["y"])); time.sleep(float(a.get("wait", 0.4)))
    return "moved to %s,%s" % (a["x"], a["y"])
def key(a):
    sh("xdotool", "key", a["key"]); time.sleep(0.3); return "key " + a["key"]
def screenshot(a):
    p = a.get("path", "/tmp/shot_%d.png" % int(time.time())); sh("scrot", "-o", p); return p
def record(a):
    """Capture N frames at ~fps into mp4 (needs scrot+ffmpeg)."""
    d = "/tmp/rec_%d" % int(time.time()); os.makedirs(d); n = int(a.get("seconds", 10) * a.get("fps", 5)); fps = a.get("fps", 5)
    for i in range(n):
        t = time.time(); sh("scrot", "-o", "%s/f%05d.png" % (d, i)); time.sleep(max(0, 1.0 / fps - (time.time() - t)))
    out = a.get("path", d + ".mp4")
    sh("ffmpeg", "-y", "-loglevel", "error", "-framerate", str(fps), "-i", d + "/f%05d.png", "-pix_fmt", "yuv420p", "-vf", "scale=1280:720", out)
    return out
def build(a):
    r = subprocess.run("cmake -S . -B build -DCMAKE_BUILD_TYPE=Release >/dev/null && cmake --build build -j4 2>&1 | tail -25", shell=True, cwd=ROOT, capture_output=True, text=True)
    return r.stdout + r.stderr
def log(a): return open("/tmp/game.log").read()[-3000:]
S = lambda props, req=(): {"type": "object", "properties": props, "required": list(req)}
N = {"type": "number"}; STR = {"type": "string"}
TOOLS = {
 "build": (build, "Build the game", S({})),
 "game_start": (start, "Start the game on virtual screen", S({"wait": N})),
 "game_stop": (stop, "Stop the game", S({})),
 "click": (click, "Click at x,y (1280x720)", S({"x": N, "y": N, "wait": N}, ["x", "y"])),
 "drag": (drag, "Drag from x1,y1 to x2,y2", S({"x1": N, "y1": N, "x2": N, "y2": N}, ["x1", "y1", "x2", "y2"])),
 "move": (move, "Move the mouse to x,y without clicking", S({"x": N, "y": N, "wait": N}, ["x", "y"])),
 "key": (key, "Press a key (xdotool name)", S({"key": STR}, ["key"])),
 "screenshot": (screenshot, "Save screenshot, returns path", S({"path": STR})),
 "record": (record, "Record video, returns mp4 path", S({"seconds": N, "fps": N, "path": STR})),
 "game_log": (log, "Last game stdout/stderr", S({})),
}
def reply(i, res=None, err=None):
    m = {"jsonrpc": "2.0", "id": i}
    if err: m["error"] = err
    else: m["result"] = res
    sys.stdout.write(json.dumps(m) + "\n"); sys.stdout.flush()
for line in sys.stdin:
    try: m = json.loads(line)
    except Exception: continue
    meth, i = m.get("method"), m.get("id")
    if meth == "initialize":
        reply(i, {"protocolVersion": m["params"].get("protocolVersion", "2024-11-05"), "capabilities": {"tools": {}}, "serverInfo": {"name": "castle-game", "version": "1"}})
    elif meth == "tools/list":
        reply(i, {"tools": [{"name": k, "description": v[1], "inputSchema": v[2]} for k, v in TOOLS.items()]})
    elif meth == "tools/call":
        p = m["params"]
        try: out = TOOLS[p["name"]][0](p.get("arguments") or {}); reply(i, {"content": [{"type": "text", "text": str(out)}]})
        except Exception as e: reply(i, {"content": [{"type": "text", "text": "error: %r" % e}], "isError": True})
    elif i is not None: reply(i, {})
