from django.contrib import admin

from .models import Device, Plant, Reading


@admin.register(Device)
class DeviceAdmin(admin.ModelAdmin):
    list_display = ["device_id", "online", "status_changed_at", "last_seen_at"]
    readonly_fields = ["device_id", "online", "status_changed_at", "last_seen_at"]


@admin.register(Plant)
class PlantAdmin(admin.ModelAdmin):
    list_display = ["display_name", "device", "sensor_id", "moisture_pct", "needs_water",
                    "last_reading_at", "show_on_dashboard"]
    list_filter = ["device", "needs_water", "show_on_dashboard"]
    fieldsets = [
        (None, {"fields": ["name", "photo", "show_on_dashboard"]}),
        ("From the Pico", {"fields": ["device", "sensor_id", "plant_type", "moisture_pct", "voltage",
                                      "min_pct", "target_pct", "needs_water", "last_reading_at"]}),
    ]
    readonly_fields = ["device", "sensor_id", "plant_type", "moisture_pct", "voltage",
                       "min_pct", "target_pct", "needs_water", "last_reading_at"]

    def has_add_permission(self, request):
        return False  # plants are created when their sensor first reports


@admin.register(Reading)
class ReadingAdmin(admin.ModelAdmin):
    list_display = ["plant", "received_at", "moisture_pct", "voltage", "needs_water"]
    list_filter = ["plant"]
    date_hierarchy = "received_at"

    def has_add_permission(self, request):
        return False

    def has_change_permission(self, request, obj=None):
        return False
