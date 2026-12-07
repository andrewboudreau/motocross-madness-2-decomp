"""tools/strip_address_comments.py: which address comments go, which stay, and what is kept."""
from __future__ import annotations

import unittest

from tools import strip_address_comments as S

BINDINGS = {
    0x00404DE0: {'?OnActivate@BackgroundImage@@UAEHXZ'},
    0x004E9BA0: {'?OpenArchive@SceneManager@@QAEHPBD@Z'},
    0x004ACCA0: {'?AcknowledgeMessage@Net@@QAEXF@Z'},
    0x0068A320: {'?g_terrainTotalTicks@@3HA'},
    0x00428C20: {'?TreeBoxOverlap@@YAHPAUQueryTreeNode@@0PBUMatrix4@@1@Z'},
    0x00403D50: {'??0BackgroundImage@@QAE@H@Z'},
    0x00404010: {'??1BackgroundImage@@UAE@XZ'},
    0x004A3010: {'??2@YAPAXIPBDH@Z'},
    0x00577828: {'_kVec3Zero'},
}


def run(text: str) -> str:
    return S.strip_text(text, BINDINGS)[0]


class StripAddressCommentTests(unittest.TestCase):
    def test_address_only_line_before_its_definition_goes(self):
        self.assertEqual(run('// 0x00404de0\nint BackgroundImage::OnActivate() {\n'),
                         'int BackgroundImage::OnActivate() {\n')

    def test_leading_address_goes_and_the_text_stays_capitalised(self):
        self.assertEqual(run('// 0x004e9ba0: keeps the open archive.\nint SceneManager::OpenArchive(const char* name) {\n'),
                         '// Keeps the open archive.\nint SceneManager::OpenArchive(const char* name) {\n')

    def test_code_like_first_word_is_not_capitalised(self):
        self.assertEqual(run('// 0x004e9ba0: out = v * m.\nint SceneManager::OpenArchive(const char* name) {\n'),
                         '// out = v * m.\nint SceneManager::OpenArchive(const char* name) {\n')

    def test_subject_is_the_first_code_line_after_the_block(self):
        text = '// 0x004e9ba0: keeps the archive\n// when it is already open.\nint SceneManager::OpenArchive(const char* n) {\n'
        self.assertEqual(run(text), '// Keeps the archive\n// when it is already open.\nint SceneManager::OpenArchive(const char* n) {\n')

    def test_trailing_address_on_a_declaration_goes(self):
        self.assertEqual(run('    void AcknowledgeMessage(short sequence);  // 0x004acca0\n'),
                         '    void AcknowledgeMessage(short sequence);\n')

    def test_capitalisation_leaves_code_words_alone(self):
        cases = {
            'keeps the archive': 'Keeps the archive',
            'a wire sphere about the y axis': 'A wire sphere about the y axis',
            'sends (or records) message 13': 'Sends (or records) message 13',
            'out-of-line copy': 'Out-of-line copy',
            'out = v * m': 'out = v * m',
            'normal = normalize(v)': 'normal = normalize(v)',
            'a and b are swapped': 'a and b are swapped',
            'p->next': 'p->next',
            'v * R(world)': 'v * R(world)',
            'qsort order, largest first': 'qsort order, largest first',
            'printf to the log handle': 'printf to the log handle',
            'operator new(size, __FILE__, __LINE__)': 'operator new(size, __FILE__, __LINE__)',
            'thiscall, ret 8': 'thiscall, ret 8',
            'field_0x10 is': 'field_0x10 is',
        }
        for text, expected in cases.items():
            with self.subTest(text=text):
                self.assertEqual(S.capitalise(text), expected)

    def test_trailing_address_before_text_goes_and_the_text_stays(self):
        self.assertEqual(run('    void AcknowledgeMessage(short sequence);  // 0x004acca0: acks it\n'),
                         '    void AcknowledgeMessage(short sequence);  // acks it\n')
        self.assertEqual(run('int g_terrainTotalTicks; // 0x0068a320; all frames\n'),
                         'int g_terrainTotalTicks; // all frames\n')

    def test_trailing_address_on_data_goes(self):
        self.assertEqual(run('int g_terrainTotalTicks;           // 0x0068a320\n'), 'int g_terrainTotalTicks;\n')
        self.assertEqual(run('static const Vec3 kVec3Zero = Vec3(0, 0, 0); // 0x00577828\n'),
                         'static const Vec3 kVec3Zero = Vec3(0, 0, 0);\n')

    def test_trailing_address_on_the_last_line_of_a_declaration_goes(self):
        text = 'int TreeBoxOverlap(QueryTreeNode* a, QueryTreeNode* b,\n                   const Matrix4* xfB);  // 0x00428c20\n'
        self.assertEqual(run(text), 'int TreeBoxOverlap(QueryTreeNode* a, QueryTreeNode* b,\n                   const Matrix4* xfB);\n')

    def test_constructors_destructors_and_global_operators(self):
        self.assertEqual(run('// 0x00403d50\nBackgroundImage::BackgroundImage(int flags) {\n'),
                         'BackgroundImage::BackgroundImage(int flags) {\n')
        self.assertEqual(run('    virtual ~BackgroundImage();  // 0x00404010\n'), '    virtual ~BackgroundImage();\n')
        self.assertEqual(run('void* operator new(unsigned int size, const char* file, int line);  // 0x004a3010\n'),
                         'void* operator new(unsigned int size, const char* file, int line);\n')

    def test_comments_that_stay(self):
        keep = [
            '// 0x00404de0\n\nint BackgroundImage::OnActivate() {\n',          # blank line: ambiguous subject
            '// 0x00404de0\nint KrustyUI::OnActivate() {\n',                    # bound to another class
            '// 0x00499ac0\nvoid KrustyUI::Enable() {\n',                       # no binding holds the address
            '// 0x00404de0..0x00404e80 is the tail\nint BackgroundImage::OnActivate() {\n',  # a range
            '// see 0x00404de0\nint BackgroundImage::OnActivate() {\n',          # prose that mentions it
            '    void AcknowledgeMessage(short sequence);  // 0x004acca0 (ret 4)\n',  # an annotation (S2)
            '/*\n// 0x00404de0\n*/\nint BackgroundImage::OnActivate() {\n',      # inside a block comment
            '// 0x00404de0\n#include "BackgroundImageOnActivate.cpp"\n',          # not a definition
        ]
        for text in keep:
            with self.subTest(text=text):
                self.assertEqual(run(text), text)

    def test_line_endings_are_kept(self):
        self.assertEqual(run('// 0x00404de0\r\nint BackgroundImage::OnActivate() {\r\n}\r\n'),
                         'int BackgroundImage::OnActivate() {\r\n}\r\n')

    def test_calibration_cases_hold_addresses_too(self):
        import tempfile
        from pathlib import Path
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            (root / 'tools').mkdir()
            (root / 'src').mkdir()
            (root / 'tools/run_calibration.py').write_text(
                "CASES = [\n"
                "    {'source': 'src/a.cpp', 'symbol': '?Enable@KrustyUI@@UAEXXZ', 'target_va': '0x00499ac0'},\n"
                "    {'source': 'src/b.cpp', 'symbol': '?NoAddress@@YAXXZ'},\n"
                "]\n", encoding='utf-8')
            (root / 'src/a.bindings.json').write_text('{"?OnActivate@BackgroundImage@@UAEHXZ": "0x00404de0"}',
                                                      encoding='utf-8')
            by_va = S.load_bindings(root)
        self.assertEqual(by_va[0x00499AC0], {'?Enable@KrustyUI@@UAEXXZ'})
        self.assertEqual(by_va[0x00404DE0], {'?OnActivate@BackgroundImage@@UAEHXZ'})
        self.assertEqual(S.strip_text('// 0x00499ac0\nvoid KrustyUI::Enable() {\n', by_va)[0],
                         'void KrustyUI::Enable() {\n')

    def test_symbol_names(self):
        self.assertEqual(S.symbol_names('?OnActivate@BackgroundImage@@UAEHXZ'), [('BackgroundImage', 'OnActivate')])
        self.assertEqual(S.symbol_names('??0BackgroundImage@@QAE@H@Z'), [('BackgroundImage', 'BackgroundImage')])
        self.assertEqual(S.symbol_names('??1BackgroundImage@@UAE@XZ'), [('BackgroundImage', '~BackgroundImage')])
        self.assertEqual(S.symbol_names('??2@YAPAXIPBDH@Z'), [(None, 'operator')])
        self.assertEqual(S.symbol_names('_kVec3Zero'), [(None, 'kVec3Zero')])
        self.assertEqual(S.symbol_names('_$E1'), [])
        self.assertEqual(S.symbol_names('??_7BackgroundImage@@6B@'), [])


if __name__ == '__main__':
    unittest.main()
