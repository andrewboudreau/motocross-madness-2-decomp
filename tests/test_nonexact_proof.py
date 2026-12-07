"""tools/nonexact_proof.py: census rows, case mapping, mutation sites, the trace, verdicts and reports.

Everything but the last class runs without private inputs (the site and trace tests need capstone
and unicorn). The integration test compiles the ShadowFillTriangle case's source with VC6 and runs
the proof end to end, the planted mutation included.
"""
from __future__ import annotations

import contextlib
import importlib.util
import io
import json
import os
import tempfile
import unittest
from pathlib import Path
from types import SimpleNamespace
from unittest import mock

from tools import emu_diff
from tools import nonexact_proof as proof

HAVE_CAPSTONE = importlib.util.find_spec('capstone') is not None
HAVE_UNICORN = importlib.util.find_spec('unicorn') is not None

FAKE_CASE = '''\
RETAIL_VA = 0x00401000
SYMBOL = '?Fake@@YAHH@Z'
SOURCE = 'src/reconstructed/Fake.cpp'
PREFER_OBJECT = {'?Helper@@YAHH@Z'}
FPCWS = (0x027f,)   # integer only
PROBES = {0x00401010: 'loop'}
MAX_INSNS = 60_000_000


def cases(rng, n):
    for _ in range(n):
        yield rng.randrange(100)


def setup(ctx, case):
    return dict(args=[case])
'''


def row(va, symbol='?F@@YAXXZ', score=0.5, size=100, obj='F.obj', via=()):
    return {'symbol': symbol, 'object': obj, 'retail_va': '0x%08x' % va, 'retail_bytes': size,
            'score': score, 'via': list(via)}


def info(name, va, symbol='?F@@YAXXZ', source='src/reconstructed/F.cpp', prefer=(), fpcws=None, note=''):
    return proof.CaseInfo(name, f'{name}.py', va, symbol, source, tuple(prefer), fpcws, note, {})


def good_result(**over):
    result = {'case': 'c', 'how': 'entry', 'entry_hits': 800,
              'fpcws': {'0x27f': {'runs': 800, 'mismatches': 0, 'within_ulps': 0, 'worst_ulps': 0},
                        '0x7f': {'runs': 800, 'mismatches': 0, 'within_ulps': 0, 'worst_ulps': 0}},
              'probes': {'declared': 2, 'reached': 2, 'unreached': []}, 'retail_faults': 0,
              'x87': {'retail': 3, 'candidate': 3},
              'trace': {'runs': 32, 'executed': 40, 'insns': 50},
              'mutation': {'sites': 5, 'attempts': [{'caught': True, 'op': 'branch2', 'runs': 2, 'site': '+0x10'}],
                           'caught': True}}
    result.update(over)
    return result


class CensusAndNamesTests(unittest.TestCase):
    def test_nonexact_rows_keep_scores_below_one_at_or_above_min_size_by_va(self):
        rows = [row(0x402000, score=0.9), row(0x401000, score=0.99), row(0x403000, score=1.0),
                row(0x404000, score=0.5, size=31), row(0x405000, score=0.5, size=32)]
        got = [r['retail_va'] for r in proof.nonexact_rows(rows, 32)]
        self.assertEqual(got, ['0x00401000', '0x00402000', '0x00405000'])

    def test_scored_symbol_follows_a_forwarder(self):
        self.assertEqual(proof.scored_symbol(row(1, symbol='?A@@YAXXZ')), '?A@@YAXXZ')
        self.assertEqual(proof.scored_symbol(row(1, symbol='?A@@YAXXZ', via=['?B@@YAXXZ'])), '?B@@YAXXZ')

    def test_va_key_and_short_name(self):
        self.assertEqual(proof.va_key('0x461e60'), '0x00461e60')
        self.assertEqual(proof.va_key(0x461e60), '0x00461e60')
        self.assertEqual(proof.va_key('00461E60'), '0x00461e60')
        self.assertEqual(proof.short_name('?Tick@FollowCamera@@UAEHM@Z'), 'FollowCamera::Tick')
        self.assertEqual(proof.short_name('??0FollowCamera@@QAE@H@Z'), 'FollowCamera::ctor')
        self.assertEqual(proof.short_name('_memcpy'), 'memcpy')

    def test_map_aliases_groups_names_at_one_address(self):
        text = ('  Address         Publics by Value              Rva+Base     Lib:Object\n\n'
                ' 0001:00000000       ?A@@YAHPBUVec3@@@Z         00401000 f   Q.obj\n'
                ' 0001:00000000       ?A@@YAHPBUCollisionVec3@@@Z 00401000 f   Q.obj\n'
                ' 0001:00000010       ?B@@YAXXZ                  00401010 f   R.obj\n')
        addr, at = proof.map_aliases(text)
        self.assertEqual(addr['?A@@YAHPBUCollisionVec3@@@Z'], 0x401000)
        self.assertEqual(sorted(n for n, _ in at[0x401000]),
                         ['?A@@YAHPBUCollisionVec3@@@Z', '?A@@YAHPBUVec3@@@Z'])


