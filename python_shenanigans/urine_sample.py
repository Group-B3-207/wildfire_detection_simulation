"""
Simple spreading wildfire simulation on a 2D plane (no plotting here).

Each fire has a position (x, y) and a radius. Every step the radius grows by
a base spread rate plus random deviation, and fires occasionally throw embers
that start new fires nearby (spotting).

run() simulates all steps up front and returns a history: one snapshot per
step, each a list of (x, y, radius, birth_step) tuples. Feed that history to
animate.py if you want to watch it - the simulation itself needs only the
standard library.

    python wildfire.py              # run and print a summary
    python wildfire.py --animate    # run, then play back the timeline
"""

import math
import random
from dataclasses import dataclass


@dataclass
class Fire:
    x: float
    y: float
    radius: float = 1.0
    birth: int = 0


class Wildfire:
    def __init__(
        self,
        start=(0.0, 0.0),
        start_radius=1.0,
        spread_rate=0.5,      # mean radius growth per step
        spread_dev=0.25,      # std. deviation of growth (random variation)
        spot_chance=0.05,     # chance per fire per step to throw an ember
        spot_distance=3.0,    # mean ember distance beyond the fire's edge
        spot_dev=1.5,         # deviation of ember distance
        max_radius=40.0,      # fires stop growing past this
        max_fires=300,        # cap to keep the sim fast
        wind=(0.0, 0.0),      # (wx, wy) drift added to ember landing spots
        seed=None,
    ):
        self.rng = random.Random(seed)
        self.fires = [Fire(start[0], start[1], start_radius, birth=0)]
        self.spread_rate = spread_rate
        self.spread_dev = spread_dev
        self.spot_chance = spot_chance
        self.spot_distance = spot_distance
        self.spot_dev = spot_dev
        self.max_radius = max_radius
        self.max_fires = max_fires
        self.wind = wind
        self.t = 0

    def step(self):
        self.t += 1
        new_fires = []
        for f in self.fires:
            growth = max(0.0, self.rng.gauss(self.spread_rate, self.spread_dev))
            f.radius = min(self.max_radius, f.radius + growth)

            if (
                self.rng.random() < self.spot_chance
                and len(self.fires) + len(new_fires) < self.max_fires
            ):
                angle = self.rng.uniform(0, 2 * math.pi)
                dist = f.radius + max(0.5, self.rng.gauss(self.spot_distance, self.spot_dev))
                new_fires.append(
                    Fire(
                        f.x + dist * math.cos(angle) + self.wind[0],
                        f.y + dist * math.sin(angle) + self.wind[1],
                        radius=0.5,
                        birth=self.t,
                    )
                )
        self.fires.extend(new_fires)

    def snapshot(self):
        return [(f.x, f.y, f.radius, f.birth) for f in self.fires]


def run(steps=150, **kwargs):
    """Run the whole simulation and return the history.

    history[0] is the initial state, history[i] the state after i steps,
    so len(history) == steps + 1.
    """
    sim = Wildfire(**kwargs)
    history = [sim.snapshot()]
    for _ in range(steps):
        sim.step()
        history.append(sim.snapshot())
    return history


DEFAULT_PARAMS = dict(
    start=(0, 0),
    spread_rate=0.5,
    spread_dev=0.25,
    spot_chance=0.05,
    wind=(0.8, 0.2),   # slight drift east
    seed=42,
)


if __name__ == "__main__":
    import sys

    history = run(steps=150, **DEFAULT_PARAMS)
    final = history[-1]
    print(f"Simulated {len(history) - 1} steps, {len(final)} fires at the end.")

    if "--animate" in sys.argv:
        from animate import play  # imported lazily: matplotlib only needed here
        play(history)