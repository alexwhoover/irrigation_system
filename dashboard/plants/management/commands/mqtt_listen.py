"""Subscribe to the Pico's MQTT topics and store what arrives.

Run as its own process/container: python manage.py mqtt_listen
Reconnects automatically if Mosquitto restarts.
"""
import logging
from datetime import timedelta

import paho.mqtt.client as mqtt
from django.conf import settings
from django.core.management.base import BaseCommand
from django.db import close_old_connections
from django.utils import timezone

from plants.ingest import PayloadError, ingest_readings, ingest_status, parse_topic, prune_history

logger = logging.getLogger("plants.mqtt_listen")

PRUNE_EVERY = timedelta(hours=1)


class Command(BaseCommand):
    help = "Listen for Pico readings on MQTT and save them to the database."

    def handle(self, *args, **options):
        self.next_prune = timezone.now()

        client = mqtt.Client(mqtt.CallbackAPIVersion.VERSION2, client_id="irrigation-dashboard")
        client.username_pw_set(settings.MQTT_USER, settings.MQTT_PASSWORD)
        client.on_connect = self.on_connect
        client.on_disconnect = self.on_disconnect
        client.on_message = self.on_message
        client.reconnect_delay_set(min_delay=1, max_delay=60)

        logger.info("Connecting to MQTT broker %s:%s as %s",
                    settings.MQTT_HOST, settings.MQTT_PORT, settings.MQTT_USER)
        client.connect_async(settings.MQTT_HOST, settings.MQTT_PORT, keepalive=60)
        client.loop_forever(retry_first_connection=True)

    def on_connect(self, client, userdata, flags, reason_code, properties):
        if reason_code.is_failure:
            logger.error("MQTT connection refused: %s", reason_code)
            return
        root = settings.MQTT_TOPIC_ROOT
        client.subscribe([(f"{root}/+/readings", 0), (f"{root}/+/status", 1)])
        logger.info("Connected; subscribed to %s/+/readings and %s/+/status", root, root)

    def on_disconnect(self, client, userdata, flags, reason_code, properties):
        logger.warning("Disconnected from MQTT broker (%s); will retry", reason_code)

    def on_message(self, client, userdata, msg):
        parsed = parse_topic(msg.topic)
        if parsed is None:
            return
        device_id, kind = parsed
        now = timezone.now()

        # Long-running process: drop DB connections that have gone stale.
        close_old_connections()
        try:
            if kind == "readings":
                ingest_readings(device_id, msg.payload, now)
            elif kind == "status":
                ingest_status(device_id, msg.payload, now)
                logger.info("%s is %s", device_id, msg.payload.decode(errors="replace"))
            if now >= self.next_prune:
                deleted = prune_history(now)
                if deleted:
                    logger.info("Pruned %d old readings", deleted)
                self.next_prune = now + PRUNE_EVERY
        except PayloadError as exc:
            logger.warning("Ignoring bad message on %s: %s", msg.topic, exc)
        except Exception:
            # Keep listening; one bad write shouldn't stop data collection.
            logger.exception("Failed to handle message on %s", msg.topic)
