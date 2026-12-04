"""Writes a perfect Scotland Yard game (beginner rules + tickets) for util/scotlandyard_tickets_replay.py.

Reads tables saved by solvers/k_cops_scotlandyard_beginner_tickets.cpp (SYB_SAVE), so it needs almost no
memory or time, even for 4 cops.

    python util/scotlandyard_tickets_extractor.py COP_TABLES [ROBBER_TABLES] OUTPUT.json

With COP_TABLES alone (any WIN, e.g. the full game's tables) the cops' win is guaranteed, but the game is
not perfect: the tables don't say how fast a win is. The robber then plays the option that leaves the cops
the fewest winning replies, and the cops close in on him.

With both, the game is perfect.
"Perfect" means the cops capture as early as they can guarantee, and the robber delays that as long as
he can. That takes the tables of two deadlines: R, the earliest round by which the cops can guarantee a
capture (COP_TABLES, a WIN), and R-1 (ROBBER_TABLES, a LOSS). Solve with SYB_DEADLINE=1, 2, .. until the
first WIN. The cops then always keep a capture by round R guaranteed, and the robber always avoids one by
round R-1, so the capture happens in round R. Both are checked at every step.

In a hidden move the robber picks his station knowing which move the cops will make (their strategy is
fixed), so he is never lucky, only well informed. Ties: the robber saves his tickets, then stays far from
the cops; the cops end close to where he can be.
"""

import argparse
import json
from collections import deque
from math import comb
from pathlib import Path

from test_k_cops_scotlandyard_beginner import cop_moves, load_graph

ROOT = Path(__file__).resolve().parent.parent


class Tables:
    """The saved tables of one deadline. Stations are 0-based; station sets are bit masks."""

    def __init__(self, folder):
        self.folder = Path(folder)
        self.info = dict(line.split(' ', 1) for line in (self.folder / 'info.txt').read_text().splitlines() if ' ' in line)
        self.deadline = int(self.info.get('deadline', self.info['rounds']))
        self.files, self.cache = {}, {}

    def win(self, t, cops, d, b):
        """Robber stations from which the cops (about to face round t) capture by the deadline."""
        if t > self.deadline:
            return 0
        key = (t, cops, d, b)
        if key not in self.cache:
            if t not in self.files:
                self.files[t] = open(self.folder / f'round_{t}.bin', 'rb', buffering=0)
            rank = sum(comb(c, i + 1) for i, c in enumerate(sorted(cops)))
            table = d * (int(self.info['blackTickets']) + 1) + b
            self.files[t].seek((table * int(self.info['copSets']) + rank) * 25)
            self.cache[key] = int.from_bytes(self.files[t].read(25), 'little')
        return self.cache[key]

    def covered(self, cops, option):
        """Robber stations that lose if the cops answer this option by moving to these stations."""
        if option['next'] - 1 > self.deadline:
            return 0   # the cops' move itself comes too late
        return mask(cops) | self.win(option['next'], cops, option['doubleLeft'], option['blackLeft'])


def mask(stations):
    return sum(1 << s for s in stations)


def distances(nbrs):
    dist = []
    for s in range(len(nbrs)):
        row, queue = {s: 0}, deque([s])
        while queue:
            u = queue.popleft()
            for v in nbrs[u]:
                if v not in row:
                    row[v] = row[u] + 1
                    queue.append(v)
        dist.append(row)
    return dist


def robber_options(nbrs, cops, r, t, d, b, rounds, hidden):
    """Everything the robber can do, grouped by what the cops see. 'ends' maps each station he may end on
    to a path there."""
    free = lambda s: [x for x in nbrs[s] if x not in cops]
    options = []

    def add(paths, seen, black):
        groups = {}
        for path in paths:
            # The cops see the steps that are not hidden
            groups.setdefault(tuple(x for x, s in zip(path[1:], seen) if s), {}).setdefault(path[-1], path)
        for ends in groups.values():
            options.append(dict(ends=ends, seen=seen, black=black, next=t + len(seen), blackLeft=b - sum(black),
                                doubleLeft=d - (len(seen) == 2)))

    # A black ticket on a move that is hidden anyway would be wasted
    blacks = lambda step: [False] if step in hidden else [False, True]
    for b1 in blacks(t):
        if b1 <= b:
            add([(r, x) for x in free(r)], [t not in hidden and not b1], [b1])
    if d > 0 and t < rounds:
        for b1 in blacks(t):
            for b2 in blacks(t + 1):
                if b1 + b2 <= b:
                    add([(r, x, y) for x in free(r) for y in free(x)],
                        [t not in hidden and not b1, t + 1 not in hidden and not b2], [b1, b2])
    return options


