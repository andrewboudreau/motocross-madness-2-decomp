"""Validation units for the FollowCamera bodies in src/reconstructed/FollowCamera.cpp.

The native behaviour tests link one FollowCam.cpp function at a time. Each
unit is the canonical file's includes, the file-scope declarations that
function uses (sliced from the canonical file, never copied), and the
definition itself. The file is named FollowCamera.cpp, like the unit the game
build compiles, so its __FILE__ literal ends the same way.
"""
from pathlib import Path

from tools.unit_source import definition_at, function_definition, source_lines, standalone_source

ROOT = Path(__file__).resolve().parents[1]
UNIT = ROOT / 'src/reconstructed/FollowCamera.cpp'
UNIT_NAME = 'FollowCamera.cpp'


def preludes():
    text = UNIT.read_text(encoding='latin-1')
    statics = source_lines(text, 'static Vector3 kVec3Zero', 'static Vector3 kVec3ZAxis')
    operators = ''.join(function_definition(text, name) + '\n\n'
                        for name in ('operator*=', 'operator+', 'operator-=', 'operator-'))
    controls = '\n\n'.join([function_definition(text, 'FollowCameraTurn'),
                            function_definition(text, 'FollowCameraTilt'),
                            source_lines(text, '#define FOLLOWCAMERA_CONTROLS()', '#define FOLLOWCAMERA_KEY('),
                            function_definition(text, 'FollowCameraTurnBack'),
                            function_definition(text, 'FollowCameraTiltBack')])
    loader = (source_lines(text, 'Vec3 CrossProductCall(') +
              source_lines(text, 'Vec3 Vec3Normalize(const Vec3&);') +
              definition_at(text, 'inline Vec3 FollowCameraCross('))
    return {
        'FollowCamera::FollowCamera': statics,
        'FollowCamera::ProcessCameraInput': operators + controls,
        'FollowCamera::LoadCameraFile': loader,
        'FollowCamera::Tick': statics + operators,
    }


def write_unit(directory, qualified):
    """Write the validation unit for ``qualified`` into ``directory``; return its path."""
    path = Path(directory) / UNIT_NAME
    path.write_text(standalone_source(UNIT, [qualified], preludes()[qualified]), encoding='latin-1')
    return path
