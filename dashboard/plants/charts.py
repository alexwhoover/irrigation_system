"""Geometry for the per-plant moisture sparkline (matches the mockup's SVG).

The chart is drawn in a 336 x 100 viewBox stretched to the card width, so
y = 100 - moisture% and x is the sample's position across the time window.
"""
from datetime import timedelta

WIDTH = 336
HEIGHT = 100

# A gap longer than this between samples breaks the line (Pico was offline).
MAX_GAP = timedelta(hours=2)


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
