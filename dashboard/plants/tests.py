import json
from datetime import datetime, timedelta, timezone as dt_timezone

from django.test import TestCase, override_settings
from django.urls import reverse
from django.utils import timezone

from . import charts
from .ingest import PayloadError, ingest_readings, ingest_status, parse_topic, prune_history
from .models import Device, Plant, Reading

T0 = datetime(2026, 12, 1, 12, 0, tzinfo=dt_timezone.utc)


def payload(*sensors, uptime=1000):
    return json.dumps({"uptime_ms": uptime, "sensors": list(sensors)}).encode()


def sensor(name="sensor0", pct=28.0, v=2.42, needs_water=True, min_pct=40.0, target_pct=60.0):
    return {"sensor": name, "plant": "mini_rose", "v": v, "pct": pct,
            "min_pct": min_pct, "target_pct": target_pct, "needs_water": needs_water}


class ParseTopicTests(TestCase):
    def test_readings_and_status_topics(self):
        self.assertEqual(parse_topic("irrigation/pico1/readings"), ("pico1", "readings"))
        self.assertEqual(parse_topic("irrigation/pico1/status"), ("pico1", "status"))

    def test_foreign_topics_are_ignored(self):
        self.assertIsNone(parse_topic("other/pico1/readings"))
        self.assertIsNone(parse_topic("irrigation/pico1"))
        self.assertIsNone(parse_topic("irrigation//readings"))
        self.assertIsNone(parse_topic("irrigation/pico1/readings/extra"))


@override_settings(HISTORY_INTERVAL_SECONDS=60)
class IngestReadingsTests(TestCase):
    def test_first_message_creates_device_plant_and_history(self):
        ingest_readings("pico1", payload(sensor()), T0)

        plant = Plant.objects.get()
        self.assertEqual(plant.device.device_id, "pico1")
        self.assertEqual(plant.sensor_id, "sensor0")
        self.assertEqual(plant.display_name, "sensor0")
        self.assertEqual(plant.plant_type, "mini_rose")
        self.assertAlmostEqual(plant.moisture_pct, 28.0)
        self.assertAlmostEqual(plant.voltage, 2.42)
        self.assertEqual((plant.min_pct, plant.target_pct), (40.0, 60.0))
        self.assertTrue(plant.needs_water)
        self.assertEqual(plant.last_reading_at, T0)
        self.assertEqual(Reading.objects.count(), 1)
        self.assertEqual(plant.device.last_seen_at, T0)

    def test_latest_values_update_every_message_but_history_is_throttled(self):
        ingest_readings("pico1", payload(sensor(pct=28.0)), T0)
        ingest_readings("pico1", payload(sensor(pct=30.0)), T0 + timedelta(seconds=5))
        ingest_readings("pico1", payload(sensor(pct=31.0)), T0 + timedelta(seconds=59))

        plant = Plant.objects.get()
        self.assertAlmostEqual(plant.moisture_pct, 31.0)
        self.assertEqual(Reading.objects.count(), 1)

        ingest_readings("pico1", payload(sensor(pct=32.0)), T0 + timedelta(seconds=60))
        self.assertEqual(Reading.objects.count(), 2)

    def test_existing_plant_keeps_its_display_name(self):
        ingest_readings("pico1", payload(sensor()), T0)
        Plant.objects.update(name="Basil")
        ingest_readings("pico1", payload(sensor(pct=50.0)), T0 + timedelta(minutes=1))

        plant = Plant.objects.get()
        self.assertEqual(plant.display_name, "Basil")
        self.assertAlmostEqual(plant.moisture_pct, 50.0)

    def test_two_sensors_make_two_plants(self):
        ingest_readings("pico1", payload(sensor("sensor0"), sensor("sensor1", pct=70.0)), T0)
        self.assertEqual(Plant.objects.count(), 2)
        self.assertEqual(Reading.objects.count(), 2)

    def test_malformed_payloads_are_rejected_without_writing(self):
        bad = [
            b"not json",
            b"[]",
            json.dumps({"uptime_ms": 1}).encode(),
            payload({**sensor(), "pct": "28"}),
            payload({**sensor(), "needs_water": 1}),
            payload({**sensor(), "pct": True}),
            payload({k: v for k, v in sensor().items() if k != "sensor"}),
        ]
        for p in bad:
            with self.subTest(payload=p), self.assertRaises(PayloadError):
                ingest_readings("pico1", p, T0)
        self.assertEqual(Plant.objects.count(), 0)


