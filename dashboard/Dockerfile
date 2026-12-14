FROM python:3.12-slim

# PYTHONTZPATH empty: take time-zone rules only from the pip "tzdata" package
# (kept up to date, same on every machine).
ENV PYTHONDONTWRITEBYTECODE=1 \
    PYTHONUNBUFFERED=1 \
    DATA_DIR=/data \
    PYTHONTZPATH=

WORKDIR /app

COPY requirements.txt .
RUN pip install --no-cache-dir -r requirements.txt

COPY . .
RUN DJANGO_SECRET_KEY=collectstatic-only python manage.py collectstatic --noinput

# Run as an unprivileged user; /data (database + photos) is a named volume
# that inherits this ownership when Docker first creates it.
RUN useradd --create-home app && mkdir -p /data && chown app:app /data
USER app

EXPOSE 8000
CMD ["gunicorn", "config.wsgi:application", "--bind", "0.0.0.0:8000", "--workers", "2", "--access-logfile", "-"]
