"""tools/runtime_watchlist.py on a small synthetic tree: grouping by reason, pointer
chains from a bound global through embedded members, typed pointer hops and a guarded
downcast, bound globals, an execute-breakpoint slot, and the reasons a key is left out
(including reads past the object a view pointer really holds, and dangling pointers)."""
import json
from pathlib import Path
import tempfile
import unittest

from tools import runtime_watchlist

PLACEHOLDERS = {
    'Game::field_0x10': 'a value no reader fixes',
    'Game::field_0x14': 'No retail access found.',
    'Game::field_0x18': 'Only written: the constructor stores 0 and nothing reads it.',
    'Owner::field_0x8': 'set by Load and compared once',
    'Settings::field_0x4': 'a view pad over several members; naming them needs a split',
    'Derived::field_0x20': 'stored by Tick; its reader is not identified',
    'Lost::field_0x4': 'read by an unidentified class',
    'g_UnknownThing': "fixed by retail's .bss order: the name moves the symbol",
    'Owner::UnknownVirtualSlot1': 'a body that fixes no role',
    'Base::UnknownVirtualSlot0': 'a shared empty body',
    'kEnumUnknown': 'nothing sets it',
}


def member(name, offset, size, type_, element=None):
    m = {'name': name, 'offset': offset, 'size': size, 'type': type_}
    if element:
        m['element'] = element
    return m


LAYOUT = {
    'Game': {'bases': [], 'members': [
        member('owner', 4, 4, 'Owner*'), member('field_0x10', 0x10, 4, 'int'),
        member('field_0x14', 0x14, 4, 'float'), member('field_0x18', 0x18, 2, 'short'),
        member('settings', 0x20, 8, 'Settings', 'Settings'), member('base', 0x28, 4, 'Base*')]},
    'Owner': {'bases': [], 'members': [member('field_0x8', 8, 1, 'unsigned char')]},
    'Settings': {'bases': [], 'members': [member('field_0x4', 4, 3, 'unsigned char[3]')]},
    'Base': {'bases': [], 'members': []},
    'Derived': {'bases': [{'name': 'Base', 'offset': 0}], 'members': [member('field_0x20', 0x20, 4, 'int')]},
    'Lost': {'bases': [], 'members': [member('field_0x4', 4, 4, 'int')]},
}
BINDINGS = {'?g_Game@@3VGame@@A': '0x00600000', '?g_UnknownThing@@3HA': '0x00600100',
            '?Load@Owner@@UAEXXZ': '0x00401040'}
VTABLES = [
    {'class': 'Base', 'vtable_va': '0x00551000', 'object_offset': 0, 'entries': ['0x00401000', '0x00401010']},
    {'class': 'Derived', 'vtable_va': '0x00552000', 'object_offset': 0, 'entries': ['0x00401000', '0x00401020']},
    {'class': 'Owner', 'vtable_va': '0x00553000', 'object_offset': 0, 'entries': ['0x00401030', '0x00401040']},
]


def make_tree(directory: Path) -> list[str]:
    """A synthetic tree; returns runtime_watchlist's arguments for it."""
    (directory / 'config').mkdir()
    (directory / 'config/placeholders.json').write_text(
        json.dumps({k: {'reason': r, 'doc': 'NAMING.md'} for k, r in PLACEHOLDERS.items()}))
    (directory / 'src/krusty2').mkdir(parents=True)
    (directory / 'src/krusty2/Game.bindings.json').write_text(json.dumps(BINDINGS))
    (directory / 'src/krusty2/Game.cpp').write_text('// nothing\n')
    (directory / 'analysis').mkdir()
    (directory / 'analysis/vtables.json').write_text(json.dumps(VTABLES))
    (directory / 'layout.json').write_text(json.dumps(
        {'classes': {name: [{'layout': layout}] for name, layout in LAYOUT.items()}}))
    return ['--root', str(directory), '--analysis', str(directory / 'analysis'),
            '--layout', str(directory / 'layout.json'), '--out', str(directory / 'out')]