class CaseIndexTests(unittest.TestCase):
    def test_case_index_reads_declarations_and_reports_broken_modules(self):
        with tempfile.TemporaryDirectory() as tmp:
            (Path(tmp) / 'fake_case.py').write_text(FAKE_CASE, encoding='utf-8')
            (Path(tmp) / 'broken_case.py').write_text('RETAIL_VA = 1\nraise ValueError("bad")\n', encoding='utf-8')
            cases = proof.case_index(Path(tmp))
        fake = cases['fake_case']
        self.assertEqual((fake.retail_va, fake.symbol, fake.object_name), (0x401000, '?Fake@@YAHH@Z', 'Fake.obj'))
        self.assertEqual(fake.prefer_object, ('?Helper@@YAHH@Z',))
        self.assertEqual((fake.fpcws, fake.fpcw_note), ((0x027f,), 'integer only'))
        self.assertEqual(fake.probes, {0x00401010: 'loop'})
        self.assertEqual(fake.max_insns, 60_000_000)
        self.assertIn('bad', cases['broken_case'].error)

    def test_every_repository_case_module_loads(self):
        cases = proof.case_index()
        self.assertGreater(len(cases), 100)
        self.assertEqual({n: i.error for n, i in cases.items() if i.error}, {})


class MappingTests(unittest.TestCase):
    def setUp(self):
        self.cases = {
            'entry_case': info('entry_case', 0x401000, '?A@@YAXXZ'),
            'second_case': info('second_case', 0x401000, '?A@@YAXXZ'),
            'caller_case': info('caller_case', 0x400000, '?Caller@@YAXXZ', prefer=['?HelperView@@YAXXZ']),
            'other_case': info('other_case', 0x409000, '?Z@@YAXXZ'),
            'broken': proof.CaseInfo('broken', 'broken.py', 0x403000, '', '', error='boom'),
        }
        self.rows = [row(0x401000, '?A@@YAXXZ'), row(0x402000, '?Helper@@YAXXZ'),
                     row(0x403000, '?C@@YAXXZ'), row(0x404000, '?D@@YAXXZ')]

    def test_entry_callee_override_and_exclude(self):
        config = {'rows': {'0x404000': {'cases': [{'case': 'other_case', 'symbol': '?D@@YAXXZ',
                                                   'note': 'covers D through its stub'}]},
                           '0x00401000': {'exclude': ['second_case']}}}
        aliases = {'?Helper@@YAXXZ': ['?Helper@@YAXXZ', '?HelperView@@YAXXZ']}
        got = proof.map_rows(self.rows, self.cases, config, aliases)
        self.assertEqual(got['0x00401000'], [proof.Coverage('entry_case', 'entry', '?A@@YAXXZ')])
        self.assertEqual(got['0x00402000'], [proof.Coverage('caller_case', 'callee', '?HelperView@@YAXXZ')])
        self.assertEqual(got['0x00403000'], [])                    # a broken module covers nothing
        self.assertEqual(got['0x00404000'], [proof.Coverage('other_case', 'override', '?D@@YAXXZ',
                                                            'covers D through its stub')])

    def test_without_aliases_the_callee_name_must_match_exactly(self):
        got = proof.map_rows(self.rows, self.cases)
        self.assertEqual(got['0x00402000'], [])
        self.assertEqual([c.case for c in got['0x00401000']], ['entry_case', 'second_case'])

    def test_long_running_cases_start_first(self):
        slow = info('slow', 0x402000, '?B@@YAXXZ', source='src/x/B.cpp')
        slow.max_insns = 60_000_000
        quick = info('quick', 0x403000, '?C@@YAXXZ', source='src/x/C.cpp')
        quick.max_insns = 5_000_000                                 # lowered: no reason to go first
        cases = {'big': info('big', 0x401000, '?A@@YAXXZ', source='src/x/A.cpp'), 'slow': slow, 'quick': quick}
        rows = [row(0x401000, '?A@@YAXXZ', obj='A.obj', size=5000), row(0x402000, '?B@@YAXXZ', obj='B.obj', size=100),
                row(0x403000, '?C@@YAXXZ', obj='C.obj', size=200)]
        coverage = {'0x00401000': [proof.Coverage('big', 'entry', '?A@@YAXXZ')],
                    '0x00402000': [proof.Coverage('slow', 'entry', '?B@@YAXXZ')],
                    '0x00403000': [proof.Coverage('quick', 'entry', '?C@@YAXXZ')]}
        with tempfile.TemporaryDirectory() as tmp:
            (Path(tmp) / 'src' / 'x').mkdir(parents=True)
            for name in ('A', 'B', 'C'):
                (Path(tmp) / 'src' / 'x' / f'{name}.obj').write_bytes(b'')
            jobs, errors = proof.build_jobs(rows, coverage, cases, Path(tmp), Path('retail.exe'), {'seed': 1},
                                            {}, {}, {})
        self.assertEqual(([j['case'] for j in jobs], errors), (['slow', 'big', 'quick'], {}))

    def test_build_jobs_group_rows_by_case_and_check_objects(self):
        cases = {'a': info('a', 0x401000, '?A@@YAXXZ', source='src/x/A.cpp'),
                 'b': info('b', 0x400000, '?B@@YAXXZ', source='src/x/B.cpp', prefer=['?H@@YAXXZ']),
                 'c': info('c', 0x403000, '?C@@YAXXZ', source='src/x/C.cpp')}
        rows = [row(0x401000, '?A@@YAXXZ', obj='A.obj', size=50), row(0x402000, '?H@@YAXXZ', obj='B.obj'),
                row(0x403000, '?C@@YAXXZ', obj='Other.obj'), row(0x404000, '?E@@YAXXZ', obj='E.obj')]
        coverage = {'0x00401000': [proof.Coverage('a', 'entry', '?A@@YAXXZ'),
                                   proof.Coverage('b', 'override', '?A@@YAXXZ')],
                    '0x00402000': [proof.Coverage('b', 'callee', '?H@@YAXXZ')],
                    '0x00403000': [proof.Coverage('c', 'entry', '?C@@YAXXZ')],
                    '0x00404000': []}
        with tempfile.TemporaryDirectory() as tmp:
            objects = Path(tmp)
            for name in ('A', 'B', 'C'):
                (objects / 'src' / 'x').mkdir(parents=True, exist_ok=True)
                if name != 'A':
                    (objects / 'src' / 'x' / f'{name}.obj').write_bytes(b'')
            jobs, errors = proof.build_jobs(rows, coverage, cases, objects, Path('retail.exe'),
                                            {'seed': 1, 'n': 10, 'min_cases': 10, 'mutants': 1, 'trace_cases': 4},
                                            {'cases': {'b': {'attributes': {'FLAG': True}}}}, {}, {})
        self.assertEqual([j['case'] for j in jobs], ['b'])
        self.assertEqual(jobs[0]['attributes'], {'FLAG': True})
        self.assertEqual([(r['key'], r['how']) for r in jobs[0]['rows']], [('0x00402000', 'callee')])
        self.assertIn('no candidate object', errors['0x00401000']['a'])
        self.assertIn('the census row links A.obj', errors['0x00401000']['b'])
        self.assertIn('Other.obj', errors['0x00403000']['c'])


