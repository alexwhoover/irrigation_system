from django.conf import settings
from django.contrib import admin
from django.urls import path, re_path
from django.views.static import serve

from plants import views

urlpatterns = [
    path("", views.dashboard, name="dashboard"),
    path("plants/<int:pk>/chart/", views.plant_chart, name="plant_chart"),
    path("admin/", admin.site.urls),
    # Plant photos. Served by Django itself: fine for a home LAN dashboard
    # with a handful of small images, and avoids running a separate web server.
    re_path(r"^media/(?P<path>.*)$", serve, {"document_root": settings.MEDIA_ROOT}),
]

admin.site.site_header = "Alex's Greenery admin"
admin.site.site_title = "Alex's Greenery admin"
