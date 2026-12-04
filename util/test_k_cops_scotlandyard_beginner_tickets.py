"""Correctness tests for build/bin/k_cops_scotlandyard_beginner_tickets.exe.

Compares the solver's verdict with an independent brute-force reference written straight from the
rules: the beginner rules (docs/beginner_rules/beginner_rules_brief.md) plus the double-move and black
tickets as described at the top of solvers/k_cops_scotlandyard_beginner_tickets.cpp.

The reference shares no method with the solver. It plays the game forward by plain recursion, lets
the robber play a black ticket on any move (even one that is hidden anyway), and models what the
cops know directly: every robber choice produces an observation (which tickets he played, and every
station he was seen on), and the cops must answer each observation with one move that works for
every final robber station consistent with it.

    python util/test_k_cops_scotlandyard_beginner_tickets.py [--exe PATH] [--random N] [--board N]
"""

import argparse
import functools
import os
import random
import re
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(Path(__file__).resolve().parent))

from test_k_cops_scotlandyard_beginner import cop_moves, load_graph, random_graph, write_graph  # noqa: E402


# ------------------------------------------------------------------------------------------------
# Reference solver
# ------------------------------------------------------------------------------------------------

def reference_verdict(nbrs, cops, robber, rounds, hidden, doubles, blacks, deadline):
    """True iff the cops can force a capture by the deadline round. Stations are 0-based here."""

    @functools.lru_cache(maxsize=None)
    def moves(c):
        return tuple(cop_moves(tuple(sorted(c)), nbrs))

    @functools.lru_cache(maxsize=None)
    def win(t, c, r, d, b):
        if t > deadline:
            return False                           # too late, no capture
        steps = [x for x in nbrs[r] if x not in c]
        if not steps:
            return True                            # robber has no free station

        # observation -> (next round, doubles left, blacks left, possible robber stations)
        groups = {}

        def add(obs, nt, nd, nb, x):
            groups.setdefault(obs, (nt, nd, nb, set()))[3].add(x)

        # Single move, optionally on a black ticket
        for black in range(min(b, 1) + 1):
            seen = t not in hidden and not black
            for x in steps:
                add(('single', black, x if seen else None), t + 1, d, b - black, x)

        # Double move: rounds t and t+1, the cops are frozen on c in between
        if d >= 1 and t + 1 <= rounds:
            for b1 in range(2):
                for b2 in range(2):
                    if b1 + b2 > b:
                        continue
                    seen1 = t not in hidden and not b1
                    seen2 = (t + 1) not in hidden and not b2
                    for x1 in steps:
                        for x2 in nbrs[x1]:
                            if x2 in c:
                                continue
                            obs = ('double', b1, b2, x1 if seen1 else None, x2 if seen2 else None)
                            add(obs, t + 2, d - 1, b - b1 - b2, x2)

        ms = moves(c)                              # empty -> the cops lose (any() of nothing)
        # The cops' reply happens in round nt - 1
        return all(nt - 1 <= deadline and any(all(x in m or win(nt, m, x, nd, nb) for x in xs) for m in ms)
                   for nt, nd, nb, xs in groups.values())

    return win(1, frozenset(cops), robber, doubles, blacks)


# ------------------------------------------------------------------------------------------------
# Running the solver
# ------------------------------------------------------------------------------------------------

def solver_env(threads):
    env = {k: v for k, v in os.environ.items() if not k.startswith('SYB_')}
    if os.name == 'nt':
        for d in (r'C:\msys64\ucrt64\bin', r'C:\msys64\mingw64\bin'):
            if Path(d).exists():
                env['PATH'] = d + os.pathsep + env.get('PATH', '')
    env['SYB_THREADS'] = str(threads)
    return env