class IngestStatusTests(TestCase):
    def test_online_then_offline(self):
        ingest_status("pico1", b"online", T0)
        device = Device.objects.get()
        self.assertTrue(device.online)
        self.assertEqual(device.status_changed_at, T0)

        ingest_status("pico1", b"offline", T0 + timedelta(hours=1))
        device.refresh_from_db()
        self.assertFalse(device.online)
        self.assertEqual(device.status_changed_at, T0 + timedelta(hours=1))

    def test_repeated_status_keeps_original_change_time(self):
        ingest_status("pico1", b"online", T0)
        ingest_status("pico1", b"online", T0 + timedelta(hours=1))
        self.assertEqual(Device.objects.get().status_changed_at, T0)

    def test_unknown_status_is_rejected(self):
        with self.assertRaises(PayloadError):
            ingest_status("pico1", b"sleeping", T0)


@override_settings(HISTORY_RETENTION_DAYS=30, HISTORY_INTERVAL_SECONDS=60)
class PruneTests(TestCase):
    def test_deletes_only_readings_older_than_retention(self):
        ingest_readings("pico1", payload(sensor()), T0 - timedelta(days=31))
        ingest_readings("pico1", payload(sensor()), T0 - timedelta(days=29))

        self.assertEqual(prune_history(T0), 1)
        self.assertEqual(Reading.objects.count(), 1)


class ChartTests(TestCase):
    start = T0
    end = T0 + timedelta(days=7)

    def test_empty_history_has_no_line(self):
        self.assertEqual(charts.line_path([], self.start, self.end), "")

    def test_points_map_time_to_x_and_moisture_to_y(self):
        path = charts.line_path(
            [(self.start, 20.0), (self.start + timedelta(hours=1), 25.0), (self.end, 100.0)],
            self.start, self.end, max_gap=timedelta(days=7),
        )
        self.assertEqual(path, "M0.0,80.0 L2.0,75.0 L336.0,0.0")

    def test_long_gap_starts_a_new_segment(self):
        path = charts.line_path(
            [(self.start, 50.0), (self.start + timedelta(hours=1), 50.0),
             (self.start + timedelta(hours=5), 50.0)],
            self.start, self.end, max_gap=timedelta(hours=2),
        )
        self.assertEqual(path, "M0.0,50.0 L2.0,50.0 M10.0,50.0")

    def test_values_are_clamped_to_the_chart(self):
        path = charts.line_path([(self.start - timedelta(hours=1), 120.0)], self.start, self.end)
        self.assertEqual(path, "M0.0,0.0")

    def test_thresholds(self):
        self.assertEqual(charts.thresholds(30.0, 55.0), {"min_y": 70.0, "band_y": 45.0, "band_h": 25.0})
        self.assertIsNone(charts.thresholds(None, 55.0))


