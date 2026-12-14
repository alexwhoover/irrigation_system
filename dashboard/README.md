# My Plants dashboard

Django app for the Raspberry Pi 5. It listens for the Pico's MQTT readings and shows them at `http://<pi-ip>:8090`.

## Deploy on the Pi

```sh
git clone <this repo> ~/irrigation_system
cd ~/irrigation_system/dashboard
cp .env.example .env
nano .env                                  # set DJANGO_SECRET_KEY, MQTT_PASSWORD, TIME_ZONE
docker compose up -d --build
docker compose exec web python manage.py createsuperuser   # admin login
```

- Dashboard: `http://192.168.40.153:8090`
- Admin (name your plants, upload photos): `http://192.168.40.153:8090/admin/`

## Update after pulling changes

```sh
git pull
docker compose up -d --build
```

## Useful

```sh
docker compose ps                    # all services "running" (migrate exits after it finishes)
docker compose logs -f listener      # MQTT connection and incoming data
docker compose logs -f web           # page requests
```

Plants appear automatically when their sensor first reports. Data lives in the `irrigation_data` Docker volume.
