# Scotland Yard with tickets, explained

This document explains `solvers/k_cops_scotlandyard_beginner_tickets.cpp`: the beginner version of
Scotland Yard, plus the robber's two special tickets, the **double move** and the **black ticket**.
It also covers how we turn the solver's answer into a "perfect game" you can watch step by step.

It is a sequel to [k_cops_scotlandyard_beginner.md](k_cops_scotlandyard_beginner.md), which explains
the version without tickets. If you haven't read that one, sections 1 to 3 there are worth reading
first: the idea of a **position**, and of **working backwards from the end of the game**, is the
same here. This document focuses on what the tickets change.

## In short

| Robber's tickets | 3 cops | 4 cops |
|---|---|---|
| none | WIN (capture by round 8) | WIN |
| black ticket only | WIN (capture by round 9) | WIN |
| double move only | WIN (capture by round 11) | WIN |
| **both** | **LOSS**: the robber can always escape | **WIN (capture by round 10)** |

"WIN" means the cops can **guarantee** a capture within the 13 rounds, however the robber plays,
including how and when he uses his tickets. "Capture by round 10" means the cops can always catch
him by the end of round 10, and a perfect robber can always last until round 10. Where no round is
given, it wasn't measured.

So each ticket on its own is not enough to save the robber from 3 cops, but the two together are. A
4th cop is enough to beat both.

There is a perfect 4-cop game you can watch:

```
python util/scotlandyard_tickets_replay.py
```

## 1. The tickets

The full rules are in [beginner_rules/beginner_rules_brief.md](beginner_rules/beginner_rules_brief.md)
and the rulebook's own words are in
[beginner_rules/beginner_rules_verbatim.md](beginner_rules/beginner_rules_verbatim.md). The robber
gets one of each ticket. Here is exactly how the solver understands them (agreed at meeting 22, plus
one later decision).

### The double move

The robber moves twice in a row, and the cops don't get a turn in between.

- The two steps count as two rounds, t and t+1. The cops are **frozen** in round t and move after the
  second step. So a double move uses up two rounds of the game.
- Each step is hidden or visible according to **its own** round. For example, a double move played in
  round 7 shows the first step, then hides the second, because round 8 is a hidden round.
- Neither step may land on a cop. The second step may go back to where the robber started.
- **It can't be played in round 13.** The rulebook says that in that case the robber makes a 14th
  move and the cops get one more turn. We decided against this, because the game is meant to last
  13 rounds and the second step would go past it.

### The black ticket

The robber hides one move that would otherwise be visible. The cops have to move without knowing
where he went, exactly as in rounds 3, 8 and 13, and he is shown again before his next move.

- Using it on a move that is hidden anyway does nothing, so the robber never does that.
- With a double move, the robber can hide one step, or (if he had two black tickets) both.

### What the cops know

The cops always know **which tickets have been played**. They see the robber disappear, or that
they don't get a turn. What they don't know is **where** a hidden step went. All they know is the
set of stations he could be on. In this document we call that set the **cloud**.

Taxi and bus tickets play no part: in the beginner version, both sides can use them as often as
they like.

## 2. What the tickets change in the method

### More tables

Without tickets, the solver kept one table per round. Each table holds, for every way the cops can
be placed, a checklist of the 199 stations: a tick means "if the robber stands here at the start of
this round, the cops can force a capture".

With tickets, what the robber still has in his pocket matters just as much as where he stands. A
robber on station 100 with his double move unused is far more dangerous than one who has already
spent it. So the solver now keeps **four tables per round**, one for each combination:

| Double move left? | Black ticket left? |
|---|---|
| no | no |
| no | yes |
| yes | no |
| yes | yes |

The answer to the whole question is the tick for station 82 in round 1's "yes, yes" table.

### The robber's options

Working backwards still goes round by round, from the end of the game to round 1. For each position
the solver asks: does **every** option the robber has lead to a capture? The cops must have an
answer to all of them. Here is the full list of options, and what the cops need to answer each one.

1. **An ordinary move in a visible round.** The cops see where he went, so for **each** station he
   could move to, they need **some** reply that catches him or leads to a winning position. This is
   the same as without tickets.
2. **An ordinary move in a hidden round.** The cops need **one** reply that works for his whole
   cloud: every free station next to him. Also the same as before.
3. **A black ticket.** The same as a hidden round. One cop reply has to cover the whole cloud, and
   afterwards he has one black ticket fewer.
4. **A double move.** The cops are frozen while he takes two steps, then they reply. What they need
   depends on what they got to see:
   - **The second step is visible.** They need a good reply to **each** station he could end on,
     which is anywhere within two steps.
   - **The first step is visible, the second hidden** (because round t+1 is hidden, or because he
     played his black ticket on it). For each first step, they need **one** reply covering the cloud
     around it.
   - **Both steps are hidden** (hidden rounds, or black tickets). They need **one** reply covering
     **everywhere** within two steps. That is a very big cloud, which is why "double move plus black
     ticket" is the robber's strongest weapon.

