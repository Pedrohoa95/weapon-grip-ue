"""Acha onde a mão pega em cada arma, só pela forma, e grava o encaixe.

  python encaixar_armas.py --teste                      confere o algoritmo em peças de mentira
  python encaixar_armas.py armas.json --ver saida.png   só mede e desenha a faixa da mão (sem Unreal; precisa do Pillow e de "arquivo" .obj)
  UnrealEditor-Cmd <projeto> -run=pythonscript -script="<este arquivo> armas.json" -unattended -nosplash    grava os sockets

armas.json: {"palma": 9.4, "armas": {"Faca": {"malha": "/Game/...", "arquivo": "faca.obj", "comprimento": 32, ...opções}}, "escudos": {...}}
Opções: ponta 'fina'|'grossa' (qual lado é a cabeça, quando a forma não diz); mao (centro da mão, cm da base); cabo (comprimento máximo do cabo, cm);
vira (gume para o outro lado); meio (arco); corda (arco sem corda na malha: fração da meia altura onde ela amarra; grava Corda1 e Corda2).
Encaixe: origem no centro do cabo, Z para a cabeça, X para o gume, escala = unidades da malha por cm, tag = raio em cm.
"""
import json, math, sys
from pathlib import Path

FATIAS = 72
PALMA = 9.4  # largura da mão fechada no cabo, em cm (adulto; troque em "palma")
FOLGA = 0.6  # entre o indicador e a lâmina ou a guarda, em cm


def add(a, b, k=1.0): return (a[0] + b[0] * k, a[1] + b[1] * k, a[2] + b[2] * k)
def dot(a, b): return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]
def cross(a, b): return (a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0])
def unit(a):
    n = math.sqrt(dot(a, a))
    return (a[0] / n, a[1] / n, a[2] / n)
def mean(ps): return tuple(sum(p[i] for p in ps) / len(ps) for i in range(3))


def main_axis(ps):
    """Direção de maior espalhamento dos pontos (iteração de potência na covariância)."""
    c = mean(ps)
    m = [[sum((p[i] - c[i]) * (p[j] - c[j]) for p in ps) for j in range(3)] for i in range(3)]
    v = max(m, key=lambda r: dot(r, r))
    for _ in range(80):
        v = unit(tuple(dot(r, v) for r in m))
    return c, v


def sample(verts, tris, step):
    """Pontos espalhados por igual na superfície."""
    out = []
    for i in range(0, len(tris), 3):
        a, b, c = verts[tris[i]], verts[tris[i + 1]], verts[tris[i + 2]]
        e = max(math.dist(a, b), math.dist(b, c), math.dist(c, a))
        n = min(120, max(1, math.ceil(e / step)))
        for j in range(n + 1):
            for k in range(n + 1 - j):
                out.append(add(add(a, add(b, a, -1), j / n), add(c, a, -1), k / n))
    return out


def slices(ps, o, z, cm):
    """Fatia a arma ao longo de z: centro, largura menor e maior (cm) de cada fatia."""
    x = unit(cross(z, (0, 0, 1) if abs(z[2]) < 0.9 else (1, 0, 0)))
    y = cross(z, x)
    ts = [dot(add(p, o, -1), z) for p in ps]
    lo, hi = min(ts), max(ts)
    bins = [[] for _ in range(FATIAS)]
    for p, t in zip(ps, ts):
        q = add(p, o, -1)
        bins[min(FATIAS - 1, int((t - lo) / (hi - lo) * FATIAS))].append((dot(q, x), dot(q, y)))
    res = []
    for i, b in enumerate(bins):
        if len(b) < 3:
            res.append(None)
            continue
        w = []
        for a in range(12):
            ca, sa = math.cos(a * math.pi / 12), math.sin(a * math.pi / 12)
            d = [u * ca + v * sa for u, v in b]
            w.append(max(d) - min(d))
        us, vs = [q[0] for q in b], [q[1] for q in b]
        mid = add(add(add(o, z, lo + (i + 0.5) * (hi - lo) / FATIAS), x, (min(us) + max(us)) / 2), y, (min(vs) + max(vs)) / 2)
        res.append((mid, min(w) / cm, max(w) / cm))
    return res


