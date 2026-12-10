import argparse
import base64
import gzip
import json
import os
import sys
from pathlib import Path

from requests import RequestException, put

if __package__ in (None, ""):
    sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from scripts.firmware_version import embedded_firmware_version
from scripts.project_config import load_dotenv
from scripts.ota_size import report_upload_size

URL_UPLOAD = "https://{}/ota/firmware"
ENV_FILE_NAME = ".env"

ENV_EMAIL = "OTA_EMAIL"
ENV_PASSWORD = "OTA_PASSWORD"
ENV_DEVICE_TYPE = "OTA_DEVICE_TYPE"
ENV_SERVER = "OTA_SERVER_ADDRESS"


def get_ota_config():
    project_root = Path(__file__).resolve().parent.parent
    env_path = project_root / ENV_FILE_NAME
    dotenv_values = load_dotenv(env_path)
    email = os.environ.get(ENV_EMAIL)
    password = os.environ.get(ENV_PASSWORD)
    device_type_id = os.environ.get(ENV_DEVICE_TYPE)
    server = os.environ.get(ENV_SERVER)

    if not email:
        email = dotenv_values.get(ENV_EMAIL)
    if not password:
        password = dotenv_values.get(ENV_PASSWORD)
    if not device_type_id:
        device_type_id = dotenv_values.get(ENV_DEVICE_TYPE)
    if not server:
        server = dotenv_values.get(ENV_SERVER)

    if not email:
        raise ValueError(f"{ENV_EMAIL} non trovato in env o {env_path}")
    if not password:
        raise ValueError(f"{ENV_PASSWORD} non trovato in env o {env_path}")
    if not device_type_id:
        raise ValueError(f"{ENV_DEVICE_TYPE} non trovato in env o {env_path}")
    if not server:
        raise ValueError(f"{ENV_SERVER} non trovato in env o {env_path}")

    return server, device_type_id, email, password


def build_auth_header(email: str, password: str) -> str:
    credentials = f"{email}:{password}".encode("utf-8")
    return "Basic " + base64.b64encode(credentials).decode("ascii")


def build_headers(device_type_id: str, email: str, password: str) -> dict[str, str]:
    return {
        "Authorization": build_auth_header(email, password),
        "x-device-type-id": device_type_id,
    }


def start_upload(firmware_path, device_type_id, ip, email, password, compress=False):
    firmware = Path(firmware_path).read_bytes()
    version = embedded_firmware_version(firmware)
    print(f"Firmware version: {version}")
    original = firmware
    filename = Path(firmware_path).name
    if compress:
        firmware = gzip.compress(firmware, mtime=0)
        filename += ".gz"

    if not report_upload_size(firmware_path, original, firmware, compress):
        return False

    res = put(
        url=URL_UPLOAD.format(ip),
        headers=build_headers(device_type_id, email, password),
        data={'version': version},
        files={'file': (filename, firmware, 'application/octet-stream')},
        timeout=60,
    )
    if res.ok:
        result = json.loads(res.text)
        banner = "=" * 55
        print(f"\n{banner}")
        print("OTA UPDATE STATUS: SUCCESS")
        print(f"Message: {result}")
        print(f"{banner}\n")
        return True
    else:
        print("Error on updating: ", res.text)
        return False

def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("firmware_path")
    parser.add_argument("--gzip", action="store_true", dest="compress")
    args = parser.parse_args()
    try:
        ip, device_type_id, email, password = get_ota_config()
        print("executing script with: ", ip, device_type_id, flush=True)
        uploaded = start_upload(args.firmware_path, device_type_id, ip, email, password, args.compress)
        return 0 if uploaded else 1
    except (RequestException, OSError, ValueError) as error:
        print(f"OTA upload failed: {error}", file=sys.stderr)
        return 1


if __name__ == "__main__":
    raise SystemExit(main())
