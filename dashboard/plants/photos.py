"""Prepare uploaded plant photos for the dashboard.

Phone photos are several MB with the rotation stored as EXIF metadata.
Uploads are turned upright and saved as small JPEGs so the dashboard loads
quickly on a phone. Cards show photos 120 px
wide, so MAX_SIZE leaves plenty of detail for high-DPI screens.
"""
from io import BytesIO
from pathlib import Path

from django.core.files.base import ContentFile
from PIL import Image, ImageOps

MAX_SIZE = (600, 800)  # fits a 3:4 portrait exactly; other shapes scale to fit
JPEG_QUALITY = 85


def shrink_photo(uploaded):
    """Return a ContentFile with an upright JPEG no larger than MAX_SIZE."""
    uploaded.seek(0)
    with Image.open(uploaded) as img:
        img = ImageOps.exif_transpose(img)  # apply the phone's rotation
        img = img.convert("RGB")  # JPEG has no alpha (e.g. PNG uploads)
        img.thumbnail(MAX_SIZE, Image.Resampling.LANCZOS)  # never enlarges
        out = BytesIO()
        img.save(out, "JPEG", quality=JPEG_QUALITY, optimize=True)
    name = Path(uploaded.name).stem + ".jpg"
    return ContentFile(out.getvalue(), name=name)