SYNTHETIC = bytes.fromhex(
    '55'                    # 0x00 push ebp
    '8bec'                  # 0x01 mov ebp, esp
    '83ec08'                # 0x03 sub esp, 8             (esp: no site)
    '8b4508'                # 0x06 mov eax, [ebp+8]
    '83f805'                # 0x09 cmp eax, 5             cmp
    '7c08'                  # 0x0c jl 0x16                branch
    '03450c'                # 0x0e add eax, [ebp+0xc]     int
    'd84d10'                # 0x11 fmul dword [ebp+0x10]  x87
    'dee9'                  # 0x14 fsubp st(1)            x87
    'c7460401000000'        # 0x16 mov [esi+4], 1         store
    'c745f801000000'        # 0x1d mov [ebp-8], 1         (a local of the ebp frame: no site)
    'c7460800000000'        # 0x24 mov [esi+8], offset    (relocated immediate: only the field moves)
    '0f8400000000'          # 0x2b je 0x31                branch
    '01e0'                  # 0x31 add eax, esp           (esp: no site)
    '83c408'                # 0x33 add esp, 8             (esp: no site)
    '8be5'                  # 0x36 mov esp, ebp
    '5d'                    # 0x38 pop ebp
    'c3')                   # 0x39 ret
BASE = 0x20000000


