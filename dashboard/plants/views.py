from datetime import timedelta

from django.conf import settings
from django.db.models import Avg
from django.db.models.functions import TruncHour
from django.shortcuts import render
from django.utils import timezone

from . import charts
from .models import Device, Plant

CHART_DAYS = 7


def _history(plant, start):
    """Hourly average moisture since `start`, as [(bucket_midpoint, pct)]."""
    rows = (
        plant.readings.filter(received_at__gte=start)
        .annotate(bucket=TruncHour("received_at"))
        .values("bucket")
        .annotate(pct=Avg("moisture_pct"))
        .order_by("bucket")
    )
    return [(row["bucket"] + timedelta(minutes=30), row["pct"]) for row in rows]


def _card(plant, now):
    start = now - timedelta(days=CHART_DAYS)
    stale = plant.last_reading_at is None or (
        now - plant.last_reading_at > timedelta(seconds=settings.STALE_AFTER_SECONDS)
    )

    points = _history(plant, start)
    # End the line at the live value so it meets the "now" dot, as in the mockup.
    if not stale and plant.moisture_pct is not None:
        points = [p for p in points if p[0] < plant.last_reading_at]
        points.append((plant.last_reading_at, plant.moisture_pct))

    return {
        "plant": plant,
        "name": plant.display_name,
        "stale": stale,
        "line": charts.line_path(points, start, now),
        "thresholds": charts.thresholds(plant.min_pct, plant.target_pct),
        # Dot at the right edge marks the current value; hidden when stale.
        "dot_top": None if stale or plant.moisture_pct is None else charts.y_for(plant.moisture_pct),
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

    context = {"cards": cards, "offline_devices": offline_devices, "chart_days": CHART_DAYS}
    # The page refreshes itself by fetching just the cards fragment.
    template = "plants/_content.html" if request.GET.get("partial") else "plants/dashboard.html"
    return render(request, template, context)