@override_settings(STALE_AFTER_SECONDS=120, HISTORY_INTERVAL_SECONDS=60)
class DashboardViewTests(TestCase):
    def test_empty_state(self):
        response = self.client.get(reverse("dashboard"))
        self.assertContains(response, "Waiting for the first reading")

    def test_card_shows_reading_thresholds_and_status(self):
        now = timezone.now()
        ingest_readings("pico1", payload(sensor(pct=28.4, v=2.421, min_pct=30, target_pct=55)), now)
        Plant.objects.update(name="Fiddle Leaf Fig")

        response = self.client.get(reverse("dashboard"))
        self.assertContains(response, "Fiddle Leaf Fig")
        self.assertContains(response, "28%")
        self.assertContains(response, "Sensor 2.42 V")
        self.assertContains(response, "Ideal 30&ndash;55%")
        self.assertContains(response, "Water below 30%")
        self.assertContains(response, '<span class="status status-dry">', html=False)
        # Gauge: ideal zone 30-55 %, marker at the current 28.4 %.
        self.assertContains(response, 'style="left: 30.0%; width: 25.0%"')
        self.assertContains(response, 'class="gauge-marker gauge-marker-dry" style="left: 28.4%"')
        self.assertContains(response, 'class="dot"')
        self.assertNotContains(response, "No reading for")

    def test_needs_water_plants_come_first(self):
        now = timezone.now()
        ingest_readings("pico1", payload(
            sensor("sensor0", needs_water=False), sensor("sensor1", needs_water=True)), now)
        Plant.objects.filter(sensor_id="sensor0").update(name="Aloe")
        Plant.objects.filter(sensor_id="sensor1").update(name="Zinnia")

        content = self.client.get(reverse("dashboard")).content.decode()
        self.assertLess(content.index("Zinnia"), content.index("Aloe"))

    def test_stale_plant_is_flagged_and_has_no_live_dot(self):
        ingest_readings("pico1", payload(sensor()), timezone.now() - timedelta(minutes=10))
        response = self.client.get(reverse("dashboard"))
        self.assertContains(response, "No reading for")
        self.assertNotContains(response, 'class="dot"')

    def test_offline_device_notice(self):
        ingest_readings("pico1", payload(sensor()), timezone.now())
        ingest_status("pico1", b"offline", timezone.now())
        self.assertContains(self.client.get(reverse("dashboard")), "pico1 is offline")

    def test_hidden_plants_are_not_shown(self):
        ingest_readings("pico1", payload(sensor()), timezone.now())
        Plant.objects.update(name="Old Fern", show_on_dashboard=False)
        self.assertNotContains(self.client.get(reverse("dashboard")), "Old Fern")

    def test_partial_returns_only_the_content(self):
        ingest_readings("pico1", payload(sensor()), timezone.now())
        response = self.client.get(reverse("dashboard"), {"partial": "1"})
        self.assertContains(response, "sensor0")
        self.assertNotContains(response, "<html")


# --- Photos -------------------------------------------------------------------
import shutil
import tempfile
from io import BytesIO

from django.contrib.auth.models import User
from django.core.files.uploadedfile import SimpleUploadedFile
from PIL import Image

from .photos import shrink_photo


def image_upload(size, fmt="JPEG", name="photo.jpg", orientation=None):
    img = Image.new("RGB", size, (40, 120, 60))
    buf = BytesIO()
    kwargs = {}
    if orientation:
        exif = Image.Exif()
        exif[0x0112] = orientation  # EXIF Orientation tag
        kwargs["exif"] = exif
    img.save(buf, fmt, **kwargs)
    return SimpleUploadedFile(name, buf.getvalue())


def size_of(file_obj):
    file_obj.seek(0)
    with Image.open(file_obj) as img:
        return img.size, img.format


class ShrinkPhotoTests(TestCase):
    def test_iphone_portrait_is_scaled_to_600x800_jpeg(self):
        result = shrink_photo(image_upload((3024, 4032)))
        self.assertEqual(size_of(result), ((600, 800), "JPEG"))
        self.assertEqual(result.name, "photo.jpg")

    def test_landscape_keeps_its_shape(self):
        result = shrink_photo(image_upload((4032, 3024)))
        self.assertEqual(size_of(result)[0], (600, 450))

    def test_small_photo_is_not_enlarged(self):
        result = shrink_photo(image_upload((300, 400)))
        self.assertEqual(size_of(result)[0], (300, 400))

    def test_exif_rotation_is_applied(self):
        # Stored sideways (landscape pixels) with "rotate 90" metadata, as phones do.
        result = shrink_photo(image_upload((400, 300), orientation=6))
        self.assertEqual(size_of(result)[0], (300, 400))

    def test_png_is_converted_to_jpeg(self):
        result = shrink_photo(image_upload((1200, 1600), fmt="PNG", name="IMG_0001.png"))
        self.assertEqual(size_of(result), ((600, 800), "JPEG"))
        self.assertEqual(result.name, "IMG_0001.jpg")