@unittest.skipUnless(HAVE_CAPSTONE, 'requires capstone')
class SiteTests(unittest.TestCase):
    def body(self):
        reloc = bytearray(len(SYNTHETIC))
        reloc[0x27:0x2b] = b'\1\1\1\1'
        return proof.body_from_code('?S@@YAXXZ', SYNTHETIC, BASE, reloc)

    def test_operators_find_the_expected_sites(self):
        body = self.body()
        self.assertTrue(body.frame)
        sites = {s.address - BASE: s for s in proof.mutation_sites(body)}
        self.assertEqual({k: s.op for k, s in sites.items()},
                         {0x09: 'cmp', 0x0c: 'branch', 0x0e: 'int', 0x11: 'x87', 0x14: 'x87', 0x16: 'store',
                          0x24: 'disp', 0x2b: 'branch'})
        self.assertEqual(sites[0x24].after, 'mov dword ptr [esi + 0xc], 0')
        self.assertEqual(sites[0x09].after, 'cmp eax, 4')
        self.assertEqual(sites[0x0c].after.split()[0], 'jge')
        self.assertEqual(sites[0x0c].cc, 0xc)
        self.assertEqual(sites[0x0e].after, 'sub eax, dword ptr [ebp + 0xc]')
        self.assertEqual(sites[0x11].after, 'fadd dword ptr [ebp + 0x10]')
        self.assertEqual(sites[0x14].after.split()[0], 'fsubrp')
        self.assertEqual(sites[0x16].after, 'mov dword ptr [esi + 4], 0')
        self.assertEqual(sites[0x2b].after.split()[0], 'jne')
        self.assertEqual(sites[0x2b].patch, ((BASE + 0x2c, 0x85),))

    def test_placed_code_x87_counts_the_placed_code_sections_only(self):
        x87 = bytes.fromhex('d9c0' 'dec9')                        # fld st(0); fmulp st(1)
        sections = {1: SimpleNamespace(characteristics=0x60000020, raw_size=4),     # code
                    2: SimpleNamespace(characteristics=0xc0000040, raw_size=4),     # data
                    3: SimpleNamespace(characteristics=0x60000020, raw_size=4)}     # code, not placed
        placement = SimpleNamespace(base=BASE, blob=bytearray(x87 + x87), section_at={1: BASE, 2: BASE + 4})
        self.assertEqual(proof.placed_code_x87(placement, SimpleNamespace(section=sections.get)), 2)

    def test_locals_size_reads_the_prologue(self):
        cases = {'83ec24': 0x24,                                   # sub esp, 0x24
                 '81ec3c090000': 0x93c,                            # sub esp, 0x93c
                 '558bec83ec10': 0x10,                             # push ebp; mov ebp, esp; sub esp, 0x10
                 '51': 4,                                          # push ecx
                 'b800200000e800000000': 0x2000,                   # mov eax, 0x2000; call __chkstk
                 '8b442404c3': 0,                                  # mov eax, [esp + 4]; ret
                 '568bf1': 0,                                      # push esi; mov esi, ecx
                 'b801000000c3': 0}                                # mov eax, 1; ret
        for code, size in cases.items():
            with self.subTest(code=code):
                self.assertEqual(proof.locals_size(proof.decode(bytes.fromhex(code), BASE)), size)

    def test_displacement_moves_a_field_but_not_a_stack_slot(self):
        code = bytes.fromhex('8b4608'           # 0x00 mov eax, [esi + 8]
                             '8b442404'         # 0x03 mov eax, [esp + 4]      (stack: no site)
                             '8b8608010000'     # 0x07 mov eax, [esi + 0x108]  (disp32: no site)
                             '8d4e10'           # 0x0d lea ecx, [esi + 0x10]
                             'ff7604'           # 0x10 push dword ptr [esi + 4]
                             'c3')
        sites = proof.mutation_sites(proof.body_from_code('?M@@YAXXZ', code, BASE))
        self.assertEqual([(s.address - BASE, s.op, s.after) for s in sites],
                         [(0x00, 'disp', 'mov eax, dword ptr [esi + 0xc]'),
                          (0x0d, 'disp', 'lea ecx, [esi + 0x14]'),
                          (0x10, 'disp', 'push dword ptr [esi]')])

    def test_without_a_frame_ebp_is_an_ordinary_register(self):
        code = bytes.fromhex('c745f801000000' '83c501' 'c3')     # mov [ebp-8], 1; add ebp, 1; ret
        sites = proof.mutation_sites(proof.body_from_code('?T@@YAXXZ', code, BASE))
        self.assertEqual([s.op for s in sites], ['store', 'int'])

    def test_condition_codes(self):
        cf, pf, zf, sf, of = 1, 4, 0x40, 0x80, 0x800
        cases = {0x0: (of, 0), 0x2: (cf, 0), 0x4: (zf, 0), 0x6: (cf, 0), 0x8: (sf, 0), 0xa: (pf, 0),
                 0xc: (sf, of | sf), 0xe: (zf, 0)}
        for cc, (jumps, stays) in cases.items():
            with self.subTest(cc=cc):
                self.assertTrue(proof.condition(cc, jumps))
                self.assertFalse(proof.condition(cc, stays))
                self.assertFalse(proof.condition(cc | 1, jumps))
                self.assertTrue(proof.condition(cc | 1, stays))
        self.assertFalse(proof.condition(0x7, cf))                  # ja: not below or equal
        self.assertTrue(proof.condition(0x7, 0))
        self.assertTrue(proof.condition(0xf, of | sf))              # jg: sf == of and not zero

    def test_plan_takes_one_middle_site_per_class_then_round_robin(self):
        def site(offset, op):
            return proof.Site(BASE + offset, op, ((BASE + offset, 0),), 'x')
        sites = [site(0x10, 'branch'), site(0x20, 'branch'), site(0x30, 'branch'), site(0x40, 'x87'),
                 site(0x50, 'int'), site(0x60, 'branch'), site(0x70, 'store'), site(0x80, 'cmp')]
        executed = {BASE + o for o in (0x10, 0x20, 0x30, 0x40, 0x60, 0x70)}         # 0x50, 0x80 never ran
        branches = {BASE + 0x10: [3, 2], BASE + 0x20: [1, 1], BASE + 0x30: [5, 5], BASE + 0x60: [0, 9]}
        plan = proof.plan_mutants(sites, executed, branches, 5)
        self.assertEqual([(c, s.address - BASE) for c, s in plan],
                         [('branch2', 0x20), ('x87', 0x40), ('branch1', 0x60), ('store', 0x70), ('branch2', 0x10)])
        self.assertEqual(len(proof.plan_mutants(sites, executed, branches, 2)), 2)
        self.assertEqual(proof.plan_mutants(sites, set(), branches, 3), [])


