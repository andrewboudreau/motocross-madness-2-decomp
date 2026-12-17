"""The calibration cases: config/calibration_cases.json.

Each case names a source, its bindings, the symbol to find in the source's
object and the retail extent it must match (``target_va``, ``target_size``),
with a ``reason`` and optional ``includes``. tools/run_calibration.py compiles
and compares them; the census, the audits and the unit manifest read them
through ``load_cases``.
"""
from __future__ import annotations

import json
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
CASES_PATH = 'config/calibration_cases.json'
KEYS = ('name', 'source', 'bindings', 'symbol', 'target_va', 'target_size', 'includes', 'reason')


def _no_duplicate_keys(pairs):
    keys = [k for k, _ in pairs]
    dup = sorted({k for k in keys if keys.count(k) > 1})
    if dup:
        raise ValueError('calibration case repeats key(s): %s' % ', '.join(dup))
    return dict(pairs)


def load_cases(root: Path = ROOT) -> list[dict]:
    """Every case, in file order; [] when the file is missing."""
    path = Path(root) / CASES_PATH
    if not path.is_file():
        return []
    cases = json.loads(path.read_text(encoding='utf-8'), object_pairs_hook=_no_duplicate_keys)
    if not isinstance(cases, list) or not all(isinstance(c, dict) for c in cases):
        raise ValueError(f'{CASES_PATH} must be a list of objects')
    return cases


def dump_cases(cases: list[dict]) -> str:
    """The file's text: one object per case, keys in KEYS order, then any others."""
    ordered = [{**{k: c[k] for k in KEYS if k in c}, **{k: v for k, v in c.items() if k not in KEYS}}
               for c in cases]
    return json.dumps(ordered, indent=2, ensure_ascii=False) + '\n'
