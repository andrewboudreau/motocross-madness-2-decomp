"""The game's resources: the icon file rebuilt from a game copy, the resource
stage of the game build, and the linked `.rsrc` against retail's.

The synthetic tests need no private input. The last test compiles
src/krusty2/mcm2.rc with VC6 RC, links the .res with VC6 LINK and compares
the section with retail's, when MCM2_EXE and VC6_ROOT are set.
"""
import json
import os
from pathlib import Path
import struct
import tempfile
import unittest
from unittest.mock import patch

from mcm2tool.pe import PEImage
from mcm2tool.resources import (ICON_HEADER, RT_GROUP_ICON, RT_ICON, RT_VERSION, ResourceError,
                                assemble_ico, compare_images, group_icon_ids, icon_file,
                                read_tree)
from tools.build_game import (ROOT, build_resources, compile_resources, resource_compiler,
                              resource_config)

ICON_SMALL = b'\x28' + bytes(39) + b'small-image'
ICON_LARGE = b'\x28' + bytes(39) + b'large-image-with-more-bytes'


def group(*entries):
    """GRPICONDIR + GRPICONDIRENTRYs: (width, height, colours, bits, bytes, id)."""
    out = ICON_HEADER.pack(0, 1, len(entries))
    for width, height, colours, bits, size, ident in entries:
        out += struct.pack('<BBBBHHIH', width, height, colours, 0, 1, bits, size, ident)
    return out


def rsrc_section(resources: dict, rva: int) -> bytes:
    """A resource section laid out as CVTRES does: directories breadth first,
    then the data entries, then each resource on an 8-byte boundary."""
    types = sorted({kind for kind, _, _ in resources})
    names = {kind: sorted({name for k, name, _ in resources if k == kind}) for kind in types}
    langs = {(kind, name): sorted(l for k, n, l in resources if (k, n) == (kind, name))
             for kind in types for name in names[kind]}
    size = lambda count: 16 + 8 * count
    offset = size(len(types))
    type_at, name_at = {}, {}
    for kind in types:
        type_at[kind] = offset
        offset += size(len(names[kind]))
    for key in langs:
        name_at[key] = offset
        offset += size(len(langs[key]))
    leaves = sorted(resources)
    entry_at = {leaf: offset + 16 * index for index, leaf in enumerate(leaves)}
    offset += 16 * len(leaves)
    data_at = {}
    for leaf in leaves:
        offset = (offset + 7) & ~7
        data_at[leaf] = offset
        offset += len(resources[leaf])
    out = bytearray((offset + 3) & ~3)

    def directory(at, children):
        struct.pack_into('<IIHHHH', out, at, 0, 0, 0, 0, 0, len(children))
        for index, (ident, target) in enumerate(children):
            struct.pack_into('<II', out, at + 16 + 8 * index, ident, target)

    directory(0, [(kind, 0x80000000 | type_at[kind]) for kind in types])
    for kind in types:
        directory(type_at[kind], [(name, 0x80000000 | name_at[kind, name]) for name in names[kind]])
    for (kind, name), languages in langs.items():
        directory(name_at[kind, name], [(lang, entry_at[kind, name, lang]) for lang in languages])
    for leaf in leaves:
        struct.pack_into('<IIII', out, entry_at[leaf], rva + data_at[leaf], len(resources[leaf]), 0, 0)
        out[data_at[leaf]:data_at[leaf] + len(resources[leaf])] = resources[leaf]
    return bytes(out)


def write_pe(path: Path, section: bytes, rva: int) -> Path:
    """A minimal PE32 image whose only section is `.rsrc` at ``rva``."""
    raw = (len(section) + 0x1ff) & ~0x1ff
    optional = bytearray(0xe0)
    struct.pack_into('<H', optional, 0, 0x10b)
    struct.pack_into('<IIII', optional, 28, 0x400000, 0x1000, 0x200, 0)
    struct.pack_into('<II', optional, 56, rva + 0x1000, 0x200)
    struct.pack_into('<I', optional, 92, 16)
    struct.pack_into('<II', optional, 96 + 8 * 2, rva, len(section))
    header = bytearray(0x200)
    header[:2] = b'MZ'
    struct.pack_into('<I', header, 0x3c, 0x40)
    header[0x40:0x44] = b'PE\0\0'
    struct.pack_into('<HHIIIHH', header, 0x44, 0x14c, 1, 0, 0, 0, len(optional), 0x10f)
    header[0x58:0x58 + len(optional)] = optional
    struct.pack_into('<8sIIIIIIHHI', header, 0x58 + len(optional), b'.rsrc', len(section), rva,
                     raw, 0x200, 0, 0, 0, 0, 0x40000040)
    path.write_bytes(bytes(header) + section + bytes(raw - len(section)))
    return path


