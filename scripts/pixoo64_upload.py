"""Serial installation on Pixoo 64 retains the Divoom bootloader and NVS."""
from pathlib import Path

from SCons.Script import COMMAND_LINE_TARGETS

Import("env")

# An erased OTA selector makes the stock bootloader start from the first slot.
build = Path(env.subst("$BUILD_DIR"))
build.mkdir(parents=True, exist_ok=True)
otadata = build / "otadata_erased.bin"
erased = bytes([0xFF]) * 0x2000
if not otadata.exists() or otadata.read_bytes() != erased:
    otadata.write_bytes(erased)

if "upload" in COMMAND_LINE_TARGETS:
    # The Arduino uploader normally replaces the bootloader and writes boot_app0
    # at 0xE000. On the Pixoo this would span part of otadata and all of phy_init.
    env.Replace(UPLOADCMD=(
        '"$PYTHONEXE" "$UPLOADER" --chip esp32 --port "$UPLOAD_PORT" --baud $UPLOAD_SPEED '
        'write_flash 0x8000 "$BUILD_DIR/partitions.bin" 0xD000 "$BUILD_DIR/otadata_erased.bin" '
        '0x10000 "$BUILD_DIR/${PROGNAME}.bin" 0x290000 "$BUILD_DIR/${PROGNAME}.bin"'
    ))
