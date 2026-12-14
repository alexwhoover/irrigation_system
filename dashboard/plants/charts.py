"""Geometry and averaging for the moisture history graph.

The chart is drawn in a 336 x 100 viewBox stretched to the available width,
so y = 100 - moisture% and x is the sample's position across the time window.
"""
from collections import defaultdict
from dataclasses import dataclass
from datetime import timedelta

WIDTH = 336
HEIGHT = 100

# A gap longer than this between samples breaks the line (Pico was offline).
MAX_GAP = timedelta(hours=2)


@dataclass(frozen=True)
class Range:
    """A selectable time range for the history graph."""

    span: timedelta    # how far back the graph goes
    bucket: timedelta  # each plotted point is the average over this period
    label: str         # left-hand axis label

    @property
    def max_gap(self):
        # More than ~2 missing buckets in a row = a real gap in the data.
        return self.bucket * 2.5


RANGES = {
    "day": Range(timedelta(days=1), timedelta(minutes=15), "1 day ago"),
    "week": Range(timedelta(days=7), timedelta(hours=1), "1 week ago"),
    "month": Range(timedelta(days=30), timedelta(hours=4), "1 month ago"),
}
DEFAULT_RANGE = "week"


def bucket_average(points, start, bucket):
    """Average (time, pct) points into fixed buckets counted from `start`.

    Returns [(bucket_midpoint, mean_pct)] sorted by time; empty buckets are
    omitted (so gaps stay gaps).
    """
    size = bucket.total_seconds()
    sums = defaultdict(lambda: [0.0, 0])
    for t, pct in points:
        index = int((t - start).total_seconds() // size)
        acc = sums[index]
        acc[0] += pct
        acc[1] += 1
    return [
        (start + bucket * index + bucket / 2, total / count)
        for index, (total, count) in sorted(sums.items())
    ]


def _clamp_pct(pct):
    return max(0.0, min(100.0, pct))


def y_for(pct):
    """Y coordinate (0 = top) for a moisture percentage, clamped to the chart."""
    return HEIGHT - _clamp_pct(pct)


def line_path(points, start, end, max_gap=MAX_GAP):
    """SVG path for (time, pct) points sorted by time, within [start, end].

    Returns "" when there are no points. Gaps longer than max_gap start a new
    sub-path ("M") so missing data isn't drawn as a straight line.
    """
    span = (end - start).total_seconds()
    if span <= 0:
        return ""
    parts = []
    prev_time = None
    for t, pct in points:
        x = (t - start).total_seconds() / span * WIDTH
        x = max(0.0, min(float(WIDTH), x))
        y = y_for(pct)
        cmd = "M" if prev_time is None or t - prev_time > max_gap else "L"
        parts.append(f"{cmd}{x:.1f},{y:.1f}")
        prev_time = t
    return " ".join(parts)


def thresholds(min_pct, target_pct):
    """Y positions for the dashed minimum line and the shaded ideal band."""
    if min_pct is None or target_pct is None:
        return None
    lo, hi = _clamp_pct(min_pct), _clamp_pct(target_pct)
    return {
        "min_y": HEIGHT - lo,
        "band_y": HEIGHT - hi,
        "band_h": max(0.0, hi - lo),
    }