def run_solver(exe, graph_file, cops, robber, rounds, hidden, doubles, blacks, deadline, threads, workdir, save=None):
    env = solver_env(threads)
    env['SYB_COPS'] = ','.join(str(c + 1) for c in cops)          # solver uses 1-based stations
    env['SYB_ROBBER'] = str(robber + 1)
    env['SYB_ROUNDS'] = str(rounds)
    env['SYB_HIDDEN'] = ','.join(str(h) for h in sorted(hidden)) or 'none'
    env['SYB_DOUBLE'] = str(doubles)
    env['SYB_BLACK'] = str(blacks)
    env['SYB_DEADLINE'] = str(deadline)
    if save:
        env['SYB_SAVE'] = str(save)
    proc = subprocess.run([str(exe), str(graph_file), str(len(cops))], capture_output=True, text=True,
                          env=env, cwd=workdir, timeout=600)
    m = re.search(r'RESULT: (WIN|LOSS)', proc.stdout)
    if not m:
        raise RuntimeError(f'solver failed:\n{proc.stdout}\n{proc.stderr}')
    return m.group(1) == 'WIN'


# ------------------------------------------------------------------------------------------------

def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('--exe', type=Path, default=ROOT / 'build/bin/k_cops_scotlandyard_beginner_tickets.exe')
    parser.add_argument('--random', type=int, default=400, help='random small-graph games')
    parser.add_argument('--board', type=int, default=30, help='short games on the real board')
    parser.add_argument('--seed', type=int, default=1)
    args = parser.parse_args()

    exe = args.exe.resolve()
    assert exe.exists(), f'build first: {exe}'
    rng = random.Random(args.seed)
    failures, counts = 0, {True: 0, False: 0}

    with tempfile.TemporaryDirectory() as tmp:
        tmp = Path(tmp)

        def check(label, graph_file, nbrs, cops, robber, rounds, hidden, doubles, blacks, resume=False):
            nonlocal failures
            deadline = rng.choice([rounds, rng.randint(1, rounds)])
            args = (graph_file, cops, robber, rounds, hidden, doubles, blacks, deadline, rng.randint(1, 4), tmp)
            expected = reference_verdict(nbrs, tuple(cops), robber, rounds, frozenset(hidden), doubles, blacks, deadline)
            if resume:
                # Save the tables, lose the last rounds solved, and continue from the rest
                save = tmp / f'save{sum(counts.values())}'
                run_solver(exe, *args, save=save)
                for t in range(1, rng.randint(1, deadline) + 1):
                    (save / f'round_{t}.bin').unlink()
                got = run_solver(exe, *args, save=save)
            else:
                got = run_solver(exe, *args)
            counts[expected] += 1
            if got != expected:
                failures += 1
                print(f'MISMATCH {label}: cops={[c + 1 for c in cops]} robber={robber + 1} rounds={rounds} '
                      f'hidden={sorted(hidden)} double={doubles} black={blacks} deadline={deadline} resume={resume} '
                      f'expected={"WIN" if expected else "LOSS"} got={"WIN" if got else "LOSS"}')

        # 1. Random small graphs, random rules and ticket counts
        for i in range(args.random):
            n = rng.randint(4, 10)
            k = rng.randint(1, min(4, n - 2))
            graph_file = tmp / f'g{i}.txt'
            write_graph(graph_file, n, random_graph(rng, n))
            nbrs = load_graph(graph_file)
            stations = rng.sample(range(n), k + 1)
            rounds = rng.randint(1, 7)
            hidden = {t for t in range(1, rounds + 1) if rng.random() < 0.3}
            doubles, blacks = rng.randint(0, 2), rng.randint(0, 2)
            check(f'random #{i} (n={n}, k={k})', graph_file, nbrs, stations[:k], stations[k], rounds, hidden,
                  doubles, blacks, resume=i % 2 == 1)

        # 2. Short games on the real beginner board
        board = ROOT / 'assets/matrices/scotlandyard-beginner.txt'
        nbrs = load_graph(board)
        for i in range(args.board):
            k = rng.randint(1, 3)
            stations = rng.sample(range(len(nbrs)), k + 1)
            rounds = rng.randint(1, 2 if k == 3 else 3)
            hidden = {t for t in range(1, rounds + 1) if rng.random() < 0.4}
            doubles, blacks = rng.randint(0, 1), rng.randint(0, 1)
            check(f'board #{i} (k={k})', board, nbrs, stations[:k], stations[k], rounds, hidden, doubles, blacks)

    total = counts[True] + counts[False]
    print(f'{total - failures}/{total} agree ({counts[True]} cop wins, {counts[False]} robber wins in the reference)')
    sys.exit(1 if failures else 0)


if __name__ == '__main__':
    main()
