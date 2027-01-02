"""Un maillage propre d'après un champ de distance : triangles réguliers, fins où l'on veut, avec des lignes à garder (lèvres, truffe, bord des paupières).

Chaque sommet a des marques (bits) : une par ligne ou plan où il doit rester, FIXE s'il ne bouge plus. Une arête d'une ligne est notée dans `line`."""

import numpy as np

FIXED = 1 << 20


class Mesh:
    def __init__(s, v, t):
        s.v = [np.array(x, float) for x in v]
        s.t, s.of, s.next = {}, [set() for _ in v], 0
        s.bits, s.line = [0] * len(v), {}
        for x in t:
            s.add(*map(int, x))

    def add(s, a, b, c):
        s.t[s.next] = (a, b, c)
        for x in (a, b, c):
            s.of[x].add(s.next)
        s.next += 1

    def drop(s, i):
        for x in s.t.pop(i):
            s.of[x].discard(i)

    def ring(s, a):
        out = set()
        for i in s.of[a]:
            out.update(s.t[i])
        out.discard(a)
        return out

    def edges(s):
        out = set()
        for a, b, c in s.t.values():
            out.add((a, b) if a < b else (b, a)), out.add((b, c) if b < c else (c, b)), out.add((a, c) if a < c else (c, a))
        return out

    def long(s, a, b):
        d = s.v[a] - s.v[b]
        return float(np.sqrt(d @ d))

    def split(s, a, b, at=0.5, bits=None):
        """Un sommet de plus sur une arête."""
        both = s.of[a] & s.of[b]
        m = len(s.v)
        s.v.append(s.v[a] + (s.v[b] - s.v[a]) * at)
        s.of.append(set())
        key = (min(a, b), max(a, b))
        on = s.line.pop(key, None)
        s.bits.append((on or 0) if bits is None else bits | (on or 0))
        if on is not None:
            s.line[min(a, m), max(a, m)] = s.line[min(b, m), max(b, m)] = on
        for i in list(both):
            x = s.t[i]
            s.drop(i)
            s.add(*(m if k == b else k for k in x)), s.add(*(m if k == a else k for k in x))
        return m

    def normal(s, x):
        a, b, c = (s.v[k] for k in x)
        return np.cross(b - a, c - a)

    def collapse(s, a, b, most):
        """a disparaît dans b. Non, si la surface se retournait, se pinçait, ou si une arête devenait trop longue."""
        ba = s.bits[a]
        if ba & FIXED:
            return False
        key = (min(a, b), max(a, b))
        if ba and s.line.get(key) != ba:
            return False
        both = s.of[a] & s.of[b]
        if not both or len((s.ring(a) & s.ring(b))) != len(both):
            return False
        at = s.v[b]
        for i in s.of[a] - both:
            x = s.t[i]
            new = tuple(b if k == a else k for k in x)
            n0, n1 = s.normal(x), s.normal(new)
            l0, l1 = np.sqrt(n0 @ n0), np.sqrt(n1 @ n1)
            if l1 < 1e-12 or n0 @ n1 < 0.35 * l0 * l1:
                return False
            p = [s.v[k] for k in new]
            e = [p[1] - p[0], p[2] - p[1], p[0] - p[2]]
            if l1 < 0.16 * max(k @ k for k in e):  # une écharde
                return False
        for c in s.ring(a):
            if c != b and np.linalg.norm(s.v[c] - at) > most:
                return False
        for i in both:
            s.drop(i)
        for i in list(s.of[a]):
            x = s.t[i]
            s.drop(i)
            s.add(*(b if k == a else k for k in x))
        for e in [e for e in s.line if a in e]:
            on = s.line.pop(e)
            c = e[0] if e[1] == a else e[1]
            if c != b:
                s.line[min(b, c), max(b, c)] = on
        return True

    def flip(s, a, b):
        """L'autre diagonale, si elle évite des angles trop plats."""
        both = list(s.of[a] & s.of[b])
        if len(both) != 2 or (min(a, b), max(a, b)) in s.line:
            return False
        c, d = (next(k for k in s.t[i] if k not in (a, b)) for i in both)
        if c == d or d in s.ring(c):
            return False
        angle = lambda p, q, r: np.arccos(np.clip((q - p) @ (r - p) / max(np.linalg.norm(q - p) * np.linalg.norm(r - p), 1e-12), -1, 1))
        A, B, C, D = (s.v[k] for k in (a, b, c, d))
        if angle(C, A, B) + angle(D, A, B) < np.pi + 1e-3:
            return False
        n0, n1 = s.normal(s.t[both[0]]), s.normal(s.t[both[1]])
        x = s.t[both[0]]
        k = x.index(a)
        ahead = x[(k + 1) % 3] == b  # a puis b dans le premier triangle
        new = ((a, d, c), (d, b, c)) if ahead else ((d, a, c), (b, d, c))
        m0, m1 = s.normal(new[0]), s.normal(new[1])
        u = lambda n: n / max(np.linalg.norm(n), 1e-12)
        if u(n0) @ u(n1) < 0.8 or min(u(m0) @ u(n0), u(m1) @ u(n1), u(m0) @ u(m1)) < 0.75:
            return False
        for i in both:
            s.drop(i)
        s.add(*new[0]), s.add(*new[1])
        return True

    def arrays(s):
        t = np.array(list(s.t.values()))
        used, back = np.unique(t, return_inverse=True)
        of = {int(k): i for i, k in enumerate(used)}
        line = {(of[a], of[b]): on for (a, b), on in s.line.items() if a in of and b in of}
        return np.array([s.v[k] for k in used]), back.reshape(-1, 3), np.array([s.bits[k] for k in used]), line


