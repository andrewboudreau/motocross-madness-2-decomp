"""tools/include_guards.py: guards added, renamed and refused, and nothing but the guard lines changes."""
from __future__ import annotations

import contextlib
import io
import json
import tempfile
import unittest
from pathlib import Path

from tools import include_guards as G
from tools import style_lint


def planned(text: str, path: str = 'src/krusty2/CameraState.h') -> G.Plan:
    plan = G.plan_header(path, text)
    if plan.new_text is not None:
        problem = G.check_header(plan, text)
        assert problem is None, problem
    return plan


class HeaderPlanTests(unittest.TestCase):
    def test_pragma_once_becomes_the_guard_below_the_leading_comment(self):
        text = ('// CameraState.h\r\n//\r\n// Where the camera looks.\r\n#pragma once\r\n\r\n'
                '#include "Vec3.h"\r\n\r\nstruct CameraState {\r\n    Vec3 eye;\r\n};\r\n')
        plan = planned(text)
        self.assertEqual((plan.action, plan.guard, plan.old), ('add', 'CAMERA_STATE_H', None))
        self.assertEqual(plan.new_text,
                         '// CameraState.h\r\n//\r\n// Where the camera looks.\r\n'
                         '#ifndef CAMERA_STATE_H\r\n#define CAMERA_STATE_H\r\n\r\n'
                         '#include "Vec3.h"\r\n\r\nstruct CameraState {\r\n    Vec3 eye;\r\n};\r\n'
                         '\r\n#endif\r\n')
        self.assertEqual(plan.inserted_after, [4, 10, 10])     # the #define after the old line 4; two at the end
        self.assertEqual(plan.deleted, [])

    def test_a_leading_comment_below_pragma_once_moves_above_the_guard(self):
        text = ('#pragma once\r\n\r\n// Fog.h -- the fog objects.\r\n// More about them.\r\n\r\n'
                'class Fog {\r\n};\r\n')
        plan = planned(text, 'src/krusty2/Fog.h')
        self.assertEqual(plan.new_text,
                         '// Fog.h -- the fog objects.\r\n// More about them.\r\n'
                         '#ifndef FOG_H\r\n#define FOG_H\r\n\r\nclass Fog {\r\n};\r\n\r\n#endif\r\n')
        # The comment rises two lines; the code below it keeps its line numbers.
        self.assertEqual((plan.deleted, plan.inserted_after), ([1, 2], [4, 4, 7, 7]))

    def test_a_leading_comment_that_runs_into_code_moves_above_the_guard_too(self):
        plan = planned('#pragma once\n// One registered resource.\nstruct AgeEntry {\n};\n', 'src/AgeEntry.h')
        self.assertEqual(plan.new_text, '// One registered resource.\n#ifndef AGE_ENTRY_H\n#define AGE_ENTRY_H\n'
                                        '\nstruct AgeEntry {\n};\n\n#endif\n')
        self.assertEqual((plan.deleted, plan.inserted_after), ([1], [2, 2, 2, 4, 4]))

    def test_only_the_first_comment_block_and_never_a_tag_moves(self):
        plan = planned('#pragma once\n\n// File comment.\n\n// About f.\nint f();\n')
        self.assertEqual(plan.new_text, '// File comment.\n#ifndef CAMERA_STATE_H\n#define CAMERA_STATE_H\n'
                                        '\n// About f.\nint f();\n\n#endif\n')
        plan = planned('#pragma once\n\n// About f.\n//! codegen\nint f();\n')
        self.assertEqual(plan.new_text, '#ifndef CAMERA_STATE_H\n#define CAMERA_STATE_H\n\n// About f.\n'
                                        '//! codegen\nint f();\n\n#endif\n')

    def test_a_header_that_opens_with_pragma_once(self):
        plan = planned('#pragma once\nint f();\n// trailing note\n')
        self.assertEqual(plan.new_text, '#ifndef CAMERA_STATE_H\n#define CAMERA_STATE_H\nint f();\n'
                                        '// trailing note\n\n#endif\n')

    def test_a_file_without_a_final_newline_or_with_a_blank_last_line(self):
        self.assertEqual(planned('#pragma once\nint f();').new_text,
                         '#ifndef CAMERA_STATE_H\n#define CAMERA_STATE_H\nint f();\n\n#endif\n')
        self.assertEqual(planned('#pragma once\nint f();\n\n').new_text,
                         '#ifndef CAMERA_STATE_H\n#define CAMERA_STATE_H\nint f();\n\n#endif\n')

    def test_math3d_h_loses_its_prefixed_guard(self):
        text = ('// Math3D.h -- vectors and matrices.\r\n'
                '#ifndef MCM2_PHYSICS_COMMON_MATH3D_H\r\n#define MCM2_PHYSICS_COMMON_MATH3D_H\r\n\r\n'
                'struct Vec3 { float x, y, z; };\r\n\r\n#endif // MCM2_PHYSICS_COMMON_MATH3D_H\r\n')
        plan = planned(text, 'src/krusty2/Math3D.h')
        self.assertEqual((plan.action, plan.guard, plan.old), ('rename', 'MATH3D_H', 'MCM2_PHYSICS_COMMON_MATH3D_H'))
        self.assertEqual(plan.new_text, ('// Math3D.h -- vectors and matrices.\r\n'
                                         '#ifndef MATH3D_H\r\n#define MATH3D_H\r\n\r\n'
                                         'struct Vec3 { float x, y, z; };\r\n\r\n#endif // MATH3D_H\r\n'))
        self.assertEqual((plan.inserted_after, plan.deleted), ([], []))

    def test_one_spelling_a_passing_guard_is_respelt(self):
        plan = planned('#ifndef KRUSTYBIKE_H\n#define KRUSTYBIKE_H\nint f();\n#endif\n', 'src/KrustyBike.h')
        self.assertEqual((plan.action, plan.old, plan.guard), ('rename', 'KRUSTYBIKE_H', 'KRUSTY_BIKE_H'))

    def test_pragma_once_beside_a_guard_goes(self):
        plan = planned('#pragma once\n#ifndef CAMERA_STATE_H\n#define CAMERA_STATE_H\n#pragma once\nint f();\n'
                       '#endif\n')
        self.assertEqual(plan.action, 'drop-pragma')
        self.assertEqual(plan.new_text, '#ifndef CAMERA_STATE_H\n#define CAMERA_STATE_H\nint f();\n#endif\n')
        self.assertEqual(plan.deleted, [1, 4])

    def test_a_proper_guard_is_left_as_it_is(self):
        plan = planned('// note\n#ifndef CAMERA_STATE_H\n#define CAMERA_STATE_H\nint f();\n#endif\n')
        self.assertEqual((plan.action, plan.new_text), ('ok', None))

    def test_a_header_with_neither_guard_nor_pragma_once_is_left_alone(self):
        plan = planned('// an X-macro table, included once per use\nENTRY(one)\nENTRY(two)\n')
        self.assertEqual(plan.action, 'leave')
        self.assertIn('more than once', plan.reason)
        self.assertEqual(planned('').action, 'leave')

    def test_a_malformed_guard_is_refused(self):
        plan = planned('#ifndef CAMERA_STATE_H\n#define CAMERA_STATE_H\n#endif\nint f();\n')
        self.assertEqual(plan.action, 'refuse')
        self.assertIn('closes before the end', plan.reason)

    def test_a_pragma_once_header_opening_with_another_conditional_is_wrapped(self):
        text = '#pragma once\n#ifndef MAX_RACERS\n#define MAX_RACERS 8\n#endif\nint racers[MAX_RACERS];\n'
        self.assertEqual(planned(text).new_text,
                         '#ifndef CAMERA_STATE_H\n#define CAMERA_STATE_H\n#ifndef MAX_RACERS\n#define MAX_RACERS 8\n'
                         '#endif\nint racers[MAX_RACERS];\n\n#endif\n')

    def test_a_pragma_once_header_whose_pragma_follows_code(self):
        plan = planned('// note\n#include "Vec3.h"\n#pragma once\nint f();\n')
        self.assertEqual(plan.new_text, '// note\n#ifndef CAMERA_STATE_H\n#define CAMERA_STATE_H\n'
                                        '#include "Vec3.h"\nint f();\n\n#endif\n')
        self.assertEqual((plan.inserted_after, plan.deleted), ([1, 1, 4, 4], [3]))

    def test_doubtful_pragma_lines_are_refused(self):
        self.assertIn('inside a conditional',
                      planned('#if _MSC_VER > 1000\n#pragma once\n#endif\nint f();\n').reason)
        self.assertIn('shares the #pragma once line', planned('#pragma once  // once\nint f();\n').reason)

    def test_a_header_that_uses_its_own_old_guard_is_refused(self):
        plan = planned('#ifndef OLD_GUARD_H\n#define OLD_GUARD_H\nint size = OLD_GUARD_H;\n#endif\n')
        self.assertEqual(plan.action, 'refuse')
        self.assertIn('uses its guard OLD_GUARD_H', plan.reason)

    def test_a_second_run_plans_nothing(self):
        for text in ('#pragma once\nint f();\n', '#ifndef X_H\n#define X_H\nint f();\n#endif\n'):
            new = planned(text).new_text
            self.assertEqual(planned(new).action, 'ok')
            self.assertEqual([f.rule for f in style_lint.scan_text('src/krusty2/CameraState.h', new)], [])

    def test_the_check_refuses_more_than_a_guard_change(self):
        text = '#pragma once\nint f();\n'
        plan = G.plan_header('src/CameraState.h', text)
        plan.new_text = plan.new_text.replace('int f', 'int g')
        self.assertIn('more than the guard changed', G.check_header(plan, text))