@unittest.skipUnless(HAVE_CAPSTONE and HAVE_UNICORN, 'requires capstone and unicorn')
class TraceTests(unittest.TestCase):
    def test_trace_records_executed_blocks_and_branch_directions(self):
        from unicorn import Uc, UC_ARCH_X86, UC_MODE_32
        code = bytes.fromhex(
            'b905000000'    # 0x00 mov ecx, 5
            '31c0'          # 0x05 xor eax, eax
            '01c8'          # 0x07 add eax, ecx        (loop)
            '49'            # 0x09 dec ecx
            '75fb'          # 0x0a jne 0x07            taken 4 times, falls through once
            '83f80f'        # 0x0c cmp eax, 15
            '7401'          # 0x0f je 0x12             taken
            '90'            # 0x11 nop                 never runs
            'f4')           # 0x12 hlt
        body = proof.body_from_code('?L@@YAXXZ', code, BASE)
        sites = proof.mutation_sites(body)
        trace = proof.Trace(body, sites)
        uc = Uc(UC_ARCH_X86, UC_MODE_32)
        uc.mem_map(BASE, 0x1000)
        uc.mem_write(BASE, code)
        trace.install(uc)
        uc.emu_start(BASE, BASE + 0x12)
        executed = trace.executed(body.insns)
        self.assertEqual(sorted(a - BASE for a in executed), [0x00, 0x05, 0x07, 0x09, 0x0a, 0x0c, 0x0f])
        self.assertEqual(trace.branches[BASE + 0x0a], [4, 1])
        self.assertEqual(trace.branches[BASE + 0x0f], [1, 0])
        plan = proof.plan_mutants(sites, executed, trace.branches, 4)
        self.assertEqual([(c, s.address - BASE) for c, s in plan],
                         [('branch2', 0x0a), ('int', 0x07), ('cmp', 0x0c), ('branch1', 0x0f)])


class FakeModule:
    RETAIL_VA = 0x00401000
    FLOAT_ULPS = 0

    @staticmethod
    def setup(ctx, case):
        return None


class FakePlacement:
    def __init__(self):
        self.base = BASE
        self.blob = bytearray(16)
        self.entry = BASE


READ_FAULT = 'Invalid memory read (UC_ERR_READ_UNMAPPED)'


def fault_outcome(eax, esp, calls=(('Alloc', 0, (8,)),), writes=((0x500000, '01'),), message=READ_FAULT):
    return ('fault', message, ('eax', eax), ('esp', esp), ('saved', (True, True, True, True)), ('x87top', 0),
            ('calls', calls), ('writes', writes))


def limit_outcome(eax, calls):
    return ('limit', ('eax', eax), ('esp', 0xffffff00), ('calls', calls), ('writes', ((0x500000, '%02x' % eax),)))


QUERY = ('Query', 0, (1,))


class FakeEmulator:
    """Retail returns 2 * case. The candidate agrees except on case 7; on case 5 both fault, the
    candidate 4 bytes deeper (ESP and EAX, an address in its frame); on case 9 both stop at the
    instruction limit, the candidate one call further. Patching the entry byte to 1 adds 1 from
    case 3 on, patching it to 2 changes nothing."""

    def __init__(self, pe, placement, max_insns=1000):
        self.placement = placement
        self.max_insns = max_insns

    def run(self, entry, setup, case, fpcw, seed, probes=(), replay=None):
        hits = {va: int(case % 2 == 0) for va in probes}
        retail = entry == FakeModule.RETAIL_VA
        if case == 5:
            return emu_diff.RunResult(fault_outcome(0x7fffefd0, 0xffffffd0) if retail
                                      else fault_outcome(0x7fffefcc, 0xffffffcc), hits)
        if case == 9:
            return emu_diff.RunResult(limit_outcome(1, (QUERY,) * 2) if retail
                                      else limit_outcome(2, (QUERY,) * 3), hits)
        value = 2 * case
        if not retail:
            mark = self.placement.blob[0]
            if case == 7:
                value = -1
            elif mark == 1 and case >= 3:
                value += 1
        return emu_diff.RunResult(('ret', ('eax', value)), hits)


class RunnerTests(unittest.TestCase):
    def runner(self, frames=(0x20, 0x24)):
        r = proof.CaseRunner.__new__(proof.CaseRunner)
        r.module = FakeModule
        r.pe = None
        r.placement = FakePlacement()
        r.emu = FakeEmulator(None, r.placement)
        r.replay = None
        r.seed = 1
        r.fpcws = (0x027f, 0x007f)
        r.cases = list(range(10))
        r.frames = frames
        r.retail_digest, r.status = {}, {}
        return r

    def test_prove_counts_runs_mismatches_and_probe_hits(self):
        r = self.runner()
        got = r.prove([0x401010])
        self.assertEqual(got['fpcws'][0x027f], {'runs': 10, 'mismatches': 1, 'within_ulps': 0, 'worst_ulps': 0,
                                                'fault_frame': 1, 'limit_prefix': 1})
        self.assertEqual(got['hits'], {0x401010: 10})            # five even cases at each control word
        self.assertEqual(got['examples'][0]['case'], 7)
        self.assertEqual(got['fault_frame_examples'][0]['case'], 5)
        self.assertEqual(got['limit_prefix_examples'][0]['case'], 9)
        self.assertEqual(r.status[(0x007f, 7)], 'mismatch')
        self.assertEqual(r.status[(0x007f, 5)], 'fault-frame')
        self.assertEqual(r.status[(0x007f, 9)], 'limit-prefix')

    def test_without_a_frame_delta_the_fault_is_a_mismatch(self):
        got = self.runner(frames=(0x24, 0x24)).prove([])
        self.assertEqual((got['fpcws'][0x007f]['mismatches'], got['fpcws'][0x007f]['fault_frame']), (2, 0))
        got = self.runner(frames=(0x20, 0x28)).prove([])            # a delta of 8 does not explain 4
        self.assertEqual((got['fpcws'][0x007f]['mismatches'], got['fpcws'][0x007f]['fault_frame']), (2, 0))

    def test_mutant_stops_at_the_first_difference_and_skips_differing_inputs(self):
        r = self.runner()
        r.prove([])
        with mock.patch.object(emu_diff, 'Emulator', FakeEmulator):
            caught = r.mutant(proof.Site(BASE, 'int', ((BASE, 1),), 'x'))
            missed = r.mutant(proof.Site(BASE, 'int', ((BASE, 2),), 'x'))
        self.assertEqual((caught['caught'], caught['fpcw'], caught['case'], caught['runs']), (True, '0x27f', 3, 4))
        self.assertEqual(r.placement.blob[0], 0)                  # the proof's image is untouched
        self.assertEqual((missed['caught'], missed['runs']), (False, 14))   # cases 5, 7 and 9 are skipped


