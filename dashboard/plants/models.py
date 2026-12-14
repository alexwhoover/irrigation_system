from django.db import models


class Device(models.Model):
    """A Pico publishing to irrigation/<device_id>/... ."""

    device_id = models.CharField(max_length=64, unique=True)
    # From the retained irrigation/<id>/status topic ("online", or the
    # "offline" last-will the broker publishes when the Pico disappears).
    online = models.BooleanField(default=False)
    status_changed_at = models.DateTimeField(null=True, blank=True)
    last_seen_at = models.DateTimeField(null=True, blank=True)

    class Meta:
        ordering = ["device_id"]

    def __str__(self):
        return self.device_id


class Plant(models.Model):
    """One plant, monitored by exactly one sensor on a device.

    Created automatically the first time a sensor reports. Give it a display
    name and photo in the admin. The "latest_*" fields mirror the most recent
    message (every ~5 s); Reading rows keep the history for the chart.
    """

    device = models.ForeignKey(Device, on_delete=models.CASCADE, related_name="plants")
    sensor_id = models.CharField(max_length=64, help_text="Sensor name from the firmware, e.g. sensor0.")
    name = models.CharField(max_length=100, blank=True, help_text="Shown on the dashboard. Defaults to the sensor name.")
    photo = models.ImageField(
        upload_to="plants/", blank=True,
        help_text="Portrait photos work best (e.g. iPhone vertical). Shown uncropped.",
    )
    show_on_dashboard = models.BooleanField(default=True)

    # Latest values, as reported by the firmware.
    plant_type = models.CharField(max_length=64, blank=True, help_text="Firmware plant profile.")
    voltage = models.FloatField(null=True, blank=True)
    moisture_pct = models.FloatField(null=True, blank=True)
    min_pct = models.FloatField(null=True, blank=True, help_text="Needs water below this.")
    target_pct = models.FloatField(null=True, blank=True, help_text="Watering stops above this (ideal).")
    needs_water = models.BooleanField(default=False)
    last_reading_at = models.DateTimeField(null=True, blank=True)
    history_saved_at = models.DateTimeField(null=True, blank=True, editable=False)

    class Meta:
        constraints = [
            models.UniqueConstraint(fields=["device", "sensor_id"], name="unique_sensor_per_device"),
        ]
        ordering = ["name", "sensor_id"]

    def __str__(self):
        return self.display_name

    @property
    def display_name(self):
        return self.name or self.sensor_id


class Reading(models.Model):
    """A history sample (at most one per HISTORY_INTERVAL_SECONDS per plant)."""

    plant = models.ForeignKey(Plant, on_delete=models.CASCADE, related_name="readings")
    received_at = models.DateTimeField()
    voltage = models.FloatField()
    moisture_pct = models.FloatField()
    needs_water = models.BooleanField()

    class Meta:
        indexes = [models.Index(fields=["plant", "received_at"])]
        ordering = ["-received_at"]

    def __str__(self):
        return f"{self.plant} {self.moisture_pct:.1f}% @ {self.received_at:%Y-%m-%d %H:%M}"