def play(cop_tables, robber_tables, nbrs):
    info = cop_tables.info
    rounds, hidden = int(info['rounds']), {int(t) for t in info.get('hiddenRounds', '').split()}
    cops = tuple(int(s) - 1 for s in info['copStart'].strip('{}').split(','))
    r, t = int(info['robberStart']) - 1, 1
    d, b = int(info['doubleTickets']), int(info['blackTickets'])
    dist = distances(nbrs)
    nearest = lambda x, group: min(dist[c][x] for c in group)
    one_based = lambda stations: [s + 1 for s in stations]

    assert cop_tables.win(1, cops, d, b) >> r & 1, 'COP_TABLES must be a WIN'
    assert not robber_tables or not robber_tables.win(1, cops, d, b) >> r & 1, 'ROBBER_TABLES must be a LOSS'
    escaped = lambda option, m: mask(option['ends']) & ~(robber_tables.covered(m, option) if robber_tables else 0)

    steps = []
    while True:
        options = robber_options(nbrs, cops, r, t, d, b, rounds, hidden)
        if not options:
            steps.append(dict(type='stuck', round=t, robber=r + 1))
            return steps, 'cops win: the robber cannot move'
        moves = [tuple(sorted(m)) for m in cop_moves(cops, nbrs)]

        # The cops: a move that keeps the capture guaranteed wherever he is
        def answer(o):
            good = [m for m in moves if not mask(o['ends']) & ~cop_tables.covered(m, o)]
            assert good, f'the cops cannot guarantee the capture in round {t}'
            caught = lambda m: len(o['ends']) == 1 and next(iter(o['ends'])) in m
            return len(good), min(good, key=lambda m: (not caught(m), sum(min(dist[c][x] for x in o['ends']) for c in m), m))

        saved = lambda o: -(len(o['seen']) == 2) - sum(o['black'])   # fewest tickets spent
        far = lambda o: max(nearest(x, cops) for x in o['ends'])
        if robber_tables:
            # The robber: an option for which every cop move leaves him a way to avoid the earlier deadline
            options = [o for o in options if all(escaped(o, m) for m in moves)]
            assert options, f'the robber cannot hold out until round {cop_tables.deadline}'
            o = max(options, key=lambda o: (saved(o), far(o)))
            reply = answer(o)[1]
        else:
            # The robber: not caught at once if he can help it, then the fewest winning replies
            answers = [(o, *answer(o)) for o in options]
            o, _, reply = max(answers, key=lambda a: (any(x not in a[2] for x in a[0]['ends']), -a[1], saved(a[0]), far(a[0])))

        x = max((x for x in o['ends'] if escaped(o, reply) >> x & 1), key=lambda x: (x not in reply, nearest(x, reply)))
        steps.append(dict(type='robber', rounds=list(range(t, o['next'])), path=one_based(o['ends'][x]),
                          hidden=[not s for s in o['seen']], black=o['black'], doubleMove=len(o['seen']) == 2,
                          doubleLeft=o['doubleLeft'], blackLeft=o['blackLeft'],
                          cloud=None if o['seen'][-1] else one_based(sorted(o['ends']))))
        steps.append(dict(type='cops', round=o['next'] - 1, to=one_based(reply), blind=not o['seen'][-1],
                          capture=x in reply, **{'from': one_based(cops)}))
        cops, r, t, d, b = reply, x, o['next'], o['doubleLeft'], o['blackLeft']
        if r in cops:
            return steps, f'cops capture the robber in round {t - 1}'


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('cop_tables', type=Path)
    parser.add_argument('robber_tables', type=Path, nargs='?')
    parser.add_argument('output', type=Path)
    args = parser.parse_args()

    cop_tables, robber_tables = Tables(args.cop_tables), args.robber_tables and Tables(args.robber_tables)
    if robber_tables:
        same = lambda info: {key: value for key, value in info.items() if key != 'deadline'}
        assert same(cop_tables.info) == same(robber_tables.info), 'the two tables are of different games'
        assert cop_tables.deadline == robber_tables.deadline + 1, 'the deadlines must be one round apart'

    info = cop_tables.info
    steps, result = play(cop_tables, robber_tables, load_graph(ROOT / 'assets/matrices' / f"{info['graph']}.txt"))
    trace = dict(graph=info['graph'], rounds=int(info['rounds']),
                 hiddenRounds=[int(t) for t in info.get('hiddenRounds', '').split()],
                 doubleTickets=int(info['doubleTickets']), blackTickets=int(info['blackTickets']),
                 copStart=[int(s) for s in info['copStart'].strip('{}').split(',')], robberStart=int(info['robberStart']),
                 captureDeadline=cop_tables.deadline, result=result, steps=steps)
    body = ',\n    '.join(json.dumps(step) for step in trace.pop('steps'))
    head = ',\n  '.join(f'{json.dumps(key)}: {json.dumps(value)}' for key, value in trace.items())
    args.output.write_text('{\n  ' + head + ',\n  "steps": [\n    ' + body + '\n  ]\n}\n')

    for s in steps:
        print(s)
    print(f'{result}. Written to {args.output}')


if __name__ == '__main__':
    main()
