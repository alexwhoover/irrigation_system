"""Turn MQTT messages from the Pico into database rows.

Payload contract: see include/JsonFormatter.hpp in the firmware.
Kept free of MQTT client code so it can be unit-tested directly.
"""
import json
import logging
from datetime import timedelta

from django.conf import settings
from django.db import transaction

from .models import Device, Plant, Reading

logger = logging.getLogger(__name__)


class PayloadError(ValueError):
    """The message doesn't match the expected shape."""


def parse_topic(topic):
    """'irrigation/pico1/readings' -> ('pico1', 'readings'); None if not ours."""
    parts = topic.split("/")
    if len(parts) != 3 or parts[0] != settings.MQTT_TOPIC_ROOT or not parts[1]:
        return None
    return parts[1], parts[2]


def _field(obj, key, types):
    value = obj.get(key)
    # bool is a subclass of int; don't accept true/false where a number is expected.
    if not isinstance(value, types) or (bool not in types and isinstance(value, bool)):
        raise PayloadError(f"field {key!r} missing or wrong type: {value!r}")
    return value


def _parse_readings(payload):
    try:
        data = json.loads(payload)
    except (ValueError, UnicodeDecodeError) as exc:
        raise PayloadError(f"not JSON: {exc}") from exc
    if not isinstance(data, dict):
        raise PayloadError("top level is not an object")
    sensors = _field(data, "sensors", (list,))
    parsed = []
    for s in sensors:
        if not isinstance(s, dict):
            raise PayloadError("sensor entry is not an object")
        parsed.append(
            {
                "sensor": _field(s, "sensor", (str,)),
                "plant": _field(s, "plant", (str,)),
                "v": float(_field(s, "v", (int, float))),
                "pct": float(_field(s, "pct", (int, float))),
                "min_pct": float(_field(s, "min_pct", (int, float))),
                "target_pct": float(_field(s, "target_pct", (int, float))),
                "needs_water": _field(s, "needs_water", (bool,)),
            }
        )
    return parsed


def ingest_readings(device_id, payload, now):
    """Store one readings message. Raises PayloadError if it is malformed."""
    sensors = _parse_readings(payload)
    history_interval = timedelta(seconds=settings.HISTORY_INTERVAL_SECONDS)

    with transaction.atomic():
        device, _ = Device.objects.get_or_create(device_id=device_id)
        device.last_seen_at = now
        device.save(update_fields=["last_seen_at"])

        for s in sensors:
            plant, created = Plant.objects.get_or_create(device=device, sensor_id=s["sensor"])
            if created:
                logger.info("New plant for %s/%s; name it in the admin", device_id, s["sensor"])
            plant.plant_type = s["plant"]
            plant.voltage = s["v"]
            plant.moisture_pct = s["pct"]
            plant.min_pct = s["min_pct"]
            plant.target_pct = s["target_pct"]
            plant.needs_water = s["needs_water"]
            plant.last_reading_at = now

            if plant.history_saved_at is None or now - plant.history_saved_at >= history_interval:
                Reading.objects.create(
                    plant=plant,
                    received_at=now,
                    voltage=s["v"],
                    moisture_pct=s["pct"],
                    needs_water=s["needs_water"],
                )
                plant.history_saved_at = now
            plant.save()


def ingest_status(device_id, payload, now):
    """Record the retained online/offline status message."""
    text = payload.decode("utf-8", errors="replace").strip()
    if text not in {"online", "offline"}:
        raise PayloadError(f"unknown status {text!r}")
    online = text == "online"
    device, _ = Device.objects.get_or_create(device_id=device_id)
    if device.online != online or device.status_changed_at is None:
        device.online = online
        device.status_changed_at = now
        device.save(update_fields=["online", "status_changed_at"])


def prune_history(now):
    """Delete history older than HISTORY_RETENTION_DAYS. Returns rows deleted."""
    cutoff = now - timedelta(days=settings.HISTORY_RETENTION_DAYS)
    deleted, _ = Reading.objects.filter(received_at__lt=cutoff).delete()
    return deleted