def handle_run(sl):
    """O cabo: trecho seguido que cabe na mão, com grossura constante; vence o mais comprido e redondo (a ponta da lâmina também cabe)."""
    best, top = (0, 0), 0
    for i in range(len(sl)):
        ws, score = [], 0
        for j in range(i, len(sl)):
            s = sl[j]
            if not s or not 0.9 <= s[2] <= 6.5 or s[1] / s[2] < 0.42:
                break
            ws.append(s[2])
            if max(ws) > 1.6 * min(ws):
                break
            score += s[1] / s[2]
            if score > top:
                best, top = (i, j + 1), score
    return best


def blade_start(sl, a, b):
    """Onde a mão tem de parar: a fatia em que a arma engrossa de vez (amarração, guarda, lâmina) a partir do miolo do cabo."""
    ws = sorted(s[2] for s in sl[a:a + max(3, (b - a) // 2)] if s)
    base = ws[len(ws) // 2]
    for i in range((a + b) // 2, b - 1):
        if all(s and s[2] > 1.12 * base for s in sl[i:i + 3]):
            return i
    return b


def find_middle(ps, o, z, cm, length, cord=None):
    """Arco: a mão vai ao meio da madeira. Na fatia do meio a corda é o grupo fino; a frente é o lado oposto a ela."""
    ts = [dot(add(p, o, -1), z) for p in ps]
    mid = (max(ts) + min(ts)) / 2
    near = [p for p, t in zip(ps, ts) if abs(t - mid) < 2 * cm]
    x = unit(cross(z, main_axis([add(p, z, -dot(add(p, o, -1), z)) for p in near])[1]))
    x = cross(x, z)
    if cord:  # malha sem corda: as pontas ficam para trás da madeira
        c = mean(near)
        ends = [[p for p, t in zip(ps, ts) if abs(t - mid - k * cord * length * cm / 2) < cm] for k in (1, -1)]
        back = add(add(mean(ends[0]), mean(ends[1])), c, -2)
        x = unit(add(tuple(-q for q in back), z, dot(back, z)))
        y = cross(z, x)
        r = sum(max(dot(p, d) for p in near) - min(dot(p, d) for p in near) for d in (x, y)) / cm / 4
        return {'o': c, 'x': x, 'z': z, 'r': r, 'cm': cm, 'run': (length / 2 - 5, length / 2 + 5), 'at': length / 2, 'cordas': [mean(e) for e in ends]}
    near.sort(key=lambda p: dot(p, x))
    cut = max(range(1, len(near)), key=lambda i: dot(near[i], x) - dot(near[i - 1], x))
    def width(g): return dot(g[-1], x) - dot(g[0], x)
    string, wood = sorted((near[:cut], near[cut:]), key=width)
    if dot(add(mean(wood), mean(string), -1), x) < 0:
        x = tuple(-q for q in x)
    y = cross(z, x)
    c = mean(wood)
    side = [dot(p, y) for p in wood]
    r = (width(wood) + max(side) - min(side)) / cm / 4
    return {'o': c, 'x': x, 'z': z, 'r': r, 'cm': cm, 'run': (length / 2 - 5, length / 2 + 5), 'at': length / 2}


def find_grip(verts, tris, length, opt):
    """Devolve origem, eixos X e Z do encaixe (espaço da malha), raio em cm, unidades por cm e o trecho do cabo."""
    size = max(max(v[i] for v in verts) - min(v[i] for v in verts) for i in range(3))
    ps = sample(verts, tris, size / 150)
    o, z = main_axis(ps)
    ts = [dot(p, z) for p in ps]
    cm = (max(ts) - min(ts)) / length
    a = b = 0
    if opt.get('meio'):
        return find_middle(ps, o, z, cm, length, opt.get('corda'))
    for _ in range(3):  # a cabeça do machado entorta o eixo: refaz pelo miolo do cabo
        sl = slices(ps, o, z, cm)
        a, b = handle_run(sl)
        if b - a < 5:
            raise ValueError('cabo não encontrado')
        o, z = main_axis([s[0] for s in sl[a:b]])
    sl = slices(ps, o, z, cm)
    a, b = handle_run(sl)
    # A cabeça fica do lado em que sobra mais arma depois do cabo.
    front, back = FATIAS - b, a
    if opt.get('ponta'):
        n = max(3, FATIAS // 12)
        w0, w1 = (sum(s[2] for s in part if s) for part in (sl[:n], sl[-n:]))
        flip = (w0 < w1) == (opt['ponta'] == 'fina')
    else:
        flip = back > front
    if flip:
        z = tuple(-q for q in z)
        sl = slices(ps, o, z, cm)
        a, b = handle_run(sl)
    unit_bin = length / FATIAS
    b = min(b, a + int(opt.get('cabo', length) / unit_bin))
    b = blade_start(sl, a, b)
    run = (b - a) * unit_bin
    if run <= 1.9 * PALMA:
        at = b * unit_bin - PALMA / 2 if run > PALMA else (a + b) / 2 * unit_bin  # cabo curto: mão junto da guarda
    else:
        at = a * unit_bin + max(PALMA * 0.65, run * 0.3)  # cabo longo: mão perto da ponta de baixo
    at = min(at, b * unit_bin - PALMA / 2 - FOLGA)  # a mão nunca encosta na lâmina, mesmo que o mínimo passe do pomo
    at = max(opt.get('mao', at), PALMA * 0.45)
    i = min(FATIAS - 1, int(at / unit_bin))
    near = [s for s in sl[max(0, i - 3):i + 4] if s]
    origin = mean([s[0] for s in near])
    ts = [dot(add(p, origin, -1), z) for p in ps]
    origin = add(origin, z, at * cm + min(ts))
    radius = sum(s[1] + s[2] for s in near) / len(near) / 4
    # Frente: para onde a cabeça avança; se ela é igual dos dois lados, a direção mais larga (o gume).
    x0 = unit(cross(z, (0, 0, 1) if abs(z[2]) < 0.9 else (1, 0, 0)))
    y0 = cross(z, x0)
    head = [add(p, origin, -1) for p in ps if dot(add(p, origin, -1), z) > (b * unit_bin - at) * cm]
    if len(head) < 10:
        head = [add(p, origin, -1) for p in ps]
    dirs = [add(tuple(q * math.cos(t * math.pi / 36) for q in x0), y0, math.sin(t * math.pi / 36)) for t in range(36)]
    spans = [(max(dot(p, d) for p in head), -min(dot(p, d) for p in head)) for d in dirs]
    k = max(range(36), key=lambda t: sum(spans[t]))
    x = dirs[k] if spans[k][0] >= spans[k][1] else tuple(-q for q in dirs[k])
    if opt.get('vira'):
        x = tuple(-q for q in x)
    return {'o': origin, 'x': x, 'z': z, 'r': radius, 'cm': cm, 'run': (a * unit_bin, b * unit_bin), 'at': at}


def find_straps(verts, tris, length):
    """As alças são as duas tiras parecidas em crista, fora da borda."""
    lo = [min(v[i] for v in verts) for i in range(3)]
    ext = [max(v[i] for v in verts) - lo[i] for i in range(3)]
    k = ext.index(min(ext))
    i, j = [a for a in range(3) if a != k]
    cm = max(ext) / length
    cell = 0.6 * cm
    ps = sample(verts, tris, cell * 0.7)
    best = None
    for side in (1, -1):
        top = {}
        for p in ps:
            c = (int((p[i] - lo[i]) / cell), int((p[j] - lo[j]) / cell))
            if c not in top or p[k] * side > top[c][k] * side:
                top[c] = p
        up = set()
        for (a, b), p in top.items():
            # Crista: mais alta que os dois lados. Parede curva sobe só de um lado e não conta.
            for da, db in ((4, 0), (0, 4)):
                q, w = top.get((a + da, b + db)), top.get((a - da, b - db))
                if q and w and p[k] * side - max(q[k] * side, w[k] * side) > 0.35 * cm:
                    up.add((a, b))
        ni, nj = ext[i] / cell, ext[j] / cell
        groups = []
        while up:
            todo, g, rim = [up.pop()], [], False
            while todo:
                a, b = todo.pop()
                g.append(top[(a, b)])
                rim = rim or not (0.08 < a / ni < 0.92 and 0.08 < b / nj < 0.92)
                for q in ((a + da, b + db) for da in (-1, 0, 1) for db in (-1, 0, 1)):
                    if q in up:
                        up.remove(q)
                        todo.append(q)
            if not rim:  # a borda do escudo também é alta
                groups.append(g)
        # O par de alças é espelhado: mesma altura, uma de cada lado do meio.
        groups = [g for g in groups if len(g) >= 5]
        for n, g in enumerate(groups):
            for h in groups[n + 1:]:
                a, b = mean(g), mean(h)
                for w, t in ((i, j), (j, i)):
                    mid = 2 * lo[w] + ext[w]
                    if abs(a[w] + b[w] - mid) < 4 * cm and abs(a[t] - b[t]) < 2.5 * cm and abs(a[w] - b[w]) > 6 * cm:
                        score = min(len(g), len(h))
                        if not best or score > best[0]:
                            best = (score, (g, h), side, t)
    if not best:
        raise ValueError('alças não encontradas')
    out = []
    for g in best[1]:
        c, z = mean(g), tuple(1.0 if a == best[3] else 0.0 for a in range(3))  # as alças correm ao longo do escudo
        n = tuple(best[2] if a == k else 0 for a in range(3))
        ts = [dot(add(p, c, -1), z) for p in g]
        half = max(ts) - min(ts)
        mid = [p for p, t in zip(g, ts) if abs(t - (max(ts) + min(ts)) / 2) < half * 0.2]
        out.append({'o': mean(mid), 'x': n, 'z': z, 'r': 0.8, 'cm': cm, 'run': (0, half / cm), 'at': half / cm / 2})
    return out


def self_check():
    """Martelo de mentira, deitado em Y: cabo de 30 com raio 1,5 e cabeça só para +X."""
    V, T = [], []
    def tube(r, y0, y1):
        n = len(V)
        for y in (y0, y1):
            V.extend((r * math.cos(k * math.pi / 8), y, r * math.sin(k * math.pi / 8)) for k in range(16))
        for k in range(16):
            q = (k + 1) % 16
            T.extend((n + k, n + q, n + 16 + k, n + q, n + 16 + q, n + 16 + k))
    tube(1.5, 0, 30)
    n = len(V)
    V.extend((x, y, z) for x in (-2, 14) for y in (30, 36) for z in (-2, 2))
    for q in ((0, 1, 3, 2), (4, 5, 7, 6), (0, 1, 5, 4), (2, 3, 7, 6), (0, 2, 6, 4), (1, 3, 7, 5)):
        T.extend(n + k for k in (q[0], q[1], q[2], q[0], q[2], q[3]))
    g = find_grip(V, T, 36, {})
    assert g['z'][1] > 0.99 and g['x'][0] > 0.9, g
    # Faca de mentira: cabo de 11 cm e lâmina que começa um pouco mais larga que ele. A mão tem de caber antes dela.
    V, T = [], []
    tube(1.4, 0, 11)
    n = len(V)
    V.extend((x, y, z) for x in (-2, 2) for y in (11, 30) for z in (-1.2, 1.2))
    for q in ((0, 1, 3, 2), (4, 5, 7, 6), (0, 1, 5, 4), (2, 3, 7, 6), (0, 2, 6, 4), (1, 3, 7, 5)):
        T.extend(n + k for k in (q[0], q[1], q[2], q[0], q[2], q[3]))
    k = find_grip(V, T, 30, {})
    assert k['at'] + PALMA / 2 < 11.3, k
    assert abs(g['r'] - 1.5) < 0.15 and 5 < g['o'][1] < 15 and abs(g['o'][0]) < 0.3, g


def read_obj(path):
    verts, tris = [], []
    for line in Path(path).read_text(errors='ignore').splitlines():
        p = line.split()
        if p[:1] == ['v']:
            verts.append(tuple(float(q) for q in p[1:4]))
        elif p[:1] == ['f']:
            n = [int(q.split('/')[0]) for q in p[1:]]
            n = [q - 1 if q > 0 else len(verts) + q for q in n]
            for k in range(1, len(n) - 1):
                tris += (n[0], n[k], n[k + 1])
    return verts, tris


def find(kind, o, verts, tris):
    return find_straps(verts, tris, o['comprimento']) if kind == 'escudos' else [find_grip(verts, tris, o['comprimento'], o)]


def report(name, socket, g, length):
    return 'ENCAIXE %s.%s raio=%.1f cm cabo=%.1f-%.1f de %g mão=%.1f-%.1f' % (name, socket, g['r'], *g['run'], length, g['at'] - PALMA / 2, g['at'] + PALMA / 2)


def preview(config, base, out):
    """Silhueta de lado com régua em cm e a faixa azul da mão: é aqui que se vê a mão em cima da lâmina antes de abrir o jogo."""
    from PIL import Image, ImageDraw
    jobs = [(n, o) for n, o in config.get('armas', {}).items() if o.get('arquivo')]
    im = Image.new('RGB', (1300, 230 * max(1, len(jobs))), 'white')
    d = ImageDraw.Draw(im)
    for row, (name, o) in enumerate(jobs):
        verts, tris = read_obj(base / o['arquivo'])
        g = find('armas', o, verts, tris)[0]
        print(report(name, 'Pega', g, o['comprimento']))
        k, top = min(40.0, 1240 / o['comprimento']), row * 230
        def px(c): return 30 + c * k
        d.rectangle((px(g['at'] - PALMA / 2), top + 30, px(g['at'] + PALMA / 2), top + 220), fill=(190, 215, 255))
        for p in sample(verts, tris, 0.1 * g['cm']):
            q = add(p, g['o'], -1)
            d.point((px(dot(q, g['z']) / g['cm'] + g['at']), top + 130 - dot(q, g['x']) / g['cm'] * k), 'black')
        for c in range(0, int(o['comprimento']) + 1, 2 if o['comprimento'] < 60 else 10):
            d.text((px(c), top + 14), str(c), 'red')
        d.text((4, top + 2), name, 'blue')
    im.save(out)


def grava(config):
    import unreal as u
    lib, failed = u.EditorAssetLibrary, []
    for kind in ('armas', 'escudos'):
        for name, o in config.get(kind, {}).items():
            mesh = lib.load_asset(o['malha'])
            if not mesh:
                failed.append(name)
                u.log_error('ENCAIXE sem malha ' + name)
                continue
            verts, tris = [], []
            for s in range(mesh.get_num_sections(0)):
                v, t, *_ = u.ProceduralMeshLibrary.get_section_from_static_mesh(mesh, 0, s)
                tris += [i + len(verts) for i in t]
                verts += [(p.x, p.y, p.z) for p in v]
            try:
                grips = find(kind, o, verts, tris)
            except ValueError as e:
                failed.append(name)
                u.log_error('ENCAIXE %s: %s' % (name, e))
                continue
            sockets = list(zip(('Pega', 'Pega2'), grips))
            sockets += [('Corda%d' % (i + 1), dict(grips[0], o=c)) for i, c in enumerate(grips[0].get('cordas', ()))]
            for socket, g in sockets:
                old = mesh.find_socket(socket)
                if old:
                    mesh.remove_socket(old)
                k = u.new_object(u.StaticMeshSocket, mesh)
                k.set_editor_property('socket_name', socket)
                k.set_editor_property('relative_location', u.Vector(*g['o']))
                k.set_editor_property('relative_rotation', u.MathLibrary.make_rot_from_zx(u.Vector(*g['z']), u.Vector(*g['x'])))
                k.set_editor_property('relative_scale', u.Vector(g['cm'], g['cm'], g['cm']))
                k.set_editor_property('tag', '%.2f' % g['r'])
                mesh.add_socket(k)
                u.log(report(name, socket, g, o['comprimento']))
            if not lib.save_loaded_asset(mesh, False):
                failed.append(name)
                u.log_error('ENCAIXE %s: não gravou (o jogo ou o editor está aberto?)' % name)
    u.log('ENCAIXES prontos, falhas: %s' % (failed or 'nenhuma'))


def main(args):
    global PALMA
    self_check()
    if args[:1] == ['--teste']:
        print('ok')
        return
    if not args:
        sys.exit(__doc__)
    config = json.loads(Path(args[0]).read_text(encoding='utf-8'))
    PALMA = config.get('palma', PALMA)
    if '--ver' in args:
        preview(config, Path(args[0]).resolve().parent, args[args.index('--ver') + 1])
    else:
        grava(config)


if __name__ == '__main__':
    main(sys.argv[1:])