class WatchlistTests(unittest.TestCase):
    def run_tool(self, extra=()):
        directory = Path(tempfile.mkdtemp(prefix='mcm2-watchlist-'))
        self.addCleanup(lambda: __import__('shutil').rmtree(directory, ignore_errors=True))
        self.assertEqual(runtime_watchlist.main(make_tree(directory) + list(extra)), 0)
        out = directory / 'out'
        return out, json.loads((out / 'summary.json').read_text())

    def test_reason_groups(self):
        self.assertEqual(runtime_watchlist.classify('No retail access found.'), 'no-access')
        self.assertEqual(runtime_watchlist.classify('Only written: stores 0'), 'only-written')
        self.assertEqual(runtime_watchlist.classify("fixed by retail's .bss order"), 'order-held')
        self.assertEqual(runtime_watchlist.classify('a view pad over two members'), 'span')
        self.assertEqual(runtime_watchlist.classify('compared with 1 by Tick'), 'candidate')

    def test_watch_lines(self):
        out, result = self.run_tool()
        lines = {line.split()[0]: line.split('#')[0].split(None, 1)[1].strip()
                 for line in (out / 'watch.txt').read_text().splitlines()
                 if line.strip() and not line.startswith('#')}
        self.assertEqual(lines, {
            'Game::field_0x10': '0x00600000 +0x10 : i32',
            'Owner::field_0x8': '0x00600000 +0x4 -> vt=0x00553000 +0x8 : u8',
            'Derived::field_0x20': '0x00600000 +0x28 -> vt=0x00552000 +0x20 : i32',
            'Settings::field_0x4': '0x00600000 +0x24 : bytes:3',
            'Game::field_0x18': '0x00600000 +0x18 : i16',
            'g_UnknownThing': '0x00600100 : i32',
        })
        groups = {e['key']: e['group'] for e in result['entries']}
        self.assertEqual(groups['Game::field_0x18'], 'only-written')
        self.assertEqual(groups['Settings::field_0x4'], 'span')
        self.assertEqual(groups['g_UnknownThing'], 'order-held')

    def test_slots_and_unobservable(self):
        out, result = self.run_tool()
        self.assertEqual([s['key'] for s in result['slots']], ['Owner::UnknownVirtualSlot1'])
        self.assertIn('Owner::UnknownVirtualSlot1  0x00401040 : u8 breakx',
                      (out / 'break-slots-1.txt').read_text())
        why = {u['key']: u['why'] for u in result['unobservable']}
        self.assertEqual(set(why), {'Game::field_0x14', 'Lost::field_0x4', 'Base::UnknownVirtualSlot0',
                                    'kEnumUnknown'})
        self.assertIn('no retail access', why['Game::field_0x14'])
        self.assertIn('reaches Lost', why['Lost::field_0x4'])
        self.assertIn('shared by 2', why['Base::UnknownVirtualSlot0'])
        self.assertEqual(result['summary']['observable_keys'], 7)

    def test_object_size_and_dangling_pointers(self):
        # Naming session 1 read past the end of the object a view pointer really holds,
        # and through pointers nothing clears after the delete; neither is watched now.
        directory = Path(tempfile.mkdtemp(prefix='mcm2-watchlist-'))
        self.addCleanup(lambda: __import__('shutil').rmtree(directory, ignore_errors=True))
        args = make_tree(directory)
        layout = {
            'Game': {'bases': [], 'members': [member('event', 4, 4, 'View*'),
                                              member('character', 8, 4, 'Character*')]},
            'View': {'bases': [], 'members': [member('field_0x8', 8, 4, 'int'),
                                              member('field_0x40', 0x40, 4, 'int')]},
            'Small': {'bases': [], 'size': 0x10, 'members': []},
            'Character': {'bases': [], 'members': [member('sltFile', 8, 4, 'Block*')]},
            'Block': {'bases': [], 'members': [member('field_0x4', 4, 4, 'int')]},
        }
        (directory / 'layout.json').write_text(json.dumps(
            {'classes': {name: [{'layout': c}] for name, c in layout.items()}}))
        (directory / 'config/placeholders.json').write_text(json.dumps(
            {k: {'reason': 'stored by Tick', 'doc': 'NAMING.md'}
             for k in ('View::field_0x8', 'View::field_0x40', 'Block::field_0x4')}))
        (directory / 'src/krusty2/Game.bindings.json').write_text(json.dumps(
            {'?g_Game@@3VGame@@A': '0x00600000', '?g_SortingDialog@@3PAVGame@@A': '0x00600200'}))
        (directory / 'src/krusty2/Game.cpp').write_text('event = (View*)(new(__FILE__, 1) Small(1));\n')
        self.assertEqual(runtime_watchlist.main(args), 0)
        result = json.loads((directory / 'out/summary.json').read_text())
        exprs = {e['name']: e['expr'] for e in result['entries']}
        self.assertEqual(exprs, {'View::field_0x8': '0x00600000 +0x4 -> +0x8'})
        why = {u['key']: u['why'] for u in result['unobservable']}
        self.assertIn('past the end', why['View::field_0x40'])
        self.assertIn('no pointer chain', why['Block::field_0x4'])

    def test_break_marks(self):
        out, _ = self.run_tool(['--break', 'Owner::field_0x8'])
        text = (out / 'watch-break.txt').read_text()
        self.assertIn('Owner::field_0x8  0x00600000 +0x4 -> vt=0x00553000 +0x8 : u8 break', text)
        self.assertIn('Game::field_0x10  0x00600000 +0x10 : i32  #', text)


if __name__ == '__main__':
    unittest.main()
