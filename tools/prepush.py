#!/usr/bin/env python3
"""Run the pre-push checks in order, stopping at the first failure.

usage:
  PYTHONPATH=. python tools/prepush.py [--from STEP] [--verbose]
  PYTHONPATH=. python tools/prepush.py --list
  make prepush

The steps (docs/HANDOFF.md, "Pre-push routine"):

  static-check  tools/static_check.py, which includes the style ratchet (tools/style_lint.py),
                the doc ratchet (tools/doc_lint.py) and tools/function_registry.py --check
  progress      tools/decompilation_progress.py --check
  build         tools/build_game.py -j 3; passes when it prints "Linked"       needs VC6_ROOT
  census        tools/linked_accuracy.py --retail $MCM2_EXE --strict: the strict linked
                census of that build, written to work/linked-accuracy/      needs VC6_ROOT, MCM2_EXE
  registry      tools/function_registry.py --check-census on that census: the registry's
                measured fields equal it, and no diagnosis contradicts its
                measured shapes                                              needs VC6_ROOT, MCM2_EXE
  audit         tools/audit_bindings.py --retail $MCM2_EXE --vc6-root $VC6_ROOT;
                passes with 0 findings                                         needs VC6_ROOT, MCM2_EXE
  sentinels     tools/sentinels.py                                             needs VC6_ROOT, MCM2_EXE
  tests         python -m unittest discover -s tests with VC6_ROOT and MCM2_EXE
                removed from the environment, as CI runs it

Each step runs from the repository root with PYTHONPATH set and prints one
PASS, FAIL or SKIP line. A step whose private inputs are unset is skipped, not
failed. When a step fails, the end of its output is printed and the later
steps do not run. Exit 0 when every step passed or was skipped, 1 when one
failed, 2 for a usage error.
"""
from __future__ import annotations

import argparse
import os
import re
import subprocess
import sys
import time
from dataclasses import dataclass
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
PRIVATE = ('VC6_ROOT', 'MCM2_EXE')
CENSUS = 'work/linked-accuracy/report.json'      # where tools/linked_accuracy.py writes by default


@dataclass(frozen=True)
class Step:
    name: str
    args: tuple[str, ...]          # after the Python interpreter; $NAME is taken from the environment
    needs: tuple[str, ...] = ()    # variables that must be set, else the step is skipped
    expect: str = ''               # a line the output must contain (regex, multiline)
    summary: str = ''              # the output lines quoted on the PASS line (regex); default: the last
    unset: tuple[str, ...] = ()    # variables removed from the step's environment


STEPS = (
    Step('static-check', ('tools/static_check.py',), summary=r'^static-check: .*'),
    Step('progress', ('tools/decompilation_progress.py', '--check')),
    Step('build', ('tools/build_game.py', '-j', '3'), needs=('VC6_ROOT',),
         expect=r'^Linked ', summary=r'^Linked .*'),
    # The census scores the build just linked (the newest), so it needs VC6_ROOT too.
    Step('census', ('tools/linked_accuracy.py', '--retail', '$MCM2_EXE', '--strict'), needs=PRIVATE,
         expect=r'^\d+ bound retail functions, ', summary=r'^\d+ bound retail functions, .*'),
    Step('registry', ('tools/function_registry.py', '--check-census', CENSUS), needs=PRIVATE,
         summary=r'^function-registry: .*'),
    Step('audit', ('tools/audit_bindings.py', '--retail', '$MCM2_EXE', '--vc6-root', '$VC6_ROOT'),
         needs=PRIVATE, expect=r'^\d+ files, \d+ bindings, 0 findings\.',
         summary=r'^\d+ files, \d+ bindings, \d+ findings\.'),
    Step('sentinels', ('tools/sentinels.py',), needs=PRIVATE, summary=r'^\d+ sentinels, .*'),
    Step('tests', ('-m', 'unittest', 'discover', '-s', 'tests'), unset=PRIVATE,
         summary=r'^(?:Ran \d+ tests? .*|OK\b.*|FAILED\b.*)'),
)
NAMES = tuple(step.name for step in STEPS)


@dataclass
class Outcome:
    status: str         # PASS, FAIL or SKIP
    detail: str = ''
    output: str = ''
    seconds: float = 0.0


def command(step: Step, env: dict[str, str]) -> list[str]:
    """The step's command line, with $NAME arguments replaced from `env`."""
    return [sys.executable] + [env.get(arg[1:], '') if arg.startswith('$') else arg
                               for arg in step.args]


def rerun_line(step: Step) -> str:
    """The shell line that runs the step by hand from the repository root."""
    words = ['PYTHONPATH=.']
    if step.unset:
        words.append('env ' + ' '.join(f'-u {name}' for name in step.unset))
    words.append('python')
    words += [f'"{arg}"' if arg.startswith('$') else arg for arg in step.args]
    return ' '.join(words)


