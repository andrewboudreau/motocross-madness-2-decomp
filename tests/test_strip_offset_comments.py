"""tools/strip_offset_comments.py: confirmed annotations go, their text stays, everything else stays."""
from __future__ import annotations

import unittest

from tools import layout_report as L
from tools import strip_offset_comments as S


def m(name, offset, type_='int', size=4, **extra):
    return dict(name=name, offset=offset, type=type_, size=size, **extra)


def virtual(name, slot, params=()):
    return {'name': name, 'kind': 'intro', 'params': list(params),
            'slots': [{'vtable': 'vfptr@0x0', 'offset': 0, 'vbase': None, 'slot': slot}]}


ENGINE = {'name': 'Engine', 'kind': 'struct', 'size': 0x60, 'bases': [], 'vfptr': 0, 'statics': [], 'vtables': [],
          'members': [m('rpm', 4, 'float'), m('mode', 0x24), m('state', 0x28), m('code', 0x2c), m('far', 0x30),
                      m('setup', 0x34, 'Setup*')],
          'methods': [virtual('Tick', 1, ['float']), virtual('Draw', 2)]}
DATA = {'schema': L.SCHEMA, 'unit_files': {'src/game.cpp': ['src/game.cpp', 'src/game.h']},
        'classes': {'Engine': [{'layout': ENGINE, 'units': ['src/game.cpp']}]}}


def strip(body: str, keep_sizes: bool = False, head: str = 'struct Engine {\n', newline: str = '\n'):
    text = (head + body + '};\n').replace('\n', newline)
    changes, kept, failures = S.plan_text('src/game.h', text, L.LayoutModel(DATA), {}, keep_sizes)
    assert not failures, failures        # every planned edit passed the kept-text check
    return S.apply_changes(text, changes), kept


class StripOffsetCommentTests(unittest.TestCase):
    def test_trailing_annotation_goes_and_its_text_stays(self):
        self.assertEqual(strip('    int code;  // +0x2c: written by Tick\n')[0],
                         'struct Engine {\n    int code;  // written by Tick\n};\n')

    def test_a_trailing_comment_holding_only_the_annotation_goes(self):
        self.assertEqual(strip('    int mode;                // 0x24\n')[0], 'struct Engine {\n    int mode;\n};\n')

    def test_a_whole_line_holding_only_the_annotation_goes_with_its_line(self):
        self.assertEqual(strip('    // +0x24\n    int mode;\n')[0], 'struct Engine {\n    int mode;\n};\n')

    def test_whole_line_text_is_capitalised(self):
        self.assertEqual(strip('    // slot 1: advances the engine\n    virtual int Tick(float dt);\n')[0],
                         'struct Engine {\n    // Advances the engine\n    virtual int Tick(float dt);\n};\n')

    def test_a_pointer_members_pointee_size_stays_as_text(self):
        self.assertEqual(strip('    Setup* setup;  // +0x34 0x5c-byte setup record\n')[0],
                         'struct Engine {\n    Setup* setup;  // 0x5c-byte setup record\n};\n')

    def test_class_size_goes_inline_or_leading(self):
        self.assertEqual(strip('', head='// Engine (0x60 bytes): the motor\nstruct Engine {\n')[0],
                         '// Engine: the motor\nstruct Engine {\n};\n')
        self.assertEqual(strip('', head='// 0x60-byte motor record\nstruct Engine {\n')[0],
                         '// Motor record\nstruct Engine {\n};\n')
        text, kept = strip('', keep_sizes=True, head='// 0x60-byte motor record\nstruct Engine {\n')
        self.assertEqual(text, '// 0x60-byte motor record\nstruct Engine {\n};\n')
        self.assertEqual(kept['kept: a size (--keep-sizes)'], 1)

    def test_findings_and_unverifiable_annotations_stay(self):
        body = ('    int far;    // +0x7a4 copied from the racer\n'
                '    int state;  // 0x99: a value\n'
                '    virtual void Draw();  // slot 9\n'
                '    int other;  // +0x40\n')
        text, kept = strip(body)
        self.assertEqual(text, 'struct Engine {\n' + body + '};\n')
        self.assertEqual(kept, {'kept: an annotation disagrees': 2, 'kept: an annotation cannot be verified': 2})

    def test_text_that_continues_the_annotation_stays(self):
        body = ('    int code;  // +0x2c and the next word\n'
                '    // Slot 2 is the draw\n'
                '    virtual void Draw();\n'
                '    // slot 1 (see Draw)\n'
                '    virtual int Tick(float dt);\n')
        text, kept = strip(body)
        self.assertEqual(text, 'struct Engine {\n' + body + '};\n')
        self.assertEqual(kept, {'kept: the text continues the annotation': 2,
                                'kept: the text would open with a parenthesis': 1})

    def test_crlf_line_endings_are_kept(self):
        text, _ = strip('    // +0x24\n    int mode;\n    int code;  // +0x2c: written\n', newline='\r\n')
        self.assertEqual(text, 'struct Engine {\r\n    int mode;\r\n    int code;  // written\r\n};\r\n')

    def test_kept_text_check(self):
        self.assertTrue(S.kept_text_ok(' +0x2c: written by Tick', ' written by Tick', ['+0x2c']))
        self.assertTrue(S.kept_text_ok(' slot 1 (+0x4): advances', ' Advances', ['slot 1', '+0x4']))
        self.assertTrue(S.kept_text_ok(' A setup (0x5c bytes): the loader', ' A setup: the loader', [' (0x5c bytes)']))
        self.assertFalse(S.kept_text_ok(' +0x2c: written by Tick', ' written Tick', ['+0x2c']))      # a word lost
        self.assertFalse(S.kept_text_ok(' +0x2c: written', ' written twice', ['+0x2c']))           # a word added
        self.assertFalse(S.kept_text_ok(' +0x2c: written', ' written', []))                        # not an annotation
        self.assertFalse(S.kept_text_ok(' +0x2c: by Tick', ' by Draw', ['+0x2c']))                 # a word changed

    def test_a_line_that_changed_after_planning_is_refused(self):
        text = 'struct Engine {\n    int mode;  // 0x24\n};\n'
        changes, _, _ = S.plan_text('src/game.h', text, L.LayoutModel(DATA), {})
        with self.assertRaises(ValueError):
            S.apply_changes(text.replace('int mode', 'int mood'), changes)


if __name__ == '__main__':
    unittest.main()