class AdminPhotoUploadTests(TestCase):
    def setUp(self):
        self.media = tempfile.mkdtemp()
        self.addCleanup(shutil.rmtree, self.media, ignore_errors=True)
        self.client.force_login(User.objects.create_superuser("admin", "", "pw"))
        ingest_readings("pico1", payload(sensor()), timezone.now())
        self.plant = Plant.objects.get()

    def test_uploaded_photo_is_stored_shrunk_and_shown_on_dashboard(self):
        with override_settings(MEDIA_ROOT=self.media):
            response = self.client.post(
                reverse("admin:plants_plant_change", args=[self.plant.pk]),
                {"name": "Dracaena", "show_on_dashboard": "on",
                 "photo": image_upload((3024, 4032), name="IMG_1234.jpg")},
            )
            self.assertEqual(response.status_code, 302)

            self.plant.refresh_from_db()
            self.assertEqual(self.plant.name, "Dracaena")
            self.assertEqual(size_of(self.plant.photo.open("rb"))[0], (600, 800))
            self.plant.photo.close()

            page = self.client.get(reverse("dashboard"))
            self.assertContains(page, f'src="{self.plant.photo.url}"')


class DashboardLayoutTests(TestCase):
    """Header, and the history graph living in the pop-up rather than the card."""

    def setUp(self):
        ingest_readings("pico1", payload(sensor()), timezone.now())

    def test_header_title(self):
        response = self.client.get(reverse("dashboard"))
        self.assertContains(response, "<title>Alex's Greenery</title>", html=False)
        self.assertContains(response, "<span>Alex's Greenery</span>", html=False)
        self.assertContains(response, 'class="leaf-left"')
        self.assertContains(response, 'class="leaf-right"')

    def test_graph_is_only_in_the_popup_template(self):
        content = self.client.get(reverse("dashboard")).content.decode()
        card_start = content.index('<article class="card"')
        template_start = content.index('<template class="card-history">', card_start)
        template_end = content.index("</template>", template_start)

        self.assertNotIn("<svg viewBox=\"0 0 336 100\"", content[card_start:template_start])
        self.assertIn("<svg viewBox=\"0 0 336 100\"", content[template_start:template_end])
        self.assertIn('class="dialog-close"', content[template_start:template_end])

    def test_card_is_keyboard_accessible_and_page_has_dialog(self):
        response = self.client.get(reverse("dashboard"))
        plant = Plant.objects.get()
        self.assertContains(response, f'data-plant="{plant.pk}"')
        self.assertContains(response, 'tabindex="0" role="button" aria-haspopup="dialog"')
        self.assertContains(response, '<dialog id="chart-dialog"')

    def test_partial_refresh_includes_popup_templates_but_not_the_dialog(self):
        response = self.client.get(reverse("dashboard"), {"partial": "1"})
        self.assertContains(response, '<template class="card-history">')
        self.assertNotContains(response, "<dialog")


class BucketAverageTests(TestCase):
    def test_averages_per_bucket_and_skips_empty_ones(self):
        bucket = timedelta(hours=1)
        points = [
            (T0 + timedelta(minutes=10), 20.0),
            (T0 + timedelta(minutes=50), 30.0),
            (T0 + timedelta(hours=3, minutes=5), 40.0),
        ]
        self.assertEqual(charts.bucket_average(points, T0, bucket), [
            (T0 + timedelta(minutes=30), 25.0),
            (T0 + timedelta(hours=3, minutes=30), 40.0),
        ])

    def test_empty(self):
        self.assertEqual(charts.bucket_average([], T0, timedelta(hours=1)), [])