GROUP = group((32, 32, 16, 4, len(ICON_LARGE), 2), (16, 16, 16, 4, len(ICON_SMALL), 1))
RESOURCES = {(RT_ICON, 1, 1033): ICON_SMALL, (RT_ICON, 2, 1033): ICON_LARGE,
             (RT_GROUP_ICON, 32512, 1033): GROUP, (RT_VERSION, 1, 1033): b'version-block'}


class IconFileTests(unittest.TestCase):
    def test_images_follow_the_directory_in_group_order(self):
        ico = assemble_ico(GROUP, {1: ICON_SMALL, 2: ICON_LARGE})
        self.assertEqual(ICON_HEADER.unpack_from(ico), (0, 1, 2))
        first = struct.unpack_from('<BBBBHHII', ico, 6)
        second = struct.unpack_from('<BBBBHHII', ico, 22)
        self.assertEqual(first, (32, 32, 16, 0, 1, 4, len(ICON_LARGE), 38))
        self.assertEqual(second, (16, 16, 16, 0, 1, 4, len(ICON_SMALL), 38 + len(ICON_LARGE)))
        self.assertEqual(ico[38:], ICON_LARGE + ICON_SMALL)
        self.assertEqual(group_icon_ids(GROUP), [2, 1])

    def test_inconsistent_groups_are_refused(self):
        with self.assertRaisesRegex(ResourceError, 'missing'):
            assemble_ico(GROUP, {2: ICON_LARGE})
        with self.assertRaisesRegex(ResourceError, 'the group says'):
            assemble_ico(GROUP, {1: ICON_SMALL + b'!', 2: ICON_LARGE})
        cursor = struct.pack('<HHH', 0, 2, 1) + GROUP[6:20]
        with self.assertRaisesRegex(ResourceError, 'not an icon group'):
            assemble_ico(cursor, {2: ICON_LARGE})
        with self.assertRaisesRegex(ResourceError, 'does not hold'):
            assemble_ico(GROUP[:-1], {1: ICON_SMALL, 2: ICON_LARGE})


