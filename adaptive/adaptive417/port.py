# SPDX-License-Identifier: GPL-2.0-or-later
"""Rebuild the Adaptive 4.15 model shader assets from a study/fast-<tag> folder.

usage: port.py <fast-<tag> folder> <outdir> [--check <assets dir to compare against>]

Writes <outdir>/assets/{100..112,121..132}.bin and <outdir>/assets.rc (same text as
adaptive415/assets.rc). Intermediate .ll files go to <outdir>/work. Nothing under the
project tree is modified.

The chain reproduces how each 4.15 asset was actually made (see README notes in the
report). Per resource id:

  1440 bank                            1080 bank (id+20)
  100 weights.bin (split)              -
  101 gap(p3)                          121 gap(p3)
  102 gap(p10)                         122 post414(gap(p10))
  103 split p0                         123 split p0
  104 split p1                         124 split p1
  105 edge.hlsl PASS=2                 125 split p2
  106 edge.hlsl PASS=4                 126 gap(p4)
  107 gap(p5)                          127 gap(p5)
  108 opt43 dfs(compact(p6))           128 compact(p6)
  109 edge.hlsl PASS=7                 129 split p7
  110 opt43 all(compact(p8))           130 compact(p8)
  111 edge.hlsl PASS=9                 131 gap(p9)
  112 gap(p11)                         132 gap(p11)

Model-specific inputs (from the fast-<tag> folder): p3d.bin p6.bin p8.bin p10d.bin p11.bin.
Everything else comes from repo-check4/tools/model (identical to its one/split copies) and adaptive417/edge.hlsl.
"""
import os, re, sys, struct, subprocess as sp, hashlib, shutil
from collections import Counter
from pathlib import Path as P

N = P(__file__).resolve().parent.parent                # staged build tree (build.cmd copies this file to out\adaptive417)
SPLIT = N / 'repo-check4/tools/model'                 # original split shaders and weights, made by tools/model/build.py from the SDK
ASM = N / 'repo-check4/tools/asm.exe'                 # uses dxcompiler.dll next to it
SDK_DXC = P(r'C:\Program Files (x86)\Windows Kits\10\bin\10.0.26100.0\x64\dxc.exe')  # adaptive3/audit.py
RGA_DXC = P(os.environ['DXC_RGA'])                    # DXC 1.8.2502.8: edge shaders, opt43, isa413 dumps
EDGE = N / 'adaptive417/edge.hlsl'

BANK_PASS = {101: 3, 102: 10, 103: 0, 104: 1, 105: 2, 106: 4, 107: 5, 108: 6, 109: 7, 110: 8, 111: 9, 112: 11}


def dump(dxc, binfile):
    return sp.check_output([str(dxc), '-dumpbin', str(binfile)]).decode()


def assemble(text, ll, out):
    ll.write_bytes(text.encode())
    sp.run([str(ASM), '-', str(ll), str(out)], check=True)


# ---------------------------------------------------------------- step 1: audit.py
def source_ll(model, work):
    """adaptive3/audit.py: dxc -dumpbin of every pass. Model passes from the fast folder."""
    ll = {}
    for i in range(12):
        d = model if i in (3, 6, 8, 10, 11) else SPLIT
        fn = d / ('p%d%s.bin' % (i, 'd' if i in (3, 10) else ''))
        s = dump(SDK_DXC, fn)
        (work / f'p{i}.ll').write_text(s)            # same CRLF round trip as audit.py
        ll[i] = (work / f'p{i}.ll').read_text()
    return ll