A "good reply" means the cops either land on the robber, or reach a position that the table of the
round where the robber next moves (one round later for a single move, two rounds later for a double
move) already says is a win, with the tickets he has left.

### A useful shortcut

**Extra tickets never help the cops.** A robber with a ticket can always just not use it. So if the
cops can't win against a robber with no tickets on some station, they certainly can't win against
one with tickets. The solver fills in the "fewer tickets" tables first and uses them to skip
stations that are already known to be lost. This only saves time, it never changes an answer.

### "Which positions can actually happen?" with frozen cops

As before, the solver first works forwards once, marking which cop placements can occur in each
round, so that the backwards pass can skip everything else. (See section 4 of the beginner document.)
The only change: after a double move, the cops moving in round t+1 are the ones who stood still in
round t. So the cops who move in a round can be the ones from the start of that round, **or** the
ones from the start of the round before.

## 3. Making it fit in memory

### The problem

A double move looks **two** rounds ahead. So while filling in round t, the solver needs the tables
for rounds t+1 and t+2, plus the ones it is writing for round t. That's 3 rounds of 4 tables: 12
tables. With 4 cops, each table is about 2 GB, so that would be **about 24 GB**. The machine we used
has 32 GB, of which about 20 GB is usable, so it simply doesn't fit.

### The two fixes

1. **Drop the tables that are never read.** Two rounds ahead, the solver only ever looks at "double
   move already used" tables, because that's where a double move leads. So for round t+2 it only
   keeps 2 of the 4 tables. That's 10 tables instead of 12.
2. **Pack the checklists tighter.** 199 ticks fit in 25 bytes (200 bits), but were stored in 32,
   which is easier for the computer. Packing them into 25 bytes saves 22% of the memory, and costs
   about 25% in speed.

Together: **14.8 GB for 4 cops** (and about 0.3 GB for 3 cops). Neither fix changes any answer. The
packed version gives exactly the same results as the original, which we checked.

## 4. Saving the results

With 4 cops a run takes about half an hour and a lot of memory, so we don't want to do it twice.
Setting `SYB_SAVE` to a folder makes the solver write each round's tables to disk as soon as that
round is done:

- `info.txt` describes the game (board, starting stations, rounds, hidden rounds, tickets). If the
  folder already holds a **different** game, the solver refuses to touch it.
- `round_1.bin` to `round_13.bin` hold the tables, about 6.3 GB per round with 4 cops (82 GB in
  total). Each file is the four ticket tables one after another, each with one 25-byte checklist per
  cop placement. The exact layout is described at the top of the solver.

**The saved rounds double as savepoints.** If the run is interrupted (a crash, a power cut, a
restart), running the same command again continues from the last rounds saved. A file only gets its
final name once it has been completely written, so a half-written file is never mistaken for a
finished one.

**The cops' winning moves don't need to be saved.** They follow from the tables: in any position,
a winning cop move is any move whose result the next table ticks (or that lands on the robber).

The tables only tick positions that can actually come up from the real starting position. All
other entries are left empty.

## 5. "By which round?": capture deadlines

The question "can the cops win within 13 rounds?" has a yes/no answer. For a demonstration it's
much nicer to know **how fast** they can win. For that, the solver has `SYB_DEADLINE`: "can the cops
guarantee a capture **by round R**?" The game itself doesn't change: it is still 13 rounds long, so
for example the robber is still allowed to play his double move in round R.

**One subtle point:** a double move played in the deadline round R pushes the cops' reply into round
R+1, which is too late. So in the deadline round, a robber with his double move left has a guaranteed
escape. (The first version of the solver got this wrong, and counted a capture in round R+1 as being
in time. It never affected any WIN/LOSS result, only the "by which round" ones, and it's fixed and
covered by the tests.)

To find the earliest round, solve with deadlines 1, 2, 3, ... until the first WIN. Each solve only
covers rounds 1 to R, so the early ones are quick.

**A shortcut for this board.** The hidden rounds 3, 8 and 13 come every 5 rounds. So the last 8
rounds of the full game (6 to 13, hidden in 8 and 13) look just like the first 8 rounds of an 8-round
game (hidden in 3 and 8). That means round 6 of the saved full-game tables tells us about an 8-round
game. It showed that the cops can't guarantee a capture by round 8 with 4 cops, which let us start
the deadline search at 9. (The match isn't perfect, because of the "no double move in the last round"
rule, which is why this only works in one direction.)

## 6. The perfect game

### What "perfect" means

A **perfect game** is one where both sides play as well as possible:

- the cops capture as early as they can **guarantee**, and
- the robber holds out as long as he can **guarantee**.

