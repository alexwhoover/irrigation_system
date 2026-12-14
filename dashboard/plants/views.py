from datetime import timedelta

from django.conf import settings
from django.db.models import Avg
from django.db.models.functions import TruncHour
from django.http import HttpResponseBadRequest
from django.shortcuts import get_object_or_404, render
from django.utils import timezone

from . import charts
from .models import Device, Plant


def _is_stale(plant, now):
    return plant.last_reading_at is None or (
        now - plant.last_reading_at > timedelta(seconds=settings.STALE_AFTER_SECONDS)
    )


def _history(plant, start, bucket):
    """Average moisture since `start` in `bucket`-sized steps: [(time, pct)]."""
    readings = plant.readings.filter(received_at__gte=start)
    if bucket < timedelta(hours=1):
        # Short ranges (1 day = at most ~1440 rows): average in Python.
        raw = readings.order_by("received_at").values_list("received_at", "moisture_pct")
        return charts.bucket_average(raw, start, bucket)
    # Longer ranges: let the database reduce to hourly averages first.
    hourly = (
        readings.annotate(hour=TruncHour("received_at"))
        .values("hour")
        .annotate(pct=Avg("moisture_pct"))
        .order_by("hour")
    )
    points = [(row["hour"], row["pct"]) for row in hourly]
    return charts.bucket_average(points, start, bucket)


def _chart(plant, now, range_key):
    """Everything the history graph template needs for one plant and range."""
    rng = charts.RANGES[range_key]
    start = now - rng.span
    stale = _is_stale(plant, now)

    points = _history(plant, start, rng.bucket)
    # End the line at the live value so it meets the "now" dot.
    if not stale and plant.moisture_pct is not None:
        points = [p for p in points if p[0] < plant.last_reading_at]
        points.append((plant.last_reading_at, plant.moisture_pct))

    return {
        "plant": plant,
        "name": plant.display_name,
        "range_key": range_key,
        "range_label": rng.label,
        "line": charts.line_path(points, start, now, max_gap=rng.max_gap),
        "thresholds": charts.thresholds(plant.min_pct, plant.target_pct),
        # Dot at the right edge marks the current value; hidden when stale.
        "dot_top": None if stale or plant.moisture_pct is None else charts.y_for(plant.moisture_pct),
    }


def _gauge(plant):
    """Positions (0-100 %) for the moisture bar on the card, or None."""
    if plant.moisture_pct is None:
        return None
    clamp = lambda pct: max(0.0, min(100.0, pct))
    gauge = {"value": clamp(plant.moisture_pct), "ideal": None}
    if plant.min_pct is not None and plant.target_pct is not None:
        lo, hi = clamp(plant.min_pct), clamp(plant.target_pct)
        gauge["ideal"] = {"left": lo, "width": max(0.0, hi - lo)}
    return gauge


def _card(plant, now):
    return {
        "plant": plant,
        "name": plant.display_name,
        "stale": _is_stale(plant, now),
        "gauge": _gauge(plant),
        # Default graph, rendered up front so the pop-up opens instantly.
        "chart": _chart(plant, now, charts.DEFAULT_RANGE),
    }


def dashboard(request):
    now = timezone.now()
    plants = Plant.objects.filter(show_on_dashboard=True).select_related("device")
    cards = [_card(p, now) for p in plants]
    # Plants that need water first, then alphabetical.
    cards.sort(key=lambda c: (not c["plant"].needs_water, c["name"].lower()))

    offline_devices = Device.objects.filter(
        online=False, plants__show_on_dashboard=True
    ).distinct()

    context = {"cards": cards, "offline_devices": offline_devices}
    # The page refreshes itself by fetching just the cards fragment.
    template = "plants/_content.html" if request.GET.get("partial") else "plants/dashboard.html"
    return render(request, template, context)


def plant_chart(request, pk):
    """The history graph for one plant, as an HTML fragment for the pop-up.

    ?range=day|week|month (default week). Fetched when a range button is tapped.
    """
    range_key = request.GET.get("range", charts.DEFAULT_RANGE)
    if range_key not in charts.RANGES:
        return HttpResponseBadRequest("range must be one of: " + ", ".join(charts.RANGES))
    plant = get_object_or_404(Plant, pk=pk, show_on_dashboard=True)
    return render(request, "plants/_chart.html", {"chart": _chart(plant, timezone.now(), range_key)})
