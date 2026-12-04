"""Step-by-step replay of a perfect Scotland Yard game (beginner rules + double-move and black tickets).

Reads a trace written by util/scotlandyard_tickets_extractor.py (any tickets) or by
solvers/k_cops_scotlandyard_beginner_tickets.cpp (SYB_TRACE=..., no black tickets) and shows it one move at a time: the robber's move, then the cops' move (all cops at once), and so on. Arrows show
every move. Hidden moves are drawn dashed, the robber turns into a "?" marker, and every station the
cops think he could be on is ringed.

    python util/scotlandyard_tickets_replay.py [trace.json] [--save DIR] [--gif FILE]

Controls: Next / Previous buttons, or the arrow keys. --save writes one PNG per step; --gif writes an
animation. Both skip the interactive window.

Make a trace with (from the repo root):
    SYB_DOUBLE=1 SYB_BLACK=0 SYB_TRACE=assets/cached_solutions/scotlandyard-beginner_3cops_double_perfect_game.json \
        build/bin/k_cops_scotlandyard_beginner_tickets.exe assets/matrices/scotlandyard-beginner.txt 3
"""

import argparse
import json
import sys
from pathlib import Path

import matplotlib.pyplot as plt
from matplotlib.collections import LineCollection
from matplotlib.patches import Circle, FancyArrowPatch, Rectangle
from matplotlib.widgets import Button

ROOT = Path(__file__).resolve().parent.parent
DEFAULT_TRACE = ROOT / 'assets/cached_solutions/scotlandyard-beginner_4cops_double_black_perfect_game.json'

# Colours match the capstone deck
BG = '#1C1D24'
TAXI = '#F2B705'
BUS = '#2E9E52'
NODE = '#F1F2F6'
COP = '#2F6FD6'
ROBBER = '#E0313E'
TEXT = '#F1F2F6'
MUTED = '#8A8FA3'
PANEL = '#2A2C36'

# Sizes in board pixels (the units of assets/positions/scotlandyard.txt)
PIECE_RADIUS = 14
ORIGIN_RADIUS = 11


# ------------------------------------------------------------------------------------------------
# Loading
# ------------------------------------------------------------------------------------------------

def load_matrix_edges(path):
    rows = [line.strip() for line in path.read_text().splitlines() if line.strip() and not line.startswith('-')]
    return {(u, v) for u, row in enumerate(rows) for v, ch in enumerate(row) if ch == '1' and u < v}


def load_positions(path):
    pos = []
    for line in path.read_text().splitlines():
        parts = line.strip().split(',')
        if len(parts) >= 2:
            pos.append((float(parts[0]), float(parts[1])))
    return pos


def build_frames(trace):
    """One frame per robber move and per cops' move, plus the start."""
    cops, robber = list(trace['copStart']), trace['robberStart']
    double_left, black_left = trace['doubleTickets'], trace['blackTickets']
    frames = [dict(kind='start', cops=cops, robber=robber, double_left=double_left, rounds=[])]
    frames[0]['black_left'] = black_left
    last_cloud = None

    for step in trace['steps']:
        if step['type'] == 'robber':
            double_left, black_left = step['doubleLeft'], step.get('blackLeft', black_left)
            last_cloud = step['cloud']
            frames.append(dict(kind='robber', cops=cops, robber=step['path'][-1], path=step['path'],
                               hidden=step['hidden'], double=step['doubleMove'], cloud=step['cloud'],
                               black=step.get('black', [False] * len(step['hidden'])),
                               rounds=step['rounds'], double_left=double_left))
            robber = step['path'][-1]
        elif step['type'] == 'cops':
            frames.append(dict(kind='cops', cops=step['to'], before=step['from'], robber=robber,
                               blind=step['blind'], capture=step['capture'],
                               cloud=last_cloud if step['blind'] else None,
                               rounds=[step['round']], double_left=double_left))
            cops = step['to']
        elif step['type'] == 'stuck':
            frames.append(dict(kind='stuck', cops=cops, robber=robber, rounds=[step['round']], double_left=double_left))
        frames[-1]['black_left'] = black_left
    return frames


