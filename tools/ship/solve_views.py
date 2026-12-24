"""Measures a ship from ordinary, slanted pictures, when there are none from straight above or the side. Finds from where each was taken,
and the true places of the marked points. Needs numpy, so Blender's Python runs it:

    C:\\b\\ssg\\tools\\blender\\blender.exe --background --factory-startup --python-exit-code 1 --python tools/ship/solve_views.py -- points.json

points.json:
    {"length_m": 1440, "view": [1280, 720],
     "known": {"bow": [0, -15, 720], "stern": [0, 0, -680]},
     "guess": {"engine": [110, 0, -676], "dome": [0, 95, -430]},
     "pictures": {"pic36": {"from": [-0.7, 0.02, -0.7], "at": {"bow": [17, 378], "engine_s": [1227, 426], "engine_p": [981, 434]}}}}

known: at least two places (right, up, fwd) in metres that set the scale. guess: about where the others are; those with right 0 stay in the middle.
A guess off the middle stands for both sides: mark its starboard one as name_s and its port one as name_p. from: roughly the way from the ship to
the camera. at: pixels in the picture as it was shown, view: the size it was shown at. Six points in each picture, ten points in all, some at different heights.
Prints the places, then a line for views.json for each picture. An error over 5 pixels means a point is marked wrong or is not the same thing in both pictures.
"""
import json, sys
import numpy as np

data = json.load(open(sys.argv[sys.argv.index("--") + 1], encoding="utf-8"))
long, (wide, tall) = data["length_m"], data.get("view", [1280, 720])
known, guess, pics = {k: np.array(v, float) for k, v in data["known"].items()}, {k: np.array(v, float) for k, v in data["guess"].items()}, data["pictures"]
names, order = list(guess), list(pics)
middle = np.array([[g[0] != 0, 1, 1] for g in guess.values()], float)       # what may move
first = np.array(list(guess.values()))


def places(x):
    out = dict(known)
    for n, v in zip(names, x[:first.size].reshape(-1, 3) * middle):
        if v[0]: out[n + "_s"], out[n + "_p"] = v, v * [-1, 1, 1]
        else: out[n] = v
    return out


def turn(w):
    a = np.linalg.norm(w)
    if a < 1e-12: return np.eye(3)
    k = w / a; K = np.array([[0, -k[2], k[1]], [k[2], 0, -k[0]], [-k[1], k[0], 0]]); return np.eye(3) + np.sin(a) * K + (1 - np.cos(a)) * K @ K


def facing(d):
    f = -np.array(d, float) / np.linalg.norm(d); r = np.cross((0, 1, 0), f); r /= np.linalg.norm(r); return np.array([r, np.cross(f, r), f])


start = {k: facing(p["from"]) for k, p in pics.items()}


def errors(x, focal, each=False):
    P, out, per = places(x), [], {}
    for i, k in enumerate(order):
        c = x[first.size + 7 * i:][:7]; q = np.array([P[n] for n in pics[k]["at"]]) @ (turn(c[:3]) @ start[k]).T - [c[3], c[4], 0]
        e = np.stack([wide / 2 + np.exp(c[6]) * q[:, 0] / (q[:, 2] + c[5]), tall / 2 - np.exp(c[6]) * q[:, 1] / (q[:, 2] + c[5])], 1) - np.array(list(pics[k]["at"].values()), float)
        per[k] = e; out += [e.ravel() / 3, [(c[6] - focal) / .35]]
    out.append(((x[:first.size].reshape(-1, 3) - first) / (long * .06)).ravel())   # points without enough pictures stay near the guess
    return per if each else np.concatenate(out)


for k, p in pics.items():
    odd = [n for n in p["at"] if n not in places(first.ravel())]
    if odd: sys.exit(f"{k}: no point is called {', '.join(odd)}; there are {', '.join(places(first.ravel()))}")
best = None
for focal in np.log(wide * np.array([1.0, 1.4, 2.0])):
    x = np.concatenate([first.ravel()] + [[0, 0, 0, 0, 0, long * np.exp(focal) / wide * 1.15, focal]] * len(pics))
    step = np.concatenate([np.ones(first.size)] + [[1e-4, 1e-4, 1e-4, .1, .1, .1, 1e-4]] * len(pics)); r, soft = errors(x, focal), 1.0
    for _ in range(300):
        J = np.stack([(errors(x + step * (np.arange(len(x)) == j), focal) - r) / step[j] for j in range(len(x))], 1); A, g, gain = J.T @ J, J.T @ r, 0
        for _ in range(12):
            d = np.linalg.solve(A + soft * np.diag(np.diag(A) + 1e-9), -g); r2 = errors(x + d, focal)
            if r2 @ r2 < r @ r: x, gain, r, soft = x + d, r @ r - r2 @ r2, r2, max(1e-7, soft * .3); break
            soft *= 4
        if gain < 1e-6 * (r @ r): break
    if best is None or r @ r < best[0]: best = r @ r, x, focal
_, x, focal = best
print("places in metres (right, up, fwd):")
for n, v in places(x).items():
    if not n.endswith("_p"): print(f"  {n:16}", np.round(v, 1).tolist())
print("for views.json (a picture that was held askew is not turned):")
for i, (k, e) in enumerate(errors(x, focal, True).items()):
    c = x[first.size + 7 * i:][:7]; R = turn(c[:3]) @ start[k]; eye = R.T @ [c[3], c[4], -c[5]]; target = eye + R[2] * c[5]
    far = ", ".join(f"{n} {np.linalg.norm(q):.0f}" for n, q in zip(pics[k]["at"], e) if np.linalg.norm(q) > 9)
    print(f'  "{k}": {json.dumps([np.round(eye, 1).tolist(), np.round(target, 1).tolist(), round(float(2 * np.degrees(np.arctan(wide * 9 / 32 / np.exp(c[6])))), 1)])}   error {np.sqrt((e ** 2).mean()):.1f} px' + (f"; over 9 px: {far}" if far else ""))