# ---------------------------------------------------------------- step 2: adaptive3 build.py
def gap_shift(text, i, gap):
    """adaptive3/build.py for passes 3,4,5,9,10,11: shift scratch region offsets by the
    resolution-specific gap and lower validator version 1.9 -> 1.8."""
    nums = {3: [33304432, 66562736], 4: [33273664], 5: [66547328], 9: [66547328],
            10: [66547328], 11: [33304432, 66562736]}[i]
    for n in nums:
        old = ', ' + str(n) + '\n'
        want = 19 if i == 10 else 1
        assert text.count(old) == want, ('gap constant count', i, n, text.count(old), want)
        text = text.replace(old, ', ' + str(n - gap * (2 if n >= 66547328 else 1)) + '\n')
    if '!dx.valver = !{!2}' in text:
        text = text.replace('!2 = !{i32 1, i32 9}', '!2 = !{i32 1, i32 8}')
    return text


def compact(text, i, gap):
    """adaptive3/compact.py for passes 6,8 (the untiled 'Compact' variant that 4.0 shipped)."""
    def change(m):
        n = int(m[1])
        return ', ' + str(n - gap * (2 if n >= 66547328 else 1))
    text, n = re.subn(r', (33[23]\d{5}|665\d{5}|666\d{5}|74905200)(?=\n)', change, text)
    assert n == (10 if i == 6 else 8), ('compact constant count', i, n)
    return text


# ---------------------------------------------------------------- step 3: opt43.py + scale43.py
def scale43(s, mode):
    d = dict(re.findall(r'^  (%v\d+) = (.*)', s, re.M))

    def shift(x):
        f = struct.unpack('>d', bytes.fromhex(x[2:]))[0] if x.startswith('0x') else float(x)
        assert abs(f) < 2**30 and (f == 0 or abs(f) > 2**-60)
        assert struct.unpack('f', struct.pack('f', f))[0] == f
        return '0x' + struct.pack('>d', f / 256).hex().upper()
    extra = []; cache = {}

    def scaled(x):
        if not x.startswith('%'): return shift(x)
        if x in cache: return cache[x]
        expr = d[x]; z = '%sc' + x[2:]
        a = re.fullmatch(r'(fadd|fsub|fmul) fast float (.*), (.*)', expr)
        if a and a[1] == 'fmul' and not a[3].startswith('%'):
            rhs = 'fmul fast float ' + a[2] + ', ' + shift(a[3])
        elif a and a[1] != 'fmul':
            rhs = a[1] + ' fast float ' + scaled(a[2]) + ', ' + scaled(a[3])
        else:
            rhs = 'fmul fast float ' + x + ', 3.906250e-03'
        extra.append(z + ' = ' + rhs); cache[x] = z
        return z
    lines = []; n = 0
    for x in s.splitlines():
        m = re.fullmatch(r'  (%v\d+) = fmul fast float (%v\d+), 3.906250e-03', x)
        if m and (mode != 'first' or n < 16) and (mode != 'last' or int(m[1][2:]) > 9000):
            val = scaled(m[2]); n += 1
            assert extra and extra[-1].startswith(val + ' = ')
            extra[-1] = extra[-1].replace(val + ' = ', m[1] + ' = ')
            cache[m[2]] = m[1]
            lines.extend('  ' + y for y in extra); extra.clear()
        else:
            lines.append(x)
    live = set(); out = []
    for x in reversed(lines):
        m = re.match('  (%(?:v|sc)\\d+) = ', x)
        if m and m[1] not in live and 'createHandle' not in x: continue
        live.update(re.findall(r'%(?:v|sc)\d+', x)); out.append(x)
    return '\n'.join(reversed(out)) + '\n', n


