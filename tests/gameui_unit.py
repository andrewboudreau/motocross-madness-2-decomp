"""Validation units for single GameUi near misses in src/reconstructed/gameui.cpp.

The native behaviour tests link one gameui.cpp function at a time against
retail helpers. Each unit is the canonical file's header includes (not the
UIDialogTick.cpp body it includes further down) and the definitions under
test, taken from the canonical file (tools/unit_source.py), never copied.
"""
from pathlib import Path

from tools.unit_source import function_definition, include_lines

ROOT = Path(__file__).resolve().parents[1]
UNIT = ROOT / 'src/reconstructed/gameui.cpp'
BINDINGS = ROOT / 'src/reconstructed/gameui.bindings.json'


def candidate_source(*qualified):
    text = UNIT.read_text(encoding='latin-1')
    headers = [line for line in include_lines(UNIT) if not line.endswith('.cpp"')]
    return '\n'.join(headers + [function_definition(text, name) for name in qualified]) + '\n'


def write_candidate(path, *qualified):
    path = Path(path)
    path.write_text(candidate_source(*qualified), encoding='latin-1')
    return path
