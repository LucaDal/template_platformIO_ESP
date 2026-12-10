import os
import sys
Import("env")

sys.path.insert(0, env.subst("$PROJECT_DIR"))

from scripts.firmware_version import validate_firmware_version

firmware_version = validate_firmware_version(env.GetProjectOption("custom_firmware_version", ""))
env.Append(CPPDEFINES=[("FW_VERSION", env.StringifyMacro(firmware_version))])

# Includi anche i path del toolchain (molto importante per ESP32, AVR, ecc.)
env.Replace(COMPILATIONDB_INCLUDE_TOOLCHAIN=True)

# Metti compile_commands.json nella root del progetto
env.Replace(COMPILATIONDB_PATH=os.path.join("$PROJECT_DIR", "compile_commands.json"))


def record_ota_flash_size(source, target, env):
    from scripts.ota_size import write_flash_report
    write_flash_report(env)


if env.subst("$PIOPLATFORM") == "espressif8266" and env.GetProjectOption("upload_protocol", "") == "custom":
    env.AddPreAction("upload", record_ota_flash_size)