def opt43(t, mode):
    """opt43.make(): drop the 1440p tail guard (10 x 64 = 640 exactly), then
    'dfs' = reorder so each value is computed right before first use (pass 6),
    'all' = fold the /256 requantization scale into the preceding constants (pass 8)."""
    fold = mode in ['first', 'last', 'all', 'both']
    variant = mode
    if fold: mode = 'bound' if mode != 'both' else 'dfs'
    assert '!11 = !{i32 64, i32 1, i32 1}' in t
    a = t.index('  %5 ='); b = t.index('  %12 ='); c = t.index('  br label', b); d = t.index('  ret void', c)
    body = [x.strip() for x in t[b:c].strip().splitlines() if x.strip()]
    if mode != 'bound':
        defs = {x.split(' = ')[0]: x for x in body if x.startswith('%')}
        done = set(); seq = []

        def emit(x):
            if x in done or x not in defs: return
            done.add(x)
            refs = re.findall(r'%\d+', defs[x].split(' = ')[1])
            if mode == 'rev': refs.reverse()
            for y in refs: emit(y)
            seq.append(defs[x])
        for x, line in defs.items():
            if 'rawBufferLoad' in line: emit(x)
        for x, line in defs.items():
            if mode in ['dfs', 'rev'] and 'Round_ne' in line: emit(x)
            if mode == 'sink' and 'fmul ' not in line: emit(x)
        for line in body:
            if not line.startswith('%'):
                assert 'rawBufferStore' in line, line
                for x in re.findall(r'%\d+', line): emit(x)
                seq.append(line)
        assert sorted(seq) == sorted(body)
        body = seq
    t = t[:a] + ''.join('  ' + x + '\n' for x in body) + t[d:]
    t = re.sub(r'%(\d+)', r'%v\1', t)
    folded = None
    if fold:
        t, folded = scale43(t, variant)
    return re.sub(r'(?m)^declare .*cbufferLoadLegacy.*$', '', t), folded