def environment(step: Step, base: dict[str, str]) -> dict[str, str]:
    """The step's environment: `base` with PYTHONPATH led by the root and `unset` removed."""
    env = {key: value for key, value in base.items() if key not in step.unset}
    env['PYTHONPATH'] = os.pathsep.join(p for p in (str(ROOT), base.get('PYTHONPATH', '')) if p)
    env['PYTHONIOENCODING'] = 'utf-8'
    return env


def run_command(argv: list[str], env: dict[str, str], echo) -> tuple[int, str]:
    """Run a command from the root; (exit status, merged stdout and stderr), each line echoed."""
    lines = []
    with subprocess.Popen(argv, cwd=ROOT, env=env, stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                          text=True, encoding='utf-8', errors='replace') as proc:
        for line in proc.stdout:
            lines.append(line)
            echo(line)
    return proc.returncode, ''.join(lines)


def judge(step: Step, code: int, output: str, seconds: float) -> Outcome:
    """PASS or FAIL from the exit status and the step's expected line; the detail quotes
    the step's summary lines (on a pass without them, the last line of output)."""
    quoted = [m.group(0).strip() for m in re.finditer(step.summary, output, re.M)][-2:] \
        if step.summary else []
    if code != 0:
        return Outcome('FAIL', '; '.join([f'exit {code}'] + quoted), output, seconds)
    if step.expect and not re.search(step.expect, output, re.M):
        return Outcome('FAIL', '; '.join([f'no line matching /{step.expect}/'] + quoted), output, seconds)
    if not quoted:
        quoted = [line.strip() for line in output.splitlines() if line.strip()][-1:]
    return Outcome('PASS', '; '.join(quoted), output, seconds)


def run_step(step: Step, base_env: dict[str, str], runner) -> Outcome:
    missing = [name for name in step.needs if not base_env.get(name)]
    if missing:
        return Outcome('SKIP', ' and '.join(missing) + (' is' if len(missing) == 1 else ' are') + ' not set')
    env = environment(step, base_env)
    started = time.monotonic()
    code, output = runner(command(step, env), env)
    return judge(step, code, output, time.monotonic() - started)


def run(steps, base_env: dict[str, str], runner, out=print, tail: int = 40) -> int:
    """Run `steps` in order, printing a line per step; stop at the first failure, after
    the last `tail` lines of its output."""
    tally = {'PASS': 0, 'SKIP': 0}
    for step in steps:
        outcome = run_step(step, base_env, runner)
        timing = f' ({outcome.seconds:.1f}s)' if outcome.status != 'SKIP' else ''
        if outcome.status == 'FAIL':
            lines = outcome.output.rstrip('\n').split('\n') if outcome.output and tail > 0 else []
            for line in lines[-tail:]:
                out(f'  | {line}')
            out(f'FAIL  {step.name:<13}{timing} {outcome.detail}')
            out(f'prepush: FAIL at {step.name} ({tally["PASS"]} passed, {tally["SKIP"]} skipped before it);'
                f' rerun: {rerun_line(step)}')
            return 1
        tally[outcome.status] += 1
        out(f'{outcome.status}  {step.name:<13}{timing} {outcome.detail}'.rstrip())
    out(f'prepush: PASS ({tally["PASS"]} passed, {tally["SKIP"]} skipped)')
    return 0


def describe(step: Step) -> str:
    notes = []
    if step.needs:
        notes.append('needs ' + ', '.join(step.needs))
    if step.expect:
        notes.append(f'expects /{step.expect}/')
    return f'{step.name:<13} {rerun_line(step)}' + (f'   [{"; ".join(notes)}]' if notes else '')


def main(argv=None) -> int:
    ap = argparse.ArgumentParser(description=__doc__.split('\n')[0],
                                 formatter_class=argparse.RawDescriptionHelpFormatter, epilog=__doc__)
    ap.add_argument('--list', action='store_true', help='print the steps and exit')
    ap.add_argument('--from', dest='start', choices=NAMES, metavar='STEP',
                    help='start at STEP (one of: %s)' % ', '.join(NAMES))
    ap.add_argument('--verbose', '-v', action='store_true', help="stream each step's output")
    args = ap.parse_args(argv)
    if args.list:
        for step in STEPS:
            print(describe(step))
        return 0
    if hasattr(sys.stdout, 'reconfigure'):
        sys.stdout.reconfigure(errors='replace')
    steps = STEPS[NAMES.index(args.start):] if args.start else STEPS
    echo = (lambda line: print(line, end='', flush=True)) if args.verbose else (lambda line: None)

    def runner(argv_, env):
        return run_command(argv_, env, echo)

    return run(steps, dict(os.environ), runner, out=lambda line: print(line, flush=True),
               tail=0 if args.verbose else 40)


if __name__ == '__main__':
    sys.exit(main())