def check_trace(trace, edges):
    """Every move must follow an edge of the beginner board, and cops never share a station."""
    adjacent = lambda a, b: (min(a, b) - 1, max(a, b) - 1) in edges
    for step in trace['steps']:
        if step['type'] == 'robber':
            for a, b in zip(step['path'], step['path'][1:]):
                assert adjacent(a, b), f'robber move {a}->{b} is not an edge'
        elif step['type'] == 'cops':
            assert len(set(step['to'])) == len(step['to']), f'cops share a station: {step["to"]}'
            # Some assignment of cops to destinations must follow edges
            frm, to = step['from'], step['to']
            from itertools import permutations
            assert any(all(adjacent(a, b) for a, b in zip(frm, p)) for p in permutations(to)), \
                f'cop move {frm}->{to} does not follow edges'


def pair_cop_moves(frm, to, edges):
    """Which cop went where (any assignment along edges), for drawing arrows."""
    from itertools import permutations
    adjacent = lambda a, b: (min(a, b) - 1, max(a, b) - 1) in edges
    for p in permutations(to):
        if all(adjacent(a, b) for a, b in zip(frm, p)):
            return list(zip(frm, p))
    return list(zip(frm, to))


# ------------------------------------------------------------------------------------------------
# Drawing
# ------------------------------------------------------------------------------------------------