class LimitPrefixTests(unittest.TestCase):
    """Both runs stop at the instruction limit with the same calls up to the cut-off."""

    def test_a_longer_log_with_the_same_start_agrees(self):
        retail, candidate = limit_outcome(1, (QUERY,) * 2), limit_outcome(2, (QUERY,) * 3)
        self.assertTrue(proof.limit_prefix_agrees(retail, candidate))
        self.assertTrue(proof.limit_prefix_agrees(candidate, retail))           # either body may be ahead
        self.assertEqual(proof.classify(retail, candidate, (0, 0.0)), ('limit-prefix', 0))

    def test_anything_else_is_a_mismatch(self):
        other = ('Query', 0, (2,))
        retail = limit_outcome(1, (QUERY,) * 2)
        cases = {'calls diverge': limit_outcome(2, (QUERY, other, QUERY)),
                 'no calls to compare': limit_outcome(2, ()),
                 'candidate returns': ('ret', ('eax', 2), ('esp', 0xffffff00), ('calls', (QUERY,) * 3),
                                       ('writes', ()))}
        for name, candidate in cases.items():
            with self.subTest(name):
                self.assertFalse(proof.limit_prefix_agrees(retail, candidate))
                self.assertEqual(proof.classify(retail, candidate, (0, 0.0))[0], 'mismatch')
        self.assertFalse(proof.limit_prefix_agrees(limit_outcome(1, ()), limit_outcome(2, ())))


class FaultFrameTests(unittest.TestCase):
    """Both runs fault; registers differ only by the frame delta (docs/NONEXACT_PROOF.md)."""
    retail = fault_outcome(0x7fffefd0, 0xffffffd0)

    def agrees(self, candidate, delta=4):
        return proof.fault_frame_agrees(self.retail, candidate, delta)

    def test_esp_and_eax_shifted_by_the_frame_delta_agree(self):
        self.assertTrue(self.agrees(fault_outcome(0x7fffefcc, 0xffffffcc)))
        self.assertTrue(self.agrees(fault_outcome(0x7fffefd0, 0xffffffcc)))          # EAX equal
        self.assertTrue(proof.fault_frame_agrees(fault_outcome(0x7fffefd0, 0xffffffd0),
                                                 fault_outcome(0x7fffefe0, 0xffffffe0), -0x10))
        self.assertEqual(proof.classify(self.retail, fault_outcome(0x7fffefcc, 0xffffffcc), (0, 0.0), 4),
                         ('fault-frame', 0))

    def test_anything_else_is_a_mismatch(self):
        cases = {
            'no frame delta': (fault_outcome(0x7fffefcc, 0xffffffcc), 0),
            'other delta': (fault_outcome(0x7fffefcc, 0xffffffcc), 8),
            'ESP equal': (fault_outcome(0x7fffefcc, 0xffffffd0), 4),
            'EAX off by another amount': (fault_outcome(0x7fffefc8, 0xffffffcc), 4),
            'other fault': (fault_outcome(0x7fffefcc, 0xffffffcc, message='Invalid memory write'), 4),
            'other call': (fault_outcome(0x7fffefcc, 0xffffffcc, calls=(('Alloc', 0, (9,)),)), 4),
            'other write': (fault_outcome(0x7fffefcc, 0xffffffcc, writes=((0x500000, '02'),)), 4),
            'candidate returns': (('ret', ('eax', 0x7fffefcc), ('esp', 0xffffffcc)), 4),
        }
        for name, (candidate, delta) in cases.items():
            with self.subTest(name):
                self.assertFalse(self.agrees(candidate, delta))
                self.assertEqual(proof.classify(self.retail, candidate, (0, 0.0), delta)[0], 'mismatch')
        saved = list(fault_outcome(0x7fffefcc, 0xffffffcc))
        saved[4] = ('saved', (True, False, True, True))
        self.assertFalse(self.agrees(tuple(saved)))
        ret = ('ret', ('eax', 1), ('esp', 0))
        self.assertFalse(proof.fault_frame_agrees(ret, ('ret', ('eax', 1), ('esp', 0xfffffffc)), 4))


