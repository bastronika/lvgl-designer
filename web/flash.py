"""Tulis firmware siap pakai dan desain ke board; bagian yang sudah sama dilewati.

    python flash.py <port> <folder build PlatformIO> <desain.bin> <gambar.bin> [ukuran flash]

Dijalankan server.py dengan Python milik PlatformIO (butuh pyserial + esptool).
"""
import hashlib
import sys
import tempfile
from pathlib import Path

PAKET = Path.home() / ".platformio" / "packages"
sys.path[:0] = [str(PAKET / "tool-esptoolpy"), str(PAKET / "tool-esptoolpy" / "_contrib")]
import esptool  # noqa: E402

FLAG = ["--flash_mode", "dio", "--flash_freq", "80m", "--flash_size"]


def bagian_firmware(build, tmp, flash="16MB"):
    """(alamat, berkas) semua bagian firmware; dipakai juga aplikasi/siapkan.py."""
    # merge_bin menanam setelan flash ke bootloader, jadi MD5-nya sama dengan isi flash.
    boot = str(Path(tmp) / "boot.bin")
    esptool.main(["--chip", "esp32s3", "merge_bin", "-o", boot] + FLAG + [flash, "0x0", str(build / "bootloader.bin")])
    otadata = sorted(PAKET.glob("framework-arduinoespressif32*/tools/partitions/boot_app0.bin"))[0]
    return [(0x0, boot), (0x8000, str(build / "partitions.bin")), (0xE000, str(otadata)),
            (0x10000, str(build / "firmware.bin"))]


def main():
    port, build, desain, gambar = sys.argv[1], Path(sys.argv[2]), sys.argv[3], sys.argv[4]
    with tempfile.TemporaryDirectory() as tmp:
        bagian = bagian_firmware(build, tmp, *sys.argv[5:6]) + [(0x400000, desain), (0x480000, gambar)]
        esp = esptool.get_default_connected_device([port], port=port, connect_attempts=7, initial_baud=115200, chip="esp32s3")
        esp = esp.run_stub()
        esp.change_baud(460800)
        tulis = []
        for alamat, berkas in bagian:
            isi = Path(berkas).read_bytes()
            if esp.flash_md5sum(alamat, len(isi)) == hashlib.md5(isi).hexdigest():
                print("0x%06x sudah sama, dilewati" % alamat)
            else:
                tulis += [hex(alamat), berkas]
        if tulis:
            # --no-stub: stub sudah berjalan di atas, jangan dimuat dua kali.
            esptool.main(["--chip", "esp32s3", "--no-stub", "--after", "no_reset", "write_flash", "-z", "--flash_mode", "keep", "--flash_freq", "keep",
                          "--flash_size", "keep"] + tulis, esp)
        esp.hard_reset()
        print("Selesai.")


if __name__ == "__main__":
    main()