def cut(m, field, bit, where=None):
    """Coupe les triangles le long de field = 0 (là où where(point) est vrai) : la ligne devient des arêtes."""
    value = field(np.array(m.v))
    near = np.abs(value) < 1e-9
    value[near] = 1e-9
    value = value.tolist()
    for a, b in sorted(m.edges()):
        if value[a] * value[b] < 0:
            lo, hi, at = 0.0, 1.0, value[a] / (value[a] - value[b])
            A, d = m.v[a], m.v[b] - m.v[a]
            for _ in range(12):  # le champ n'est pas droit : on affine
                x = float(field((A + d * at)[None])[0])
                if x * value[a] > 0:
                    lo = at
                else:
                    hi = at
                at = 0.5 * (lo + hi)
            if where is not None and not where((A + d * at)[None])[0]:
                continue
            m.split(a, b, at, bit)
            value.append(1e-12)
    for a, b in m.edges():
        if m.bits[a] & bit and m.bits[b] & bit and (a, b) not in m.line:
            m.line[a, b] = bit
    return m


def gradient(field, p, e=8e-4):
    d = np.zeros_like(p)
    for k in range(3):
        o = np.zeros(3)
        o[k] = e
        d[:, k] = (field(p + o) - field(p - o)) / (2 * e)
    return d


def project(p, field, lines, bits, fixed, steps=4, most=0.02):
    """Ramène les sommets sur la surface, et sur leur ligne. lines: bit -> champ."""
    p = p.copy()
    for _ in range(steps):
        go = ~fixed
        if not go.any():
            break
        q = p[go]
        d, g = field(q), gradient(field, q)
        step = -d[:, None] * g / np.maximum((g * g).sum(1, keepdims=True), 0.05)
        for bit, other in lines.items():
            on = (bits[go] & bit) > 0
            if on.any():
                x = q[on]
                r = np.stack([d[on], other(x)], 1)
                J = np.stack([g[on], gradient(other, x)], 1)
                A = np.einsum("nij,nkj->nik", J, J) + np.eye(2) * 1e-6
                step[on] = -np.einsum("nji,nj->ni", J, np.linalg.solve(A, r[:, :, None])[:, :, 0])
        far = np.linalg.norm(step, axis=1, keepdims=True)
        p[go] = q + step * np.minimum(1, most / np.maximum(far, 1e-12))
    return p