class VerdictTests(unittest.TestCase):
    def verdict(self, **over):
        return proof.coverage_verdict(good_result(**over), 800)

    def test_a_complete_result_is_a_proof(self):
        verdict, reasons, failed, notes = self.verdict()
        self.assertEqual((verdict, reasons, failed, notes), ('proof', [], [], []))

    def test_each_check_fails_on_its_own(self):
        runs = {'0x27f': {'runs': 799, 'mismatches': 0}, '0x7f': {'runs': 800, 'mismatches': 2}}
        cases = {
            'mismatch': dict(fpcws=runs),
            'probes': dict(probes={'declared': 2, 'reached': 1, 'unreached': ['0x401010 loop']}),
            'body': dict(how='callee', entry_hits=0),
            'mutation': dict(mutation={'sites': 3, 'attempts': [{'caught': False, 'site': '+0x4', 'runs': 9}],
                                       'caught': False}),
            'error': dict(error='no candidate object'),
        }
        for check, over in cases.items():
            with self.subTest(check=check):
                verdict, reasons, failed, _ = self.verdict(**over)
                self.assertEqual(verdict, 'fails')
                self.assertIn(check, failed)
        _, reasons, failed, _ = self.verdict(fpcws=runs)
        self.assertEqual(failed, ['mismatch', 'runs'])           # control words in numeric order
        _, _, failed, _ = self.verdict(mutation={'sites': 0, 'attempts': [], 'caught': None})
        self.assertEqual(failed, ['mutation'])
        _, _, failed, _ = self.verdict(mutation={'sites': 4, 'attempts': [], 'caught': None, 'skipped': True})
        self.assertEqual(failed, ['mutation'])
        _, _, failed, _ = self.verdict(trace={'runs': 128, 'executed': 0})
        self.assertEqual(failed, ['body'])

    def test_a_restricted_control_word_passes_only_without_x87(self):
        only = {'0x27f': {'runs': 800, 'mismatches': 0}}
        verdict, _, failed, notes = self.verdict(fpcws=only, x87={'retail': 0, 'candidate': 0},
                                                 fpcw_note='integer only')
        self.assertEqual((verdict, failed), ('proof', []))
        self.assertIn('integer only', notes[0])
        verdict, reasons, failed, _ = self.verdict(fpcws=only, x87={'retail': 2, 'candidate': 0})
        self.assertEqual((verdict, failed), ('fails', ['fpcw']))
        self.assertIn('0x7f not run', reasons[0])
        # x87 code in a helper the candidate places from its own object counts too.
        verdict, _, failed, _ = self.verdict(fpcws=only, x87={'retail': 0, 'candidate': 0, 'candidate_code': 4})
        self.assertEqual((verdict, failed), ('fails', ['fpcw']))

    def test_fault_frame_runs_agree_with_a_note(self):
        runs = {'0x27f': {'runs': 800, 'mismatches': 0, 'fault_frame': 2},
                '0x7f': {'runs': 800, 'mismatches': 0, 'fault_frame': 2}}
        verdict, _, failed, notes = self.verdict(fpcws=runs, frames={'retail': 0x20, 'candidate': 0x24})
        self.assertEqual((verdict, failed), ('proof', []))
        self.assertEqual(len(notes), 2)                           # one per control word, 0x7f first
        self.assertIn('2 runs at 0x27f agree; both fault, frame-relative registers differ by the frame delta +0x4 '
                      '(locals: retail 0x20, candidate 0x24', notes[1])

    def test_limit_prefix_runs_agree_with_a_note(self):
        runs = {'0x27f': {'runs': 800, 'mismatches': 0, 'limit_prefix': 1}, '0x7f': {'runs': 800, 'mismatches': 0}}
        verdict, _, failed, notes = self.verdict(fpcws=runs, max_insns=20_000_000)
        self.assertEqual((verdict, failed), ('proof', []))
        self.assertEqual(notes, ['1 runs at 0x27f agree up to the cut-off; both bodies run past 20,000,000 '
                                 'instructions, and the calls agree up to the shorter log (registers and writes at '
                                 'the cut-off not compared)'])

    def test_notes_do_not_fail(self):
        runs = {'0x27f': {'runs': 800, 'mismatches': 0, 'within_ulps': 3, 'worst_ulps': 1},
                '0x7f': {'runs': 800, 'mismatches': 0}}
        verdict, _, _, notes = self.verdict(fpcws=runs, retail_faults=2, attributes={'SET_FLAG': True})
        self.assertEqual(verdict, 'proof')
        self.assertEqual(len(notes), 3)

    def test_row_verdict(self):
        good = dict(good_result(), verdict='proof', reasons=[], failed=[])
        weak = dict(good_result(), case='weak', verdict='fails', reasons=['probes never reached: x'],
                    failed=['probes'])
        wrong = dict(good_result(), case='wrong', verdict='fails', reasons=['1 of 800 runs differ at 0x7f'],
                     failed=['mismatch'])
        self.assertEqual(proof.row_verdict([]), ('no case', ['no emu case covers this body']))
        self.assertEqual(proof.row_verdict([good, weak]), ('proof', []))
        self.assertEqual(proof.row_verdict([good, wrong])[0], 'fails')
        self.assertEqual(proof.row_verdict([weak]), ('fails', ['weak: probes never reached: x']))


