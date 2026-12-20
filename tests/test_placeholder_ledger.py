"""tools/placeholder_ledger.py: the scan on a synthetic tree, and the real tree against config/placeholders.json."""
import sys
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'tools'))

import placeholder_ledger as pl  # noqa: E402

HEADER = '''\
// field_0x99 in a comment is not a placeholder
struct Foo : public Bar {
    int field_0x04;
    char field_0x08[0x0c], field_0x14;
    union {
        float field_0x18;
        int named;
    };
    unsigned char field_0x1c_bits : 4;
    virtual void UnknownVirtualSlot3();
    void Reset() { field_0x04 = 0; }
};
static float s_UnknownStatic578e8c;
'''

SOURCE = '''\
#include "Foo.h"
void Foo::Run(struct Foo* other)
{
    const char* text = "field_0x77 Unknown";
    if (other && field_0x04)
        other->field_0x14 = 0;
    s_UnknownStatic578e8c = 1.0f;
    UnknownVirtualSlot3();
}
'''


class ScanTest(unittest.TestCase):
    def scan(self) -> dict[str, str]:
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            src = root / 'src' / 'krusty2'
            src.mkdir(parents=True)
            (src / 'Foo.h').write_text(HEADER, encoding='utf-8')
            (src / 'Foo.cpp').write_text(SOURCE, encoding='utf-8')
            return pl.scan(root)

    def test_members_are_keyed_by_their_class(self):
        keys = self.scan()
        for name in ('field_0x04', 'field_0x08', 'field_0x14', 'field_0x18', 'field_0x1c_bits',
                     'UnknownVirtualSlot3'):
            self.assertIn(f'Foo::{name}', keys)
        self.assertIn('s_UnknownStatic578e8c', keys)

    def test_uses_comments_and_strings_are_not_placeholders(self):
        keys = self.scan()
        self.assertNotIn('field_0x99', str(keys))
        self.assertNotIn('field_0x77', str(keys))
        self.assertNotIn('Unknown', keys)
        self.assertNotIn('Other', str(keys))
        # the use `other && field_0x04` is not a declaration of a free field_0x04
        self.assertNotIn('field_0x04', keys)
        self.assertEqual(len(keys), 7, keys)

    def test_missing_stale_and_unexplained_entries(self):
        keys = {'Foo::field_0x04': 'src/krusty2/Foo.h', 'Foo::field_0x08': 'src/krusty2/Foo.h'}
        ledger = {
            'Foo::field_0x04': {'reason': 'only written', 'doc': 'NAMING.md'},
            'Foo::field_0x10': {'reason': 'gone', 'doc': 'NAMING.md'},
        }
        found = pl.problems(keys, ledger, strict=False)
        self.assertEqual(len(found), 2, found)
        self.assertTrue(any('field_0x08' in p and 'no ledger entry' in p for p in found))
        self.assertTrue(any('field_0x10' in p and 'stale' in p for p in found))
        ledger['Foo::field_0x08'] = {'reason': '', 'doc': ''}
        del ledger['Foo::field_0x10']
        self.assertEqual(pl.problems(keys, ledger, strict=False), [])
        self.assertEqual(len(pl.problems(keys, ledger, strict=True)), 1)

    def test_doc_anchor_must_exist(self):
        self.assertIsNone(pl.doc_problem('NAMING.md', ROOT))
        self.assertIsNotNone(pl.doc_problem('NAMING.md#no-such-heading-here', ROOT))
        self.assertIsNotNone(pl.doc_problem('NO_SUCH_DOC.md', ROOT))


class TreeTest(unittest.TestCase):
    def test_every_placeholder_has_a_ledger_entry(self):
        found = pl.problems(pl.scan(), pl.load(), strict=False)
        self.assertEqual(found, [], 'run tools/placeholder_ledger.py --sync, then give the new '
                         'entries a reason and a doc')


if __name__ == '__main__':
    unittest.main()