class Replay:

    def __init__(self, trace, frames, pos, taxi, bus):
        self.trace, self.frames, self.pos = trace, frames, pos
        self.edges = taxi | bus
        self.index = 0
        self.dynamic = []

        self.fig = plt.figure(figsize=(14, 10.5), facecolor=BG)
        self.ax = self.fig.add_axes([0.01, 0.17, 0.98, 0.70])
        self.strip = self.fig.add_axes([0.08, 0.085, 0.84, 0.045])
        self.title = self.fig.text(0.03, 0.955, '', color=TEXT, fontsize=19, fontweight='bold', va='center')
        self.subtitle = self.fig.text(0.03, 0.912, '', color=MUTED, fontsize=13, va='center')
        self.status = self.fig.text(0.97, 0.955, '', color=TEXT, fontsize=13, ha='right', va='center')
        self.banner = self.fig.text(0.97, 0.912, '', color=ROBBER, fontsize=13, fontweight='bold', ha='right', va='center')

        self.draw_board(taxi, bus)
        self.draw_legend()

    # ---- static board ----
    def draw_board(self, taxi, bus):
        ax, pos = self.ax, self.pos
        ax.set_facecolor(BG)
        ax.add_collection(LineCollection([(pos[u], pos[v]) for u, v in bus], colors=BUS, linewidths=1.8, zorder=1))
        ax.add_collection(LineCollection([(pos[u], pos[v]) for u, v in taxi], colors=TAXI, linewidths=0.7, zorder=2))
        xs, ys = zip(*pos)
        ax.scatter(xs, ys, s=34, c=NODE, edgecolors=BG, linewidths=0.8, zorder=3)
        ax.set_xlim(min(xs) - 30, max(xs) + 30)
        ax.set_ylim(max(ys) + 30, min(ys) - 30)   # image coordinates: y grows downwards
        ax.set_aspect('equal')
        ax.axis('off')

    def draw_legend(self):
        items = [('o', COP, 'Cop'), ('o', ROBBER, 'Robber'), ('hidden', ROBBER, 'Robber, hidden'),
                 ('ring', ROBBER, 'Where the cops think he can be')]
        x = 0.03
        for kind, colour, label in items:
            if kind == 'o':
                self.fig.patches.append(Circle((x, 0.035), 0.008, color=colour, transform=self.fig.transFigure))
            elif kind == 'hidden':
                self.fig.patches.append(Circle((x, 0.035), 0.008, facecolor=BG, edgecolor=colour, linestyle='--',
                                               linewidth=2, transform=self.fig.transFigure))
            else:
                self.fig.patches.append(Circle((x, 0.035), 0.008, facecolor=colour, alpha=0.3, edgecolor=colour,
                                               transform=self.fig.transFigure))
            self.fig.text(x + 0.015, 0.035, label, color=MUTED, fontsize=11, va='center')
            x += 0.05 + 0.0068 * len(label)
        self.fig.text(x + 0.02, 0.035, 'Taxi', color=TAXI, fontsize=11, va='center', fontweight='bold')
        self.fig.text(x + 0.06, 0.035, 'Bus', color=BUS, fontsize=11, va='center', fontweight='bold')

    # ---- per-frame pieces ----
    def add(self, artist):
        self.dynamic.append(artist)
        return artist

    def arrow(self, a, b, colour, dashed=False, label=None):
        pa, pb = self.pos[a - 1], self.pos[b - 1]
        # Run from the edge of the start ring to the edge of the destination piece (in data units, so
        # the tip touches the piece at any window size)
        dx, dy = pb[0] - pa[0], pb[1] - pa[1]
        length = max((dx * dx + dy * dy) ** 0.5, 1e-9)
        ux, uy = dx / length, dy / length
        start = (pa[0] + ux * ORIGIN_RADIUS, pa[1] + uy * ORIGIN_RADIUS)
        end = (pb[0] - ux * PIECE_RADIUS, pb[1] - uy * PIECE_RADIUS)
        self.add(self.ax.add_patch(FancyArrowPatch(
            start, end, arrowstyle='-|>', mutation_scale=17, color=colour, linewidth=2.6,
            linestyle=(0, (4, 3)) if dashed else '-', shrinkA=0, shrinkB=0,
            connectionstyle='arc3,rad=0.18', zorder=12)))
        if label:
            mx, my = (pa[0] + pb[0]) / 2, (pa[1] + pb[1]) / 2
            self.add(self.ax.text(mx, my - 18, label, color=TEXT, fontsize=11, fontweight='bold', ha='center',
                                  va='center', zorder=12,
                                  bbox=dict(boxstyle='circle,pad=0.25', fc=colour, ec='none')))

    def origin(self, station, colour):
        """Where a piece just moved from: an empty ring."""
        x, y = self.pos[station - 1]
        self.add(self.ax.add_patch(Circle((x, y), ORIGIN_RADIUS, facecolor='none', edgecolor=colour, linewidth=2,
                                          alpha=0.8, zorder=9)))

    def piece(self, station, colour, hidden=False, faded=False, mark=None):
        x, y = self.pos[station - 1]
        if hidden:
            self.add(self.ax.add_patch(Circle((x, y), PIECE_RADIUS, facecolor=BG, edgecolor=colour, linestyle='--',
                                              linewidth=2.5, zorder=10, alpha=0.9)))
            self.add(self.ax.text(x, y, '?', color=colour, fontsize=13, fontweight='bold', ha='center',
                                  va='center', zorder=11))
        else:
            self.add(self.ax.add_patch(Circle((x, y), PIECE_RADIUS, color=colour, zorder=10, alpha=0.45 if faded else 1)))
            self.add(self.ax.text(x, y, mark or str(station), color='white', fontsize=8 if not mark else 14,
                                  fontweight='bold', ha='center', va='center', zorder=11))

    def cloud(self, stations):
        for s in stations:
            x, y = self.pos[s - 1]
            self.add(self.ax.add_patch(Circle((x, y), 22, facecolor=ROBBER, alpha=0.22, edgecolor=ROBBER,
                                              linewidth=1.5, zorder=5)))

    def draw_strip(self, f):
        s = self.strip
        s.clear()
        s.set_facecolor(BG)
        s.axis('off')
        rounds = self.trace['rounds']
        hidden = set(self.trace['hiddenRounds'])
        done = max(f['rounds']) if f['rounds'] else 0
        s.set_xlim(0, rounds)
        s.set_ylim(0, 1)
        for t in range(1, rounds + 1):
            current = t in f['rounds']
            face = PANEL if t > done else '#3A3D4A'
            s.add_patch(Rectangle((t - 0.95, 0.05), 0.9, 0.9, facecolor=face,
                                  edgecolor=TEXT if current else (ROBBER if t in hidden else PANEL),
                                  linewidth=2.5 if current else 1.2, linestyle='-' if current or t not in hidden else '--'))
            s.text(t - 0.5, 0.5, f'{t}' + ('  ?' if t in hidden else ''), color=ROBBER if t in hidden else TEXT,
                   ha='center', va='center', fontsize=11, fontweight='bold' if current else 'normal')
        s.text(-0.15, 0.5, 'Round', color=MUTED, ha='right', va='center', fontsize=11)

    # ---- one frame ----
    def show(self, i):
        self.index = i
        for a in self.dynamic:
            a.remove()
        self.dynamic = []
        f = self.frames[i]
        banner = ''

        if f['kind'] == 'start':
            for c in f['cops']:
                self.piece(c, COP)
            self.piece(f['robber'], ROBBER)
            title = 'Start'
            sub = (f"Robber on {f['robber']}, cops on {', '.join(map(str, f['cops']))}. "
                   f"The robber moves first and is hidden in rounds {', '.join(map(str, self.trace['hiddenRounds']))}.")

        elif f['kind'] == 'robber':
            final_hidden = f['cloud'] is not None
            if final_hidden:
                self.cloud(f['cloud'])
            for c in f['cops']:
                self.piece(c, COP)
            path = f['path']
            self.origin(path[0], ROBBER)
            for n, (a, b) in enumerate(zip(path, path[1:])):
                self.arrow(a, b, ROBBER, dashed=f['hidden'][n], label=str(n + 1) if f['double'] else None)
            if f['double']:
                self.origin(path[1], ROBBER)
            self.piece(path[-1], ROBBER, hidden=final_hidden)
            if f['double']:
                t1, t2 = f['rounds']
                title = f'Rounds {t1}-{t2}: ' + ('DOUBLE MOVE + BLACK TICKET' if any(f['black']) else 'robber plays his DOUBLE MOVE')
                steps = []
                for n, (a, b) in enumerate(zip(path, path[1:])):
                    shown = '? (black)' if f['black'][n] else '? (hidden)' if f['hidden'][n] else str(b)
                    steps.append(f"round {f['rounds'][n]}: {a} -> {shown}")
                sub = '; '.join(steps) + f'. Cops frozen in round {t1}.'
            else:
                t = f['rounds'][0]
                title = f'Round {t}: robber ' + ('plays his BLACK TICKET' if f['black'][0] else 'moves')
                why = 'black ticket' if f['black'][0] else 'hidden round'
                sub = f'{path[0]} -> ' + (f'? ({why}: the cops do not see where he went)' if final_hidden else str(path[1]))
            if final_hidden:
                banner = f"ROBBER HIDDEN - {len(f['cloud'])} possible stations"
                sub += f"  (actually {path[-1]})"

        elif f['kind'] == 'cops':
            if f['cloud']:
                self.cloud(f['cloud'])
            for a, b in pair_cop_moves(f['before'], f['cops'], self.edges):
                if a not in f['cops']:
                    self.origin(a, COP)
                self.arrow(a, b, COP)
            for c in f['cops']:
                self.piece(c, COP)
            t = f['rounds'][0]
            if f['capture']:
                x, y = self.pos[f['robber'] - 1]
                self.add(self.ax.add_patch(Circle((x, y), 24, facecolor='none', edgecolor=ROBBER, linewidth=3.5, zorder=13)))
                self.add(self.ax.text(x + 30, y - 22, 'CAUGHT', color=ROBBER, fontsize=12, fontweight='bold', zorder=13))
                title = f'Round {t}: cops move - CAPTURE on {f["robber"]}'
                sub = 'A cop lands on the robber. The cops win.'
                banner = 'CAPTURED'
            else:
                self.piece(f['robber'], ROBBER, hidden=f['blind'])
                title = f'Round {t}: cops move (all at once)'
                sub = f"{', '.join(map(str, f['before']))} -> {', '.join(map(str, f['cops']))}"
                if f['blind']:
                    sub += '. They move without knowing where the robber is; he is revealed next.'
                    banner = 'ROBBER HIDDEN'

        else:
            for c in f['cops']:
                self.piece(c, COP)
            self.piece(f['robber'], ROBBER, mark='X')
            title, sub = 'The robber cannot move', 'Every neighbouring station has a cop on it. The cops win.'

        self.title.set_text(title)
        self.subtitle.set_text(sub)
        self.banner.set_text(banner)
        self.status.set_text(f"Step {i + 1}/{len(self.frames)}    Tickets left: {f['double_left']} double, "
                             f"{f['black_left']} black")
        self.draw_strip(f)
        self.fig.canvas.draw_idle()

    # ---- interaction ----
    def interactive(self):
        bprev = Button(self.fig.add_axes([0.40, 0.005, 0.09, 0.04]), 'Previous', color=PANEL, hovercolor='#3A3D4A')
        bnext = Button(self.fig.add_axes([0.51, 0.005, 0.09, 0.04]), 'Next', color=PANEL, hovercolor='#3A3D4A')
        for b in (bprev, bnext):
            b.label.set_color(TEXT)
        bprev.on_clicked(lambda e: self.step(-1))
        bnext.on_clicked(lambda e: self.step(1))
        self.fig.canvas.mpl_connect('key_press_event',
                                    lambda e: self.step(1 if e.key in ('right', ' ') else -1 if e.key == 'left' else 0))
        self.show(0)
        plt.show()

    def step(self, delta):
        i = min(max(self.index + delta, 0), len(self.frames) - 1)
        if delta and i != self.index:
            self.show(i)


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('trace', nargs='?', type=Path, default=DEFAULT_TRACE)
    parser.add_argument('--save', type=Path, help='write one PNG per step to this folder')
    parser.add_argument('--gif', type=Path, help='write an animated GIF')
    parser.add_argument('--seconds', type=float, default=2.0, help='GIF seconds per step')
    parser.add_argument('--dpi', type=int, default=150, help='PNG resolution (the figure is 14 x 10.5 inches)')
    args = parser.parse_args()

    if not args.trace.exists():
        sys.exit(f'Trace not found: {args.trace}. See the top of this file for how to make one.')
    trace = json.loads(args.trace.read_text())

    matrices = ROOT / 'assets/matrices'
    taxi = load_matrix_edges(matrices / 'scotlandyard-yellow.txt')
    bus = load_matrix_edges(matrices / 'scotlandyard-green.txt')
    board = load_matrix_edges(matrices / f"{trace['graph']}.txt")
    taxi, bus = taxi & board, bus & board
    check_trace(trace, board)

    replay = Replay(trace, build_frames(trace), load_positions(ROOT / 'assets/positions/scotlandyard.txt'), taxi, bus)

    if args.save:
        args.save.mkdir(parents=True, exist_ok=True)
        for i in range(len(replay.frames)):
            replay.show(i)
            replay.fig.savefig(args.save / f'step_{i + 1:02d}.png', facecolor=BG, dpi=args.dpi)
        print(f'Wrote {len(replay.frames)} PNGs to {args.save}')
    if args.gif:
        from matplotlib.animation import FuncAnimation, PillowWriter
        anim = FuncAnimation(replay.fig, replay.show, frames=len(replay.frames))
        anim.save(args.gif, writer=PillowWriter(fps=1 / args.seconds), savefig_kwargs={'facecolor': BG})
        print(f'Wrote {args.gif}')
    if not args.save and not args.gif:
        replay.interactive()


if __name__ == '__main__':
    main()