With 4 cops and both tickets, that's round 10: the cops can guarantee a capture by round 10, but not
by round 9. So in a perfect game, the capture happens in round 10, never sooner and never later.

### How it's made

1. Solve with deadline 9 (a LOSS) and deadline 10 (a WIN), saving both sets of tables.
2. `util/scotlandyard_tickets_extractor.py` plays the game out from those tables:
   - **The robber** always picks an option that keeps him safe until round 10. The deadline-9
     tables say which ones do. If several do, he saves his tickets for later, then prefers stations
     far from the cops.
   - **The cops** always pick a move that keeps the capture by round 10 guaranteed. The deadline-10
     tables say which ones do. If several do, they pick the one that ends closest to where the
     robber might be.
3. It checks at every step that both sides really can do this, and stops with an error if not.

This takes a few seconds and almost no memory, because it reads only the few table entries it needs.

### Hidden moves: who decides where the robber went?

When the robber moves in secret, the cops reply without knowing where he is, and the game file has
to say where he actually was. The extractor lets the robber **choose after seeing the cops' move**,
as if he knew their strategy in advance. That's the worst case for the cops, so the robber is never
just lucky: any escape he makes, he could have planned. And the cops still win, because their move
covers every station in the cloud.

### The 4-cop perfect game

The file is
[assets/cached_solutions/scotlandyard-beginner_4cops_double_black_perfect_game.json](../assets/cached_solutions/scotlandyard-beginner_4cops_double_black_perfect_game.json),
about 3 KB. The cops start on 41, 46, 124 and 142, the robber on 82.

| Round | Robber | Cops move to |
|---|---|---|
| 1 | 82 → 140 | 34, 52, 130, 157 |
| 2 | 140 → 126 | 22, 67, 133, 139 |
| 3 (hidden) | 126 → 114, unseen: could be on 114, 115, 127 or 140 | 65, 82, 127, 154 (blind) |
| 4 | **black ticket**: 114 → 115, unseen: 6 possible stations | 82, 100, 116, 153 (blind) |
| 5 | 115 → 102 | 82, 86, 139, 140 |
| 6 | 102 → 115 | 67, 116, 126, 140 |
| 7–8 | **double move**: 115 → 102 (seen), then → 103 (hidden round 8): 5 possible stations | frozen in round 7, then 52, 86, 114, 133 (blind) |
| 9 | 103 → 85 | 67, 103, 115, 127 |
| 10 | 85 → 68 | 68, 85, 102, 115: **capture on 68** |

Notice how the robber uses his black ticket straight after hidden round 3, so the cops go two rounds
without seeing him. He saves his double move for rounds 7 and 8, so that its second step lands in a
hidden round.

### A second, quicker kind of game

The full-game tables alone (no deadline solves) are enough to make a game where the cops' win is
**guaranteed**, but they don't say how fast each win is. So that game isn't "perfect". In it, the
robber plays the option that leaves the cops the fewest winning replies. Give the extractor only one
folder of tables to make one. Ours is
[assets/cached_solutions/scotlandyard-beginner_4cops_double_black_game.json](../assets/cached_solutions/scotlandyard-beginner_4cops_double_black_game.json):
the cops catch the robber in round 8, after he plays his double move and before he gets to use his
black ticket.

## 7. Watching it: the simulator

```
python util/scotlandyard_tickets_replay.py [game.json]
```

With no file, it opens the 4-cop perfect game. It only needs Python with `matplotlib`, and no solver
or tables, so it works straight after a `git pull` on any machine.

- **Next / Previous** buttons, or the arrow keys, step through the game: the start, then each robber
  move and each cops' move.
- Cops are blue, the robber is red. Arrows show every move, and empty rings show where pieces came
  from.
- A hidden move (hidden round or black ticket) has a **dashed** arrow. The robber becomes a "?", and
  every station in his cloud is shaded red. The subtitle still says where he actually is, for the
  audience.
- A double move shows both steps, numbered 1 and 2.
- The top right shows how many tickets the robber has left. The strip at the bottom shows the rounds,
  with hidden ones marked "?".
- `--save FOLDER` writes one picture per step instead, and `--gif FILE` writes an animation.

Before showing anything, it checks that every move in the file follows a real route on the board
and that no two cops share a station.

## 8. How we know it's right

As with the beginner solver, the tickets solver is checked against a completely separate program,
`util/test_k_cops_scotlandyard_beginner_tickets.py`. It plays the game forwards by trying every
possibility, written straight from the rules, and shares no method with the solver:

- It models what the cops know directly. Every robber choice produces an **observation**: which
  tickets he played, and every station he was seen on. The cops must answer each observation with
  one move that works for every station consistent with it. The solver never thinks in these terms.
- It lets the robber waste a black ticket on an already-hidden move, which the solver never
  considers. This checks that skipping those moves is really safe.