class ReportTests(unittest.TestCase):
    def test_assemble_summarize_and_render(self):
        rows = [row(0x401000, '?A@@YAXXZ', size=100), row(0x402000, '?B@@YAXXZ', size=200),
                row(0x403000, '?C@@YAXXZ', size=300), row(0x404000, '?D@@YAXXZ', size=400)]
        coverage = {'0x00401000': [proof.Coverage('case_a', 'entry', '?A@@YAXXZ')],
                    '0x00402000': [proof.Coverage('case_b', 'callee', '?B@@YAXXZ')],
                    '0x00403000': [],
                    '0x00404000': [proof.Coverage('case_d', 'entry', '?D@@YAXXZ')]}
        mismatching = good_result(fpcws={'0x27f': {'runs': 800, 'mismatches': 4}, '0x7f': {'runs': 800, 'mismatches': 0}})
        results = [{'case': 'case_a', 'rows': {'0x00401000': good_result(case='case_a')}},
                   {'case': 'case_b', 'rows': {'0x00402000': dict(mismatching, case='case_b', how='callee')}}]
        errors = {'0x00404000': {'case_d': 'no candidate object x.obj'}}
        records = proof.assemble(rows, coverage, results, errors, {'min_cases': 800})
        self.assertEqual([r['verdict'] for r in records], ['proof', 'fails', 'no case', 'fails'])
        summary = proof.summarize(records)
        self.assertEqual({k: summary[k] for k in ('nonexact', 'with_case', 'proof', 'fails', 'no_case')},
                         {'nonexact': 4, 'with_case': 3, 'proof': 1, 'fails': 2, 'no_case': 1})
        self.assertEqual(summary['failing_checks']['mismatch'], 1)
        self.assertEqual(summary['failing_checks']['error'], 1)
        self.assertEqual(summary['bytes'], {'nonexact': 1000, 'proof': 100})
        self.assertEqual(summary['fault_frame_rows'], 0)
        report = {'meta': {'census': 'c.json', 'build': 'b', 'settings': {'seed': 1, 'n': 800, 'min_cases': 800,
                                                                         'mutants': 3, 'min_size': 32}},
                  'summary': summary, 'rows': records}
        text = proof.render_markdown(report)
        self.assertIn('4 nonexact bodies of 32 bytes or more: 3 with a case, 1 proven, 2 failing, 1 without a case',
                      text)
        self.assertIn('| 0x00401000 | `A` | 100 | 0.500 | case_a | 800/0 | 800/0 | 0 | 2/2 | yes (branch2, try 1, '
                      '2 runs) | proof |', text)
        self.assertIn('case_b (callee) | 800/4 | 800/0', text)
        self.assertIn('## Failures', text)
        self.assertIn('## Without a case', text)
        json.dumps(report)

    def test_fault_frame_and_limit_runs_show_in_the_table_and_summary(self):
        case = {'fpcws': {'0x27f': {'runs': 800, 'mismatches': 0, 'fault_frame': 3},
                          '0x7f': {'runs': 800, 'mismatches': 0, 'fault_frame': 1, 'limit_prefix': 2}}}
        self.assertEqual(proof._fpcw_cell(case, 0x027f), '800/0 (3 ff)')
        self.assertEqual(proof._fpcw_cell(case, 0x007f), '800/0 (1 ff, 2 lp)')
        self.assertEqual(proof._fpcw_cell(case, 0x037f), '-')
        summary = proof.summarize([{'size': 1, 'verdict': 'proof', 'cases': [case]}])
        self.assertEqual((summary['fault_frame_rows'], summary['limit_prefix_rows']), (1, 1))


@unittest.skipUnless(os.name == 'nt' and os.environ.get('VC6_ROOT') and os.environ.get('MCM2_EXE')
                     and HAVE_UNICORN and HAVE_CAPSTONE,
                     'requires native Windows, VC6_ROOT, private MCM2_EXE, unicorn and capstone')
class IntegrationTests(unittest.TestCase):
    def test_shadow_fill_triangle_end_to_end(self):
        from mcm2tool.pe import PEImage
        from tools.audit_game_vtables import function_size
        from tools.linked_accuracy import retail_sizes
        module = emu_diff.load_case('shadow_fill_triangle')
        va = module.RETAIL_VA
        retail = Path(os.environ['MCM2_EXE'])
        size = retail_sizes().get(va) or function_size(PEImage(retail), va)
        with tempfile.TemporaryDirectory(prefix='nonexact-proof-test-') as tmp:
            build = Path(tmp) / 'build'
            obj = (build / 'objects' / module.SOURCE).with_suffix('.obj')
            obj.parent.mkdir(parents=True)
            emu_diff.compile_source(module.SOURCE, obj)
            census = Path(tmp) / 'census.json'
            census.write_text(json.dumps([{'symbol': module.SYMBOL, 'object': obj.name, 'retail_va': hex(va),
                                           'retail_bytes': size, 'score': 0.5, 'via': []}]), encoding='utf-8')
            out = Path(tmp) / 'out'
            with contextlib.redirect_stdout(io.StringIO()):
                code = proof.main(['--report', str(census), '--build', str(build), '--retail', str(retail),
                                   '--only', hex(va), '-n', '40', '--min-cases', '40', '--out', str(out)])
            report = json.loads((out / 'report.json').read_text(encoding='utf-8'))
        self.assertEqual(code, 0)
        record = report['rows'][0]
        self.assertEqual(record['verdict'], 'proof', record)
        case = record['cases'][0]
        self.assertEqual(case['fpcws']['0x27f']['runs'], 40)
        self.assertEqual(case['fpcws']['0x27f']['mismatches'], 0)
        self.assertNotIn('0x7f', case['fpcws'])                   # the case is integer only
        self.assertEqual((case['x87']['retail'], case['x87']['candidate'], case['x87']['candidate_code']), (0, 0, 0))
        self.assertTrue(case['mutation']['caught'])
        self.assertGreater(case['trace']['executed'], 0)


if __name__ == '__main__':
    unittest.main()
