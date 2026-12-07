"""Validation units for single bodies of src/krusty2/TrackOverlay.cpp.

The native behaviour tests link one TrackOverlay.cpp function at a time. Each
unit is the canonical file's includes, the file-scope declarations that
function uses (sliced from the canonical file, never copied), and the
definition itself. The file is named TrackOverlay.cpp, like the unit the game
build compiles, so its __FILE__ literal ends the same way.
"""
from pathlib import Path

from tools.unit_source import source_lines, standalone_source

ROOT = Path(__file__).resolve().parents[1]
UNIT = ROOT / 'src/krusty2/TrackOverlay.cpp'
UNIT_NAME = 'TrackOverlay.cpp'


def preludes():
    text = UNIT.read_text(encoding='latin-1')
    # The unit's GDI32/USER32 imports and LogFont (the wingdi.h and winuser.h
    # values come with the unit's SdkCompat.h include).
    imports = source_lines(text, 'extern "C" __declspec(dllimport) void* __stdcall CreateFontA(',
                           'extern "C" __declspec(dllimport) void* __stdcall CreatePen(')
    flag = source_lines(text, 'int s_UnknownGlobal68a444;')
    return {
        'StatsOverlay::DrawStandings': imports,
        'ChatOverlay::DrawNameTag': imports + flag,
    }


def write_unit(directory, qualified):
    """Write the validation unit for ``qualified`` into ``directory``; return its path."""
    Path(directory).mkdir(parents=True, exist_ok=True)
    path = Path(directory) / UNIT_NAME
    path.write_text(standalone_source(UNIT, [qualified], preludes()[qualified]), encoding='latin-1')
    return path