- It builds cop moves by trying every order the cops could move in, one cop at a time.

The test runs both on:

- **400 games on small random maps**: 4 to 10 stations, 1 to 4 cops, 1 to 7 rounds, random hidden
  rounds, 0 to 2 of each ticket, and random capture deadlines. Half of them are also **interrupted**
  partway (some saved rounds deleted) and **resumed** from their savepoints.
- **30 short games** on the real board.

All 430 agree, with plenty of both cop wins and robber wins. Separately:

- The perfect-game extractor gave exactly the same 11-round, 3-cop game (double move only) as the
  solver's own built-in trace (see `SYB_TRACE` below), which was written independently.
- Both 4-cop game files were checked move by move: every move is legal, the tickets used match, and
  the capture happens when the file says it does.
- On the real board, the 4-cop forwards pass reports **zero** cop placements with no legal move, and
  zero where a single cop could reach a station no complete joint move reaches. (The beginner
  document's section 6 explains why that second number matters.)

To run the test (after building):

```
python util/test_k_cops_scotlandyard_beginner_tickets.py
```

## 9. Running it yourself

Build it the usual way (`python build.py`), then:

```
build/bin/k_cops_scotlandyard_beginner_tickets.exe assets/matrices/scotlandyard-beginner.txt 4
```

Use `3` instead of `4` for three cops. Everything defaults to the beginner rules with one of each
ticket, and can be changed with environment variables. Station numbers are the ones printed on the
board.

| Variable | Meaning | Default |
|---|---|---|
| `SYB_ROBBER` | robber's starting station | `82` |
| `SYB_COPS` | cops' starting stations, e.g. `41,46,124` | `41,46,124` (plus `142` for 4 cops) |
| `SYB_ROUNDS` | number of rounds | `13` |
| `SYB_HIDDEN` | hidden rounds, e.g. `3,8,13`, or `none` | `3,8,13` |
| `SYB_DOUBLE` | double-move tickets (0 to 4) | `1` |
| `SYB_BLACK` | black tickets (0 to 4) | `1` |
| `SYB_DEADLINE` | the cops must capture by this round | the last round |
| `SYB_SAVE` | folder to save the tables in, and resume from | not saved |
| `SYB_THREADS` | how many processor cores to use | all of them |
| `SYB_TRACE` | write a perfect game straight from the solver (3 cops, no black tickets only, because it keeps every table in memory) | off |

The result is printed and saved to
`cache/k_cops_scotlandyard_beginner_tickets__<board>__<k>-cops__<d>-double__<b>-black__result.txt`
(with `__by-round-<R>` added for a deadline). It also lists the result with fewer tickets, and how
the cops answer each of the robber's possible first moves.

### Making a perfect game from scratch

In Git Bash, from the repo root, with 4 cops (each step takes about 15 minutes and needs about 15 GB
of free memory):

```
export PATH="/c/msys64/ucrt64/bin:$PATH"   # Git Bash otherwise finds the wrong runtime DLLs
B=assets/matrices/scotlandyard-beginner.txt
SYB_DEADLINE=9  SYB_SAVE=cache/by9  build/bin/k_cops_scotlandyard_beginner_tickets.exe $B 4
SYB_DEADLINE=10 SYB_SAVE=cache/by10 build/bin/k_cops_scotlandyard_beginner_tickets.exe $B 4
python util/scotlandyard_tickets_extractor.py cache/by10 cache/by9 my_game.json
python util/scotlandyard_tickets_replay.py my_game.json
```

The first folder must be the WIN and the second the LOSS one round earlier. The extractor checks
both. Each folder takes about 6.3 GB per round on disk.

### Costs

| | Time (20-thread desktop) | Memory | Disk, if saved |
|---|---|---|---|
| 3 cops, full game | about 15 seconds | 0.3 GB | 1.7 GB |
| 4 cops, full game | about 30 minutes (7 forwards, 22 backwards) | 14.8 GB | 82 GB |
| 4 cops, deadline 9 or 10 | about 15 minutes each | 14.8 GB | 57 to 63 GB |

Hidden rounds are the slowest (round 8 takes about 6 minutes with 4 cops), because one cop move has
to be checked against every station in the cloud.

## 10. What isn't modelled

- **A double move in round 13** isn't allowed (section 1), although the rulebook describes one.
- **Taxi and bus tickets** are unlimited, as in the beginner rules. The black ticket only hides a
  move. It doesn't unlock extra routes, since the beginner board has no underground or ferry.
- **Stuck cops lose**, which is our own rule (the official rules don't say), and as before **a cop
  turn is one complete joint move**. Neither affects the results on the real board (section 8).
- The answers are about **perfect play on both sides**. They don't predict how human players will
  actually play, and the robber in the game files is perfectly informed, never just lucky.