def remesh(m, size, field, lines, passes=8, say=print):
    """size(points): longueur d'arête voulue. field: la surface. lines: bit -> champ de chaque ligne."""
    for k in range(passes):
        # Couper ce qui est long.
        for _ in range(4):
            want = size(np.array(m.v))
            long = [(m.long(a, b) / min(want[a], want[b]), a, b) for a, b in m.edges()]
            long = sorted((x for x in long if x[0] > 1.36), reverse=True)
            if not long:
                break
            for _, a, b in long:
                if m.of[a] & m.of[b]:
                    m.split(a, b)
        # Fondre ce qui est court.
        for _ in range(3):
            want, done, gone = size(np.array(m.v)), 0, set()
            short = sorted((m.long(a, b) / min(want[a], want[b]), a, b) for a, b in m.edges())
            for far, a, b in short:
                if far > 0.74:
                    break
                if a in gone or b in gone or not (m.of[a] & m.of[b]):
                    continue
                if m.bits[a] and not m.bits[b] or m.bits[a] & FIXED:
                    a, b = b, a
                most = 1.36 * min(want[a], want[b])
                if m.collapse(a, b, most):
                    gone.add(a)
                    done += 1
                elif not m.bits[b] & FIXED and m.collapse(b, a, most):
                    gone.add(b)
                    done += 1
            if not done:
                break
        for _ in range(3):
            if not sum(m.flip(a, b) for a, b in m.edges()):
                break
        relax(m, field, lines, 0.6 if k < passes - 1 else 0.45)
        say(f"  passe {k + 1} : {len(m.t)} triangles")
    for _ in range(3):
        for _ in range(3):
            if not sum(m.flip(a, b) for a, b in m.edges()):
                break
        relax(m, field, lines, 0.35)
    return m


def relax(m, field, lines, share):
    """Chaque sommet vers le milieu de ses voisins, sans quitter la surface ni sa ligne."""
    v, bits = np.array(m.v), np.array(m.bits)
    live = np.array([bool(x) for x in m.of])
    fixed = ((bits & FIXED) > 0) | ~live
    e = np.array(list(m.edges()))
    s, n = np.zeros_like(v), np.zeros(len(v))
    plain = bits == 0
    for a, b in ((e[:, 0], e[:, 1]), (e[:, 1], e[:, 0])):
        on = plain[a]
        np.add.at(s, a[on], v[b[on]]), np.add.at(n, a[on], 1)
    if m.line:
        l = np.array(list(m.line))
        for a, b in ((l[:, 0], l[:, 1]), (l[:, 1], l[:, 0])):
            on = ~plain[a]
            np.add.at(s, a[on], v[b[on]]), np.add.at(n, a[on], 1)
    go = ~fixed & (n > 0)
    move = np.zeros_like(v)
    move[go] = (s[go] / n[go, None] - v[go]) * share
    g = gradient(field, v[go])
    g /= np.maximum(np.linalg.norm(g, axis=1, keepdims=True), 1e-9)
    move[go] -= g * (move[go] * g).sum(1, keepdims=True)
    w = v + move
    w = project(w, field, lines, bits, fixed)
    # Un pas qui retourne un triangle est défait.
    t = np.array(list(m.t.values()))
    for _ in range(4):
        n0 = np.cross(v[t[:, 1]] - v[t[:, 0]], v[t[:, 2]] - v[t[:, 0]])
        n1 = np.cross(w[t[:, 1]] - w[t[:, 0]], w[t[:, 2]] - w[t[:, 0]])
        bad = (n0 * n1).sum(1) < 0.2 * np.linalg.norm(n0, axis=1) * np.linalg.norm(n1, axis=1)
        if not bad.any():
            break
        back = np.unique(t[bad])
        w[back] = v[back]
    m.v = list(w)


def report(v, t):
    """Angles et arêtes : ce que vaut un maillage."""
    p = v[t]
    e = np.stack([p[:, 1] - p[:, 0], p[:, 2] - p[:, 1], p[:, 0] - p[:, 2]], 1)
    l = np.linalg.norm(e, axis=2)
    cos = np.stack([-(e[:, (k + 2) % 3] * e[:, k]).sum(1) / (l[:, (k + 2) % 3] * l[:, k]) for k in range(3)], 1)
    a = np.degrees(np.arccos(np.clip(cos, -1, 1))).min(1)
    pairs, n = np.unique(np.sort(np.concatenate([t[:, [0, 1]], t[:, [1, 2]], t[:, [2, 0]]]), axis=1), axis=0, return_counts=True)
    return f"{len(t)} triangles, {len(v)} sommets, plus petit angle {a.min():.0f}°, {np.mean(a < 20) * 100:.1f} % sous 20°, bords {int((n == 1).sum())}, arêtes triples {int((n > 2).sum())}"
