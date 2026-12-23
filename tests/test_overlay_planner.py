"""Optional linked planner regressions; no device IO or physical timing claims.

Set FROST_PLANNER_ELF (and FROST_PLANNER_BASELINE_ELF for the packed-loader
comparison); requires Unicorn.
"""
import os
from pathlib import Path
import random
import re
import struct
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
sys.path.insert(0, str(Path(__file__).resolve().parent))
from overlay_layout import Layout, own_rows, ring_parts   # noqa: E402


@unittest.skipUnless(os.environ.get("FROST_PLANNER_ELF") and os.environ.get("FROST_PLANNER_BASELINE_ELF"),
                     "set FROST_PLANNER_ELF and FROST_PLANNER_BASELINE_ELF")
class OverlayPlannerTest(unittest.TestCase):
    def test_planning_and_bounded_copy_match_original_loader(self):
        from emulate_gp5_startup import Target

        old = Target(os.environ["FROST_PLANNER_BASELINE_ELF"])
        new = Target(os.environ["FROST_PLANNER_ELF"])
        for target in (old, new):
            self.assertTrue(target.boot()["reached_audio_poll"])

        def read(target, name):
            s = target.symbols[name]
            return bytes(target.uc.mem_read(s["address"], s["size"]))

        def word(target, name, value):
            target.uc.mem_write(target.symbols[name]["address"], struct.pack("<I", value))

        def call(target, name, *args):
            result = target.call(name, *args)
            self.assertTrue(result["returned"], result)
            return result["r0"]

        table = new.symbols["frost_ovl_modules"]
        layouts = {old: Layout(old), new: Layout(new)}
        rows = layouts[new].rows
        self.assertEqual(layouts[new].cached_rows(), layouts[new].expected_rows())
        self.assertFalse([row for row in rows if row[1] % 8])
        effects = new.symbols["frost_load_cost"]["size"] // 4
        old_rows = layouts[old].rows
        family = {66, 85, 86, 87, 89, 90}   # 2026-12-14: BASS's module also holds BASSAMP, SUBOCT, BASSWAH (bigger on purpose); DEESS's module holds EXCITER
        # 2026-12-16: FORMANT (108) has its own module again and FILTRAMP's (98) shrank: both count as rebuilt below
        shape = lambda rs: {(row[0], row[2] - row[1], row[3] - row[1]) for row in rs}
        family |= {kind for kind, _size, _entry in shape(rows) ^ shape(old_rows)}   # modules added, gone or rebuilt to another size
        if family & set(range(45, 52)):   # 2026-12-17: the clean amps play from ampheads (45), the lead ones from ampleads (49)
            family |= set(range(45, 52))
        index = bytearray(effects)
        for i, (kind, *_rest) in enumerate(own_rows(rows)):   # a ring part (2026-12-20) is not its type's own module
            index[kind] = i + 1
        if layouts[new].compact:   # types that share a module have its index too
            # the amp heads always (since 2026-12-17 the lead ones 50, 51 share JCM800's row 49, the clean ones DELUXE's);
            # BASSAMP..BASSWAH and EXCITER only in builds where they share BASS's and DEESS's module (before 2026-12-17)
            for owner, members in ((49, (50, 51)), (45, range(46, 52)), (66, range(85, 88)), (89, (90,))):
                for kind in members:
                    if not index[kind]:
                        index[kind] = index[owner]
        self.assertEqual(layouts[new].mem(layouts[new].index, effects), bytes(index))

        # Infer ARM instance stride from the linked boot defaults, rather than
        # assuming the host pointer width or maintaining a second struct layout.
        chain = new.symbols["frost_chain"]["address"]
        defaults = (0, 1, 2, 3, 255, 255, 255, 255, 255)
        strides = [stride for stride in range(4, 2048, 4)
                   if tuple(struct.unpack("<I", new.uc.mem_read(chain + stride * i, 4))[0]
                            for i in range(9)) == defaults]
        self.assertEqual(len(strides), 1)
        stride = strides[0]
        names = ["frost_ovl_kernel", "frost_ovl_block", "frost_nam_block_kernel",
                 "frost_amphead_block_kernel", "frost_sl100_block_kernel", "frost_ts_block_kernel",
                 "frost_dd3_block_kernel", "frost_ovl_loaded_bytes", "frost_ovl_overflows",
                 "frost_ovl_loaded_inv"]
        # Keep-in-place planning (2026-12-07) packs exactly like the original loader
        # when nothing is placed yet; clear the placed set before every load so the
        # comparison below checks that packing, the overflow rule and the copy.
        # a baseline that already keeps modules in place (b3184d2 or later) gets its own placed set cleared too
        keeps = "frost_ovl_split" in old.symbols
        for target in (old, new):
            word(target, "frost_ovl_defer", 1)
            word(target, "frost_ovl_overflows", 0xfffffffe)
        rng = random.Random(0x7f42)
        routes = [[255] * 9, list(range(45, 52)) + [255, 255],
                  [16, 33, 34] + [255] * 6, [16, 32, 17, 33] + [255] * 5]
        routes = [route for route in routes if not family & set(route)]   # a rebuilt module packs differently (NAM, 2026-12-17)
        known = old.symbols["frost_load_cost"]["size"] // 4   # the baseline's types
        routes += [[kind] * 9 for kind in range(known) if kind not in family]
        choices = [k for k in range(known) if k not in family] + [255] * 12 + [0xffffffff]
        for _ in range(1000):
            route = rng.choices(choices, k=9)
            routes += [route, rng.sample(route, len(route))]  # same module set, changed order

        # Module code can differ between the builds (absolute addresses into resident code that moved), so the
        # pools are compared module by module: every loaded module whose code is the same in both builds sits at the
        # same place (the kernels compare equal) with the same bytes, old against new.
        old_code = {o[0]: bytes(old.uc.mem_read(o[1], o[2] - o[1])) for o in old_rows}
        changed = [old_code.get(n[0]) != bytes(new.uc.mem_read(n[1], n[2] - n[1])) for n in rows]
        kernels_at = new.symbols["frost_ovl_kernel"]["address"]

        def pool_same(route):
            if not any(changed):
                self.assertEqual(read(old, "frost_ovl_pool"), read(new, "frost_ovl_pool"), route)
                return
            pool = new.symbols["frost_ovl_pool"]
            a, b = read(old, "frost_ovl_pool"), read(new, "frost_ovl_pool")
            for m, (kind, start, end, entry) in enumerate(rows):
                k = struct.unpack("<I", new.uc.mem_read(kernels_at + 4 * kind, 4))[0]
                at = k - (entry - start) - pool["address"]
                if k and not changed[m] and 0 <= at < len(b):
                    code = bytes(new.uc.mem_read(start, end - start))
                    if a[at:at + end - start] == code[:len(a) - at]:   # copied in full on the old side: the same on the new
                        self.assertEqual(b[at:at + end - start], a[at:at + end - start], (route, kind))

        def rebased(target, name):   # pointers into the pools, relative to them (they move when the code before them grows)
            raw = read(target, name)
            if name == "frost_ovl_loaded_inv":   # a bit for each module, by its place in the build's list: -> its types
                bits = layouts[target].loaded()
                return bytes(sorted(row[0] for i, row in enumerate(old_rows if target is old else rows) if bits >> i & 1))
            if not name.endswith(("kernel", "_block")) or len(raw) % 4:
                return raw
            p2 = target.symbols["frost_ovl_pool2"]
            p1 = target.symbols["frost_ovl_pool"]
            words = [v - p2["address"] + 0xF0000000 if p2["address"] <= v < p2["address"] + p2["size"] + 1 else
                     v - p1["address"] + 0xE0000000 if p1["address"] <= v < p1["address"] + p1["size"] + 1 else v
                     for v in struct.unpack("<%dI" % (len(raw) // 4), raw)]
            return struct.pack("<%dI" % len(words), *words)

        def same(name, route):   # arrays sized by the effect count: the baseline's part, the new types unset
            a, b = rebased(old, name), rebased(new, name)
            self.assertEqual(a, b[:len(a)], (route, name))
            self.assertEqual(b[len(a):], bytes(len(b) - len(a)), (route, name))

        for route in routes:
            for target in (old, new):
                base = target.symbols["frost_chain"]["address"]
                for i, kind in enumerate(route):
                    target.uc.mem_write(base + stride * i, struct.pack("<I", kind))
                if target is new or keeps:
                    layouts[target].clear_placed()
                call(target, "frost_ovl_load", base)
            # The optimized start cursor has already skipped unused modules;
            # the old zero-budget scan brings both to the same public state.
            self.assertEqual(call(old, "frost_ovl_copy_step", 0), call(new, "frost_ovl_copy_step", 0))
            for name in names:
                same(name, route)
            for budget in (1, 3, 4, 7, 2048, 2048, 2048, 2048, 2048, 2048):
                self.assertEqual(call(old, "frost_ovl_copy_step", budget), call(new, "frost_ovl_copy_step", budget))
                self.assertEqual(call(old, "frost_ovl_copy_step", 0), call(new, "frost_ovl_copy_step", 0))
            pool_same(route)
            for name in names:
                same(name, route)
        for target in (old, new):
            word(target, "frost_ovl_defer", 0)
        for route in routes[:72:3]:
            for target in (old, new):
                base = target.symbols["frost_chain"]["address"]
                for i, kind in enumerate(route):
                    target.uc.mem_write(base + stride * i, struct.pack("<I", kind))
                if target is new or keeps:
                    layouts[target].clear_placed()
                call(target, "frost_ovl_load", base)
            for name in names:
                same(name, route)
            pool_same(route)
        word(new, "frost_ovl_defer", 1)
        # Copy calls still use the unchanged original descriptor table; loader
        # reads are checked separately below with copying deferred.
        table_reads = []
        hook = new.uc.hook_add(new.unicorn.UC_HOOK_MEM_READ,
                               lambda _u, _a, address, _s, _v, _c: table_reads.append(address),
                               begin=table["address"], end=table["address"] + table["size"] - 1)
        layouts[new].forget_loaded()
        call(new, "frost_ovl_load", chain)
        call(new, "frost_ovl_copy_step", 0)
        new.uc.hook_del(hook)
        self.assertEqual(table_reads, [], "deferred planning must not read flash descriptors")


@unittest.skipUnless(os.environ.get("FROST_PLANNER_ELF"), "set FROST_PLANNER_ELF")
class OverlayKeepTest(unittest.TestCase):
    """Route changes copy only modules that are not already intact in the pool."""

    def test_route_changes_keep_modules_in_place(self):
        from emulate_gp5_startup import Target

        t = Target(os.environ["FROST_PLANNER_ELF"])
        self.assertTrue(t.boot()["reached_audio_poll"])
        sym = t.symbols

        def read(name, size=None, offset=0):
            return bytes(t.uc.mem_read(sym[name]["address"] + offset, size or sym[name]["size"]))

        def call(name, *args):
            result = t.call(name, *args)
            self.assertTrue(result["returned"], result)
            return result["r0"]

        layout = Layout(t)
        rows, count, effects = layout.rows, len(layout.rows), layout.effects
        own = {row[0] for row in rows}   # types with a module row of their own
        pool, pool2, pool_size = sym["frost_ovl_pool"]["address"], sym["frost_ovl_pool2"]["address"], None
        for line in (Path(__file__).resolve().parents[1] / "firmware/dsp/firmware.h").read_text().splitlines():
            if line.startswith("#define FROST_OVL_POOL "):
                pool_size = int(line.split()[2].rstrip("u"))
            if line.startswith("#define FROST_OVL_POOL2 "):
                pool2_size = int(line.split()[2].rstrip("u"))
        total_size = pool_size + pool2_size

        def address_of(offset):   # offsets run on from the first pool into the second
            return pool + offset if offset < pool_size else pool2 + offset - pool_size

        def fits(sizes):
            first = {0}
            for size in sizes:
                first |= {used + size for used in first if used + size <= pool_size}
            return any(sum(sizes) - used <= pool2_size for used in first)

        module_of = {kind: i for i, (kind, *_rest) in enumerate(own_rows(rows))}
        # 2026-12-20: beside an owner a tail delay, and the owner where it has one, play from its ring part (the rows
        # after the own modules); frost_ring_bind pairs exactly two delay-class blocks of which one can be a tail
        ring_of = {kind: len(own_rows(rows)) + i for i, (kind, *_rest) in enumerate(rows[len(own_rows(rows)):])}
        meta = (Path(__file__).resolve().parents[1] / "engine/metadata.h").read_text()
        ids = {n: i for i, n in enumerate(re.findall(r"FROST_([A-Z0-9_]+)", re.sub(r"/\*.*?\*/", "", meta[meta.index("enum { FROST_GAIN"):meta.index("FROST_EFFECTS")], flags=re.S)))}
        delay_kinds = {ids[n] for n in re.findall(r"FROST_(\w+)", re.search(r"case (FROST_DELAY:[^;]*)return FROST_WORKSPACE_DELAY;", meta).group(1))}
        tail_kinds = {ids[n] for n in re.findall(r"type==FROST_(\w+)", re.search(r"frost_ring_tail_ok\(unsigned type\)\s*\{([^}]*)\}", meta).group(1))}
        reverb_kinds = {ids[n] for n in re.findall(r"FROST_(\w+)", re.search(r"case (FROST_REVERB:[^;]*)return FROST_WORKSPACE_REVERB;", meta).group(1))}
        duckverb = ids["DUCKVERB"]
        src = (Path(__file__).resolve().parents[1] / "engine/metadata.h").read_text()
        body = re.sub(r"/\*.*?\*/", "", src[src.index("enum { FROST_GAIN"):src.index("FROST_EFFECTS")], flags=re.S)
        names = re.findall(r"FROST_([A-Z0-9_]+)", body)
        deluxe, last_amp = names.index("DELUXE"), names.index("5150")
        chain = sym["frost_chain"]["address"]
        defaults = (0, 1, 2, 3, 255, 255, 255, 255, 255)
        stride = [s for s in range(4, 2048, 4)
                  if tuple(struct.unpack("<I", t.uc.mem_read(chain + s * i, 4))[0] for i in range(9)) == defaults][0]
        kernels = sym["frost_ovl_kernel"]["address"]
        copied = []
        hook = t.uc.hook_add(t.unicorn.UC_HOOK_MEM_WRITE,
                             lambda _u, _a, address, size, _v, _c: copied.append(size),
                             begin=pool, end=pool + pool_size - 1)
        hook2 = t.uc.hook_add(t.unicorn.UC_HOOK_MEM_WRITE,
                              lambda _u, _a, address, size, _v, _c: copied.append(size),
                              begin=pool2, end=pool2 + pool2_size - 1)
        second = 0

        def module_set(route):   # frost_ovl_type: amp heads share the DELUXE module
            # and, in builds before 2026-12-17 (no rows of their own), the bass and voice families
            kinds = {k if k in own else deluxe + 4 if deluxe + 4 in own and deluxe + 4 <= k <= last_amp else deluxe if deluxe <= k <= last_amp
                     else 66 if 85 <= k <= 87 else 89 if k == 90 else k
                     for k in route if k < effects}
            # option 2 (2026-12-20): one DUCKVERB beside another delay-class block and no reverb plays from the reverb
            # memory (its ring part) unless it is the owner beside one tail delay (engine/metadata.h frost_ring_duck_moves)
            ducks = sum(k == duckverb for k in route)
            delays = [k for k in route if k in delay_kinds and k != duckverb]
            tail = any(k in tail_kinds for k in delays)
            moved = bool(ducks) and not any(k in reverb_kinds for k in route) and len(delays) + ducks >= 2 and not (ducks == 1 and len(delays) == 1 and tail)
            pair = len(delays) + ducks - moved == 2 and tail
            return {ring_of[k] if (moved if k == duckverb else pair) and k in ring_of else module_of[k] for k in kinds if k in module_of}

        def state():
            return layout.mask(layout.placed), layout.mask(layout.copy_mask), struct.unpack("<%dH" % count, layout.mem(layout.at, 2 * count))

        rng = random.Random(0x0b1e)
        choices = list(range(effects)) + [255] * 12
        route = [255] * 9
        sizes = [(end - start + 7) & ~7 for _k, start, end, _e in rows]
        loads = kept = split_maps = 0
        split_steps = "frost_route_commit_step" in sym
        for step in range(1500):
            r = rng.random()
            if r < 0.6:      # one slot changes type (a live route edit)
                route = list(route)
                route[rng.randrange(9)] = rng.choice(choices)
            elif r < 0.75:   # same types, new order
                route = rng.sample(route, 9)
            else:            # preset-like: a new route
                route = rng.choices(choices, k=9)
            before = state()[0]
            overflows = struct.unpack("<I", read("frost_ovl_overflows"))[0]
            for i, kind in enumerate(route):
                t.uc.mem_write(chain + stride * i, struct.pack("<I", kind))
            # every other load as the silent route commit does it (2026-12-21): the plan, then the block map
            # and copy start, each in a later step of its own, then the copy
            split = split_steps and step % 2 == 1
            t.uc.mem_write(sym["frost_ovl_defer"]["address"], struct.pack("<I", 2 if split else 1))
            copied.clear()
            layout.clear_copy_mask()   # copy_mask: an unchanged set returns early
            if split:
                planned = state()
                call("frost_ovl_load", chain)
                self.assertEqual((state(), copied), (planned, []), step)   # nothing planned or copied yet
                self.assertEqual(call("frost_ovl_copy_step", 0), 1, step)
                t.uc.mem_write(sym["frost_ovl_defer"]["address"], struct.pack("<I", 0))
                more = call("frost_ovl_copy_step", rng.choice((4, 7, 512, 2048)))   # the plan
                self.assertEqual(copied, [], step)
                if more:   # the block map and copy start
                    self.assertEqual(call("frost_ovl_copy_step", 0), 1, step)
                    more = call("frost_ovl_copy_step", rng.choice((4, 7, 512, 2048)))
                    self.assertEqual(copied, [], step)
                    split_maps += 1
                self.assertEqual(struct.unpack("<I", read("frost_ovl_defer"))[0], 0, step)
                while more and call("frost_ovl_copy_step", rng.choice((4, 7, 512, 2048))):
                    pass
            else:
                call("frost_ovl_load", chain)
                while call("frost_ovl_copy_step", rng.choice((4, 7, 512, 2048))):
                    pass
            call("frost_ovl_copy_step", 0)
            placed, mask, at = state()
            got = [m for m in range(count) if placed >> m & 1]
            # placed modules are intact, inside the pool and do not overlap
            spans = sorted((at[m], at[m] + sizes[m], m) for m in got if sizes[m])
            for (b0, e0, m0), (b1, e1, m1) in zip(spans, spans[1:]):
                self.assertLessEqual(e0, b1, (step, m0, m1))
            for b, e, m in spans:
                self.assertLessEqual(e, pool_size if b < pool_size else total_size)   # never across the two
                second += b >= pool_size
                _k, start, end, _e = rows[m]
                self.assertEqual(bytes(t.uc.mem_read(address_of(b), end - start)),
                                 bytes(t.uc.mem_read(start, end - start)), (step, m))
            # every module kernel the chain needs points at its intact copy (a type's other part may stay placed, unused)
            want = module_set(route)
            for m in got:
                kind, start, end, entry = rows[m]
                k = struct.unpack("<I", t.uc.mem_read(kernels + 4 * kind, 4))[0]
                want_kernel = address_of(at[m]) + (entry - start)
                if k and m in want:
                    self.assertEqual(k, want_kernel, (step, m))
                if kind == 66 and 85 not in own:   # the bass family (builds before 2026-12-17): each type its own entry in the same copy
                    thumb = entry - sym["frost_bass_sample"]["address"]
                    for other, fn in ((85, "frost_bassamp_sample"), (86, "frost_suboct_sample"), (87, "frost_basswah_sample")):
                        k = struct.unpack("<I", t.uc.mem_read(kernels + 4 * other, 4))[0]
                        if k:
                            self.assertEqual(k, address_of(at[m]) + (sym[fn]["address"] + thumb - start), (step, other))
                if kind == 89 and 90 not in own:   # the voice family (builds before 2026-12-17): each type its own entry in the same copy
                    thumb = entry - sym["frost_deess_sample"]["address"]
                    for other, fn in ((90, "frost_exciter_sample"),):
                        k = struct.unpack("<I", t.uc.mem_read(kernels + 4 * other, 4))[0]
                        if k:
                            self.assertEqual(k, address_of(at[m]) + (sym[fn]["address"] + thumb - start), (step, other))
            # the amp heads (2026-12-17, two modules): each type plays from its module's entry, and the one amp block
            # pointer is the clean block when ampheads is wanted, else the lead block (each hands the other kind over)
            if deluxe + 4 in own and set(route) & set(range(deluxe, last_amp + 1)):
                kern = lambda kind: struct.unpack("<I", t.uc.mem_read(kernels + 4 * kind, 4))[0]
                for owner, members in ((deluxe, range(deluxe + 1, deluxe + 4)), (deluxe + 4, range(deluxe + 5, last_amp + 1))):
                    for kind in members:
                        self.assertEqual(kern(kind), kern(owner), (step, kind))
                block = struct.unpack("<I", read("frost_amphead_block_kernel"))[0]
                clean = any(deluxe <= k < deluxe + 4 for k in route)
                owner, fn = (deluxe, "frost_amphead") if clean else (deluxe + 4, "frost_amplead")
                if kern(owner):
                    self.assertEqual(block - kern(owner), sym[fn + "_block"]["address"] - sym[fn + "_sample"]["address"], (step, route))
            if fits([sizes[m] for m in want]):   # admissible: everything loads
                self.assertEqual(struct.unpack("<I", read("frost_ovl_overflows"))[0], overflows, step)
                self.assertTrue(all(placed >> m & 1 for m in want), step)
            # exactly the copied modules' bytes were written
            self.assertEqual(sum(copied), sum(rows[m][2] - rows[m][1] for m in range(count) if mask >> m & 1), step)
            if mask & before & placed:   # re-copying an intact module only in the packed fallback
                self.assertEqual(mask, placed, step)
                pos = [0, pool_size]   # each pool packed from its start, in module order
                for m in range(count):
                    if placed >> m & 1:
                        self.assertEqual(at[m], pos[at[m] >= pool_size], step)
                        pos[at[m] >= pool_size] += sizes[m]
            else:
                kept += 1
            loads += 1
        t.uc.hook_del(hook)
        t.uc.hook_del(hook2)
        self.assertEqual(loads, 1500)
        self.assertGreater(second, 50)   # the second pool was used
        self.assertGreater(kept, 1000)   # most route changes copy only new modules
        if split_steps:
            self.assertGreater(split_maps, 500)   # the split commit planned most of its loads


if __name__ == "__main__":
    unittest.main()