class ResourceTreeTests(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.addCleanup(self.tmp.cleanup)
        self.root = Path(self.tmp.name)
        self.retail = write_pe(self.root / 'retail.exe', rsrc_section(RESOURCES, 0x5000), 0x5000)

    def test_the_tree_and_the_icon_file_come_back_from_an_image(self):
        tree = read_tree(PEImage(self.retail))
        self.assertEqual([e.path for e in tree.entries], sorted(RESOURCES))
        self.assertEqual([d.path for d in tree.directories],
                         [(), (RT_ICON,), (RT_ICON, 1), (RT_ICON, 2), (RT_GROUP_ICON,),
                          (RT_GROUP_ICON, 32512), (RT_VERSION,), (RT_VERSION, 1)])
        for entry in tree.entries:
            self.assertEqual(tree.content(entry), RESOURCES[entry.path])
        self.assertEqual(icon_file(tree), assemble_ico(GROUP, {1: ICON_SMALL, 2: ICON_LARGE}))
        with self.assertRaisesRegex(ResourceError, 'named 7'):
            icon_file(tree, 7)

    def test_a_moved_section_compares_equal_and_each_difference_is_placed(self):
        moved = write_pe(self.root / 'moved.exe', rsrc_section(RESOURCES, 0x9000), 0x9000)
        result = compare_images(PEImage(moved), PEImage(self.retail))
        self.assertEqual(result['equal_bytes'], result['compared_bytes'])
        self.assertLess(result['raw_equal_bytes'], result['compared_bytes'])
        self.assertFalse(result['same_rva'])
        self.assertTrue(result['same_size'] and result['same_directories'] and result['same_entries'])
        changed = dict(RESOURCES)
        changed[RT_VERSION, 1, 1033] = b'version-blocK'
        edited = write_pe(self.root / 'edited.exe', rsrc_section(changed, 0x5000), 0x5000)
        result = compare_images(PEImage(edited), PEImage(self.retail))
        self.assertEqual(result['compared_bytes'] - result['equal_bytes'], 1)
        self.assertEqual([d['region'] for d in result['differences']], ['data 16/1/1033'])
        section = bytearray(rsrc_section(RESOURCES, 0x5000))
        struct.pack_into('<I', section, 4, 0x3b9aca00)  # a root directory timestamp
        stamped = write_pe(self.root / 'stamped.exe', bytes(section), 0x5000)
        result = compare_images(PEImage(stamped), PEImage(self.retail))
        self.assertFalse(result['same_directories'])
        self.assertEqual({d['region'] for d in result['differences']}, {'directory root'})


class ResourceStageTests(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.addCleanup(self.tmp.cleanup)
        self.root = Path(self.tmp.name)

    def test_configuration_names_a_source_script_and_plain_icon_files(self):
        script = self.root / 'src/game.rc'
        script.parent.mkdir()
        script.write_text('')
        spec = {'resources': {'script': 'src/game.rc', 'icons': {'game.ico': 32512}}}
        self.assertEqual(resource_config(self.root, spec),
                         {'script': script.resolve(), 'icons': {'game.ico': 32512}})
        self.assertIsNone(resource_config(self.root, {}))
        for bad in ({'script': 'src/missing.rc'}, {'script': 'src'}, {'script': '../game.rc'},
                    {'script': 'src/game.rc', 'icons': {'../game.ico': 1}},
                    {'script': 'src/game.rc', 'icons': {'game.bmp': 1}},
                    {'script': 'src/game.rc', 'icons': {'game.ico': '32512'}}):
            with self.assertRaises(ValueError, msg=bad):
                resource_config(self.root, {'resources': bad})

    def test_the_project_script_is_configured(self):
        spec = json.loads((ROOT / 'config/game_build.json').read_text())
        config = resource_config(ROOT, spec)
        text = config['script'].read_bytes().decode('cp1252')
        for name in config['icons']:
            self.assertIn(f'"{name}"', text)
        self.assertIn('#pragma code_page(1252)', text)

    def test_rc_is_found_beside_rcdll_in_either_vc6_layout(self):
        for layout in ('VC98/Bin', 'Common/MSDev98/Bin'):
            with self.subTest(layout=layout), tempfile.TemporaryDirectory() as tmp:
                vc6 = Path(tmp).resolve()
                (vc6 / 'VC98/Bin').mkdir(parents=True)
                (vc6 / 'VC98/Bin/CL.EXE').write_bytes(b'')
                bin_dir = vc6 / layout
                bin_dir.mkdir(parents=True, exist_ok=True)
                (bin_dir / 'RC.EXE').write_bytes(b'')
                self.assertIsNone(resource_compiler(vc6))
                (bin_dir / 'RCDLL.DLL').write_bytes(b'')
                self.assertEqual(resource_compiler(vc6), bin_dir / 'RC.EXE')

    def test_without_a_game_copy_the_build_links_without_resources(self):
        spec = json.loads((ROOT / 'config/game_build.json').read_text())
        for retail, enabled in ((None, True), (self.root / 'missing.exe', True),
                                (self.root, False), (None, False)):
            with patch('tools.build_game.compile_resources') as compiled:
                row = build_resources(self.root, self.root, 'windows', {}, spec, retail, enabled)
            compiled.assert_not_called()
            self.assertFalse(row['built'])
            self.assertTrue(row['reason'])
        row = build_resources(self.root, self.root, 'windows', {}, {}, self.root, True)
        self.assertEqual(row, {'built': False, 'reason': 'no resource script is configured'})

    def test_rc_runs_in_the_icon_directory_with_vc6_headers_only(self):
        vc6 = self.root / 'vc6'
        for directory in ('VC98/Bin', 'VC98/Include', 'VC98/MFC/Include'):
            (vc6 / directory).mkdir(parents=True)
        for name in ('CL.EXE', 'RC.EXE', 'RCDLL.DLL'):
            (vc6 / 'VC98/Bin' / name).write_bytes(b'')
        script = self.root / 'game.rc'
        script.write_text('')
        retail = write_pe(self.root / 'retail.exe', rsrc_section(RESOURCES, 0x5000), 0x5000)
        calls = []

        def rc(command, cwd, env, log):
            calls.append((command, cwd))
            Path(next(arg for arg in command if arg.startswith('/fo'))[3:]).write_bytes(bytes(64))
            return {'command': command, 'returncode': 0, 'log': str(log)}

        build = self.root / 'build'
        with patch('tools.build_game.ROOT', self.root), patch('tools.build_game.run_command', rc):
            row = compile_resources(build, vc6, 'windows', {},
                                    {'script': script, 'icons': {'game.ico': 32512}}, retail)
        self.assertTrue(row['built'])
        command, cwd = calls[0]
        self.assertEqual(cwd, build / 'resources')
        # A copy runs, away from the IDE directory the compatibility assistant flags.
        self.assertEqual(command[0], str((cwd / 'rc/RC.EXE').resolve()))
        self.assertTrue((cwd / 'rc/RCDLL.DLL').is_file())
        self.assertEqual((cwd / 'game.ico').read_bytes(),
                         assemble_ico(GROUP, {1: ICON_SMALL, 2: ICON_LARGE}))
        self.assertEqual(command[1:6], ['/l', '0x409', '/d', 'NDEBUG', '/x'])
        self.assertEqual([command[i + 1] for i, arg in enumerate(command) if arg == '/i'],
                         [str((vc6 / 'VC98/Include').resolve()),
                          str((vc6 / 'VC98/MFC/Include').resolve())])
        self.assertEqual(command[-2:], ['/fo' + str((cwd / 'game.res').resolve()),
                                        str(script.resolve())])
        self.assertEqual(row['res'], str(cwd / 'game.res'))


@unittest.skipUnless(os.environ.get('MCM2_EXE') and os.environ.get('VC6_ROOT'),
                     'needs the retail executable (MCM2_EXE) and VC6 (VC6_ROOT)')
class LinkedResourcesTests(unittest.TestCase):
    def test_vc6_rc_and_link_rebuild_retails_rsrc(self):
        from mcm2tool.toolchain import find_child_ci, find_vc6_bin
        from mcm2tool.vc6_runtime import executable_command, runner_kind, windows_path
        from tools.build_game import run_command

        vc6, retail = Path(os.environ['VC6_ROOT']).resolve(), Path(os.environ['MCM2_EXE'])
        spec = json.loads((ROOT / 'config/game_build.json').read_text())
        runner = runner_kind()
        env = dict(os.environ)
        env['PATH'] = str(find_vc6_bin(vc6)) + os.pathsep + env.get('PATH', '')
        with tempfile.TemporaryDirectory() as tmp:
            build = Path(tmp)
            row = build_resources(build, vc6, runner, env, spec, retail)
            self.assertTrue(row['built'], (build / 'resources/rc.log').read_text())
            # The .rsrc LINK makes of a .res does not depend on the other inputs,
            # so a resource-only DLL stands in for the whole game here.
            image = build / 'resources.dll'
            link = find_child_ci(find_vc6_bin(vc6), 'link.exe')
            linked = run_command([*executable_command(link, runner), '/nologo', '/DLL',
                                  '/NOENTRY', '/MACHINE:I386',
                                  '/OUT:' + windows_path(image, runner),
                                  windows_path(Path(row['res']), runner)],
                                 build, env, build / 'link.log')
            self.assertEqual(linked['returncode'], 0, (build / 'link.log').read_text())
            result = compare_images(PEImage(image), PEImage(retail))
        self.assertEqual(result['differences'], [])
        self.assertEqual((result['equal_bytes'], result['compared_bytes']), (0x3000, 0x3000))
        self.assertTrue(result['same_size'] and result['same_directories'] and result['same_entries'])


if __name__ == '__main__':
    unittest.main()