class TreeTests(unittest.TestCase):
    def tree(self, files: dict[str, str]) -> Path:
        root = Path(self.enterContext(tempfile.TemporaryDirectory()))
        for name, text in files.items():
            (root / name).parent.mkdir(parents=True, exist_ok=True)
            (root / name).write_bytes(text.encode('latin-1'))
        return root

    def plans(self, root: Path, names: set[str] = frozenset(), selected: list[str] | None = None):
        headers = [rel for rel in style_lint.source_files(root) if rel.endswith('.h')]
        plans, edited = G.plan_tree(root, selected or headers, set(names))
        return {plan.file: plan for plan in plans}, edited

    def test_headers_whose_names_spell_one_guard_are_refused(self):
        root = self.tree({'src/a/Math3D.h': '#pragma once\nint f();\n',
                          'src/b/math3d.h': '#pragma once\nint g();\n',
                          'src/k/DebugAlloc.h': '#pragma once\nvoid* DebugMalloc(int);\n',
                          'src/k/core/DebugAlloc.h': '#ifndef DEBUG_ALLOC_H\n#define DEBUG_ALLOC_H\n'
                                                     'void* DebugMalloc(int);\n#endif\n',
                          'src/k/Quat.h': '#pragma once\nstruct Quat;\n'})
        plans, _ = self.plans(root)
        self.assertEqual({rel: plan.action for rel, plan in plans.items()},
                         {'src/a/Math3D.h': 'refuse', 'src/b/math3d.h': 'refuse', 'src/k/DebugAlloc.h': 'refuse',
                          'src/k/core/DebugAlloc.h': 'ok', 'src/k/Quat.h': 'add'})
        self.assertIn('MATH3D_H is also the guard of src/b/math3d.h', plans['src/a/Math3D.h'].reason)
        self.assertIn('src/k/core/DebugAlloc.h', plans['src/k/DebugAlloc.h'].reason)

    def test_a_header_left_out_still_holds_its_name(self):
        root = self.tree({'src/a/Quat.h': '#pragma once\nstruct Quat;\n',
                          'src/b/Quat.h': '#pragma once\nstruct Quat;\n'})
        plans, _ = self.plans(root, {'src/b/Quat.h'})
        self.assertEqual({rel: plan.action for rel, plan in plans.items()}, {'src/a/Quat.h': 'refuse'})

    def test_a_name_already_in_use_is_refused(self):
        root = self.tree({'src/Vehicle.h': '#pragma once\nstruct Vehicle;\n',
                          'src/Garage.cpp': '#ifdef VEHICLE_H\nint garage;\n#endif\n',
                          'src/Wheel.h': '#pragma once\nstruct Wheel;\n',
                          'src/Wheel.cpp': '// WHEEL_H is only mentioned here\n'})
        plans, _ = self.plans(root)
        self.assertEqual(plans['src/Vehicle.h'].action, 'refuse')
        self.assertIn('VEHICLE_H is already used in src/Garage.cpp:1', plans['src/Vehicle.h'].reason)
        self.assertEqual(plans['src/Wheel.h'].action, 'add')

    def test_a_conditional_on_the_old_name_is_rewritten_with_it(self):
        old = 'MCM2_PHYSICS_COMMON_SOULTREEOBJECT_H'
        header = f'#ifndef {old}\r\n#define {old}\r\nclass SoultreeObject;\r\n#endif\r\n'
        renderer = (f'// a view of the object: never include both\r\n#ifdef {old}\r\n#error "two views"\r\n'
                    '#endif\r\n')
        root = self.tree({'src/SoultreeObject.h': header, 'src/Renderer.cpp': renderer})
        plans, edited = self.plans(root)
        self.assertEqual(plans['src/SoultreeObject.h'].action, 'rename')
        text, renamed = edited['src/Renderer.cpp']
        self.assertEqual(text, renderer.replace(f'#ifdef {old}', '#ifdef SOULTREE_OBJECT_H'))
        self.assertEqual(renamed, {(old, 'SOULTREE_OBJECT_H')})
        self.assertIsNone(G.check_rewrite(renderer, text, renamed))
        self.assertEqual(G.check_rewrite(renderer, text.replace('#error', '#warning'), renamed),
                         'error became warning')
        self.assertEqual(G.check_rewrite(renderer, renderer, renamed), 'nothing changed')
        # the file holding the conditional is left out: no rename
        plans, edited = self.plans(root, {'Renderer.cpp'})
        self.assertEqual(plans['src/SoultreeObject.h'].action, 'refuse')
        self.assertEqual(edited, {})

    def test_a_use_of_the_old_name_in_code_refuses_the_rename(self):
        root = self.tree({'src/Quat.h': '#ifndef MCM2_QUAT_H\n#define MCM2_QUAT_H\nstruct Quat;\n#endif\n',
                          'src/Use.cpp': 'int quat_seen = MCM2_QUAT_H + 0;\n'})
        plans, edited = self.plans(root)
        self.assertEqual(plans['src/Quat.h'].action, 'refuse')
        self.assertIn('src/Use.cpp:1 (code)', plans['src/Quat.h'].reason)

    def run_tool(self, root: Path, *args: str) -> tuple[int, str]:
        out = io.StringIO()
        with contextlib.redirect_stdout(out), contextlib.redirect_stderr(io.StringIO()):
            status = G.main(['--root', str(root), *args])
        return status, out.getvalue()

    def test_dry_run_apply_and_json(self):
        root = self.tree({'src/k/Quat.h': '// Quat.h\r\n#pragma once\r\n\r\nstruct Quat;\r\n',
                          'src/k/Math3D.h': '#ifndef MCM2_PHYSICS_COMMON_MATH3D_H\r\n'
                                            '#define MCM2_PHYSICS_COMMON_MATH3D_H\r\n#endif\r\n',
                          'src/k/Table.h': 'ENTRY(one)\r\n',
                          'src/k/Held.h': '#pragma once\r\n'})
        status, out = self.run_tool(root, '--exclude', 'Held.h')
        self.assertEqual(status, 0)
        self.assertIn('would write 1 add, 1 rename, 1 leave (3 headers)', out)
        self.assertIn('leave: src/k/Table.h', out)
        self.assertEqual((root / 'src/k/Quat.h').read_bytes(), b'// Quat.h\r\n#pragma once\r\n\r\nstruct Quat;\r\n')
        report = root / 'plan.json'
        status, out = self.run_tool(root, 'src/k', '--apply', '--exclude', 'Held.h', '--json', str(report))
        self.assertEqual(status, 0)
        self.assertEqual((root / 'src/k/Quat.h').read_bytes(),
                         b'// Quat.h\r\n#ifndef QUAT_H\r\n#define QUAT_H\r\n\r\nstruct Quat;\r\n\r\n#endif\r\n')
        self.assertEqual((root / 'src/k/Math3D.h').read_bytes(), b'#ifndef MATH3D_H\r\n#define MATH3D_H\r\n#endif\r\n')
        self.assertEqual((root / 'src/k/Held.h').read_bytes(), b'#pragma once\r\n')
        data = json.loads(report.read_text(encoding='utf-8'))
        self.assertEqual(data['headers']['src/k/Quat.h']['inserted_after'], [2, 4, 4])
        status, out = self.run_tool(root, '--exclude', 'Held.h')
        self.assertIn('would write 2 ok, 1 leave (3 headers)', out)
        status, out = self.run_tool(root)
        self.assertIn('would write 1 add, 2 ok, 1 leave (4 headers)', out)

    def test_a_refusal_exits_1_and_writes_nothing_for_that_header(self):
        root = self.tree({'src/a/Quat.h': '#pragma once\n', 'src/b/Quat.h': '#pragma once\n',
                          'src/c/Vec3.h': '#pragma once\n'})
        status, out = self.run_tool(root, '--apply')
        self.assertEqual(status, 1)
        self.assertIn('refuse: src/a/Quat.h: QUAT_H is also the guard of src/b/Quat.h', out)
        self.assertEqual((root / 'src/a/Quat.h').read_bytes(), b'#pragma once\n')
        self.assertEqual((root / 'src/c/Vec3.h').read_bytes(), b'#ifndef VEC3_H\n#define VEC3_H\n\n#endif\n')


if __name__ == '__main__':
    unittest.main()