@override_settings(STALE_AFTER_SECONDS=120, HISTORY_INTERVAL_SECONDS=60)
class RangeTests(TestCase):
    """1 day / 1 week / 1 month buttons in the pop-up."""

    def setUp(self):
        ingest_readings("pico1", payload(sensor()), timezone.now())
        self.plant = Plant.objects.get()

    def chart(self, range_key=None):
        params = {"range": range_key} if range_key else {}
        return self.client.get(reverse("plant_chart", args=[self.plant.pk]), params)

    def test_popup_has_range_buttons_and_no_hint_text(self):
        response = self.client.get(reverse("dashboard"))
        for key, label in (("day", "1 day"), ("week", "1 week"), ("month", "1 month")):
            self.assertContains(response, f'data-range="{key}"')
            self.assertContains(response, f">{label}</button>")
        self.assertContains(response, 'data-range="week" aria-pressed="true"')
        self.assertContains(response, f'data-chart-url="{reverse("plant_chart", args=[self.plant.pk])}"')
        self.assertNotContains(response, "7-day history")

    def test_each_range_renders_its_axis_label(self):
        for key, label in (("day", "1 day ago"), ("week", "1 week ago"), ("month", "1 month ago")):
            response = self.chart(key)
            self.assertContains(response, f"<span>{label}</span>")
            self.assertContains(response, 'viewBox="0 0 336 100"')
            self.assertNotContains(response, "<html")

    def test_default_range_is_week(self):
        self.assertContains(self.chart(), "<span>1 week ago</span>")

    def test_unknown_range_is_rejected(self):
        self.assertEqual(self.chart("year").status_code, 400)

    def test_hidden_or_missing_plant_is_404(self):
        self.assertEqual(self.client.get(reverse("plant_chart", args=[9999])).status_code, 404)
        Plant.objects.update(show_on_dashboard=False)
        self.assertEqual(self.chart("day").status_code, 404)

    def test_older_readings_only_show_in_the_month_view(self):
        # Pico has been off for a while: only readings from ~2-3 weeks ago.
        Plant.objects.update(last_reading_at=timezone.now() - timedelta(days=14))
        old = timezone.now() - timedelta(days=20)
        Reading.objects.all().delete()
        for i in range(6):
            Reading.objects.create(plant=self.plant, received_at=old + timedelta(hours=i),
                                   moisture_pct=35.0, voltage=2.0, needs_water=False)

        self.assertContains(self.chart("week"), "No readings in this period yet.")
        month = self.chart("month")
        self.assertNotContains(month, "No readings in this period yet.")
        self.assertContains(month, 'stroke="#2D7A4B"')

    def test_day_view_uses_raw_rows(self):
        now = timezone.now()
        Reading.objects.all().delete()
        for minutes in (200, 190, 180):
            Reading.objects.create(plant=self.plant, received_at=now - timedelta(minutes=minutes),
                                   moisture_pct=30.0, voltage=2.0, needs_water=False)
        self.assertContains(self.chart("day"), "<path d=\"M")


@override_settings(STALE_AFTER_SECONDS=120, HISTORY_INTERVAL_SECONDS=60)
class CardLayoutTests(TestCase):
    def test_happy_plant_has_green_status_and_no_voltage_on_card(self):
        ingest_readings("pico1", payload(sensor(pct=50, v=1.9, needs_water=False)), timezone.now())
        content = self.client.get(reverse("dashboard")).content.decode()
        card = content[content.index('<article class="card"'):content.index('<template class="card-history">')]
        self.assertIn("Doing well", card)
        self.assertIn('class="gauge-marker" style="left: 50.0%"', card)
        self.assertNotIn(" V", card)  # voltage only in the pop-up

    def test_gauge_values_are_clamped(self):
        ingest_readings("pico1", payload(sensor(pct=120, min_pct=-5, target_pct=150)), timezone.now())
        response = self.client.get(reverse("dashboard"))
        self.assertContains(response, 'style="left: 100.0%"')
        self.assertContains(response, 'style="left: 0.0%; width: 100.0%"')

    def test_graph_has_no_legend(self):
        ingest_readings("pico1", payload(sensor()), timezone.now())
        plant = Plant.objects.get()
        response = self.client.get(reverse("plant_chart", args=[plant.pk]), {"range": "week"})
        self.assertNotContains(response, "legend")
        self.assertNotContains(self.client.get(reverse("dashboard")), 'class="legend"')
