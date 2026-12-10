import re


VERSION_PATTERN = rb"(?:0|[1-9][0-9]*)\.(?:0|[1-9][0-9]*)\.(?:0|[1-9][0-9]*)"
VERSION_PREFIX = b"ESPOTA_FW_VERSION="


def validate_firmware_version(version: str) -> str:
    if not re.fullmatch(VERSION_PATTERN, version.encode("utf-8")) or version == "0.0.0":
        raise ValueError("Set custom_firmware_version to MAJOR.MINOR.PATCH with a version above 0.0.0")
    return version


def embedded_firmware_version(firmware: bytes) -> str:
    # Match the NUL-terminated version record used by SimpleOTA.
    versions = re.findall(VERSION_PREFIX + b"(" + VERSION_PATTERN + rb")\x00", firmware)
    if len(versions) != 1:
        raise ValueError("Expected one embedded firmware version. Build the firmware before uploading.")
    return validate_firmware_version(versions[0].decode("ascii"))