# ---------------------------------------------------------------- step 4: post414.py (generalized)
def post414(s):
    """post414.py on the 1080p pass-10 (postpass) shader: constant half-output bounds
    (960x540, no partial groups), no early-out branch, and every 3x3 neighbour address
    of region C computed from one shared tile base.

    The original script hard-codes thin's SSA numbers for the ten border-path address
    adds (%v701 ... %v1453, %v2276) and the exit label (%v4300). Those numbers depend on
    the shader length, so here they are located by pattern and checked semantically."""
    s = s.replace('\n\n', '\n')
    C = 33648256
    assert {(i & 1 | ((i >> 1) & 14), 2 * (i >> 5) + ((i >> 1) & 1)) for i in range(64)} == {(x, y) for x in range(16) for y in range(4)}
    assert 966 * 2 + 540 * 6 <= ((1920 + 1080 * 3 + 43) // 32) * 32
    assert 33648256 + 541 * 30752 + 962 * 16 <= 33648256 + 16777216

    def one(a, b):
        nonlocal s
        assert s.count(a) == 1, ('post414 anchor', a, s.count(a))
        s = s.replace(a, b)
    # prologue anchors (before any weight-dependent code; identical numbering expected)
    for line in ['  %v15 = sdiv i32 %v13, 2', '  %v16 = sdiv i32 %v14, 2', '  %v27 = or i32 %v26, %v18',
                 '  %v28 = add i32 %v23, %v25', '  %v38 = add i32 %v27, 1', '  %v39 = add i32 %v28, 1',
                 '  %v70 = add i32 %v28, 1', '  %v92 = add i32 %v28, 2', '  %v54 = add i32 %v46, 16',
                 '  %v62 = add i32 %v46, 32']:
        assert line + '\n' in s, ('prologue', line)
    one('icmp uge i32 %v27, %v15', 'icmp uge i32 %v27, 960')
    one('icmp uge i32 %v28, %v16', 'icmp uge i32 %v28, 540')
    m = re.findall(r'br i1 %v31, label (%v\d+), label %v32\n', s)
    assert len(m) == 1
    exit_label = m[0]
    one(f'br i1 %v31, label {exit_label}, label %v32', 'br label %v32')
    one('icmp ult i32 %v38, %v15', 'icmp ult i32 %v38, 960')
    one('icmp ult i32 %v39, %v16', 'icmp ult i32 %v39, 540')
    one('  %v29 =', '  %tileX = shl i32 %v27, 4\n  %tileRow = call i32 @dx.op.tertiary.i32(i32 49, i32 30752, i32 %v28, i32 %tileX)\n  %tile = add i32 %tileRow, 33648256\n  %v29 =')
    one('  %v48 = add i32 %v47, 33648256', '  %v48 = add i32 %tile, 0')

    defs = dict(re.findall(r'^  (%[\w.]+) = (.*)$', s, re.M))
    rows = {'%v28': 0, '%v70': 1, '%v92': 2}

    def col(v):
        """byte offset of a column operand relative to (%v27<<4), or None."""
        e = defs.get(v, '')
        if re.fullmatch(r'shl i32 %v27, 4', e): return 0
        mm = re.fullmatch(r'add i32 (%[\w.]+), (\d+)', e)
        if mm:
            b = col(mm[1])
            return None if b is None else b + int(mm[2])
        if v == '%v46': return 0
        mm = re.fullmatch(r'phi i32 \[ (%[\w.]+), .*', e)
        if mm: return col(mm[1])
        return None

    def row(v):
        """row offset relative to %v28 (phis resolved through their first incoming value)."""
        if v == '%v28': return 0
        e = defs.get(v, '')
        mm = re.fullmatch(r'add i32 (%[\w.]+), (\d+)', e)
        if mm:
            b = row(mm[1])
            return None if b is None else b + int(mm[2])
        mm = re.fullmatch(r'phi i32 \[ (%[\w.]+), (%[\w.]+) \](?:, \[ (%[\w.]+), (%[\w.]+) \])*', e)
        if mm:
            vals = {row(x) for x in re.findall(r'\[ (%[\w.]+), ', e)}
            return vals.pop() if len(vals) == 1 else row(mm[1])
        return None
    assert re.fullmatch(r'shl i32 %v27, 4', defs.get('%v46', '')) or defs.get('%v46'), 'v46'
    # border-path neighbour loads: '%vK = add i32 %v(K-1), 33648256' after the prologue
    border = [(int(k), int(j)) for k, j in re.findall(r'^  %v(\d+) = add i32 %v(\d+), 33648256$', s, re.M) if int(k) > 108]
    assert len(border) == 10, ('border neighbour adds', len(border))
    thin_order = [30752 * (j // 3) + 16 * (j % 3) for j in range(9)] + [30768]
    for (k, j), want in zip(border, thin_order):
        assert j == k - 1
        mm = re.fullmatch(r'call i32 @dx.op.tertiary.i32\(i32 49, i32 30752, i32 (%[\w.]+), i32 (%[\w.]+)\)  ; UMad\(a,b,c\)', defs[f'%v{j}'])
        assert mm, defs[f'%v{j}']
        r, c = row(mm[1]), col(mm[2])
        assert r is not None and c is not None and 30752 * r + c == want, ('border offset', k, r, c, want)
        one(f'%v{k} = add i32 %v{k-1}, 33648256', f'%v{k} = add i32 %tile, {want}')
    # interior neighbour loads 2..9 (prologue numbering)
    for j, k in enumerate([56, 64, 72, 79, 86, 94, 101, 108], 1):
        s, n = re.subn(fr'  %v{k-1} = call i32 @dx.op.tertiary.i32.*\n  %v{k} = add i32 .*', f'  %v{k} = add i32 %v48, {30752*(j//3)+16*(j%3)}', s)
        assert n == 1, ('interior', k)
    # Remove unused integer address calculations.
    for _ in range(8):
        uses = Counter(re.findall(r'%v\d+\b', s))
        s = re.sub(r'^  (%v\d+) = (?:add i32|shl i32|phi i32|icmp uge|or i1|call i32 @dx.op.tertiary.i32).*\n', lambda m: '' if uses[m[1]] == 1 else m[0], s, flags=re.M)
    return s, exit_label, [k for k, _ in border]


# ---------------------------------------------------------------- driver
def build(model, outdir):
    model = P(model).resolve(); outdir = P(outdir).resolve()
    for f in ['p3d.bin', 'p6.bin', 'p8.bin', 'p10d.bin', 'p11.bin']:
        assert (model / f).is_file(), model / f
    work = outdir / 'work'; assets = outdir / 'assets'
    work.mkdir(parents=True, exist_ok=True); assets.mkdir(parents=True, exist_ok=True)
    ll = source_ll(model, work)
    notes = []
    for H, blocks in [(1440, 167), (1080, 251)]:
        gap = blocks * 65536
        bank = 0 if H == 1440 else 20
        for num, i in BANK_PASS.items():
            out = assets / f'{num+bank}.bin'
            tmp = work / f'{H}-{i}'
            if i in (3, 4, 5, 9, 10, 11) and not (H == 1440 and i in (4, 9)):
                assemble(gap_shift(ll[i], i, gap), tmp.with_suffix('.ll'), tmp.with_suffix('.bin'))
                if H == 1080 and i == 10:
                    # adaptive3 1080-10.bin -> rga dxc -dumpbin (isa413/dump.py) -> post414.py
                    text, lab, ks = post414(dump(RGA_DXC, tmp.with_suffix('.bin')).replace('\r', ''))
                    notes.append(f'post414: exit label {lab}, border adds {ks}')
                    assemble(text, work / 'post414.ll', out)
                else:
                    shutil.copyfile(tmp.with_suffix('.bin'), out)
            elif i in (6, 8):
                assemble(compact(ll[i], i, gap), tmp.with_suffix('.ll'), tmp.with_suffix('.bin'))
                if H == 1440:
                    # 4.0 108/110 -> rga dxc -dumpbin (opt43/{6,8}.ll) -> opt43 p6dfs / p8all
                    src = dump(RGA_DXC, tmp.with_suffix('.bin')).replace('\r', '')
                    text, folded = opt43(src, 'dfs' if i == 6 else 'all')
                    if folded is not None: notes.append(f'opt43 p8all: folded {folded} requantization scales')
                    assemble(text, work / f'opt43-p{i}.ll', out)
                else:
                    shutil.copyfile(tmp.with_suffix('.bin'), out)
            elif H == 1440 and i in (2, 4, 7, 9):
                sp.run([str(RGA_DXC), '-O3', '-T', 'cs_6_2', '-E', 'clearEdge', '-D', f'PASS={i}', '-Fo', str(out), str(EDGE)],
                       check=True, stdout=sp.DEVNULL)
            else:   # 0, 1, and 1080p 2, 7: original split shaders
                shutil.copyfile(SPLIT / f'p{i}.bin', out)
    shutil.copyfile(SPLIT / 'weights.bin', assets / '100.bin')
    ids = list(range(100, 113)) + list(range(121, 133))
    (outdir / 'assets.rc').write_text(''.join(f'{n} RCDATA "assets/{n}.bin"\n' for n in ids))
    return ids, notes


if __name__ == '__main__':
    args = sys.argv[1:]
    check = None
    if '--check' in args:
        k = args.index('--check'); check = P(args[k + 1]); del args[k:k + 2]
    if len(args) != 2:
        sys.exit(__doc__)
    ids, notes = build(args[0], args[1])
    for n in notes: print(n)
    out = P(args[1]).resolve() / 'assets'
    if check:
        same = 0
        for n in ids:
            a = (out / f'{n}.bin').read_bytes(); b = (check / f'{n}.bin').read_bytes()
            ok = a == b; same += ok
            print(n, 'identical' if ok else 'DIFFERENT', hashlib.sha256(a).hexdigest()[:16], len(a))
        print(f'{same}/{len(ids)} byte-identical to {check}')
        rc = P(args[1]).resolve() / 'assets.rc'
        ref = check.parent / 'assets.rc'
        if ref.is_file(): print('assets.rc', 'identical' if rc.read_text() == ref.read_text() else 'DIFFERENT')
    else:
        for n in ids:
            a = (out / f'{n}.bin').read_bytes()
            print(n, hashlib.sha256(a).hexdigest()[:16], len(a))
