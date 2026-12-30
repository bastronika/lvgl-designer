//! Deteksi board dan penulisan firmware + desain lewat USB.

use std::{collections::BTreeMap, sync::atomic::{AtomicBool, Ordering}};

use espflash::{
    connection::{Connection, ResetAfterOperation, ResetBeforeOperation},
    flasher::Flasher,
    image_format::Segment,
    target::{Chip, ProgressCallbacks},
};
use serde::{Deserialize, Serialize};
use serialport::{SerialPortType, UsbPortInfo};
use tauri::{ipc::Channel, State};

/// Letak bagian di flash; sama dengan firmware/*/partisi-mesin.csv dan web/flash.py.
const ALAMAT_DESAIN: u32 = 0x40_0000;
const MAKS_DESAIN: usize = 0x20_0000 - 16;

macro_rules! firmware {
    ($papan:literal) => {
        ($papan, [
            (0x0, "bootloader", include_bytes!(concat!("../../bahan/", $papan, "/boot.bin")) as &[u8]),
            (0x8000, "partisi", include_bytes!(concat!("../../bahan/", $papan, "/partisi.bin")) as &[u8]),
            (0xE000, "otadata", include_bytes!(concat!("../../bahan/", $papan, "/otadata.bin")) as &[u8]),
            (0x1_0000, "firmware", include_bytes!(concat!("../../bahan/", $papan, "/firmware.bin")) as &[u8]),
        ])
    };
}

type Bagian = (u32, &'static str, &'static [u8]);
const FIRMWARE: &[(&str, [Bagian; 4])] = &[firmware!("esp32s3-800x480")];
const PAPAN: &str = include_str!("../../../firmware/papan.json");

#[derive(Default)]
pub struct Sibuk(AtomicBool);

#[derive(Serialize, Deserialize, Clone)]
pub struct Papan {
    nama: String,
    ver: String,
    w: u32,
    h: u32,
}

#[derive(Serialize)]
pub struct Port {
    port: String,
    nama: String,
}

#[derive(Serialize)]
pub struct Daftar {
    pio: bool, // halaman yang sama dipakai versi web, yang butuh PlatformIO
    papan: BTreeMap<String, Papan>,
    port: Vec<Port>,
}

#[derive(Serialize, Default, Clone)]
pub struct Kabar {
    tahap: Option<String>,
    persen: Option<u32>,
    log: Option<String>,
}

fn daftar_papan() -> BTreeMap<String, Papan> {
    serde_json::from_str(PAPAN).expect("papan.json rusak")
}

fn port_usb() -> Result<Vec<(String, UsbPortInfo)>, String> {
    let semua = serialport::available_ports().map_err(|e| e.to_string())?;
    Ok(semua
        .into_iter()
        // macOS mendaftarkan tiap board dua kali; yang dipakai /dev/cu.*
        .filter(|p| !p.port_name.starts_with("/dev/tty."))
        .filter_map(|p| match p.port_type {
            SerialPortType::UsbPort(u) => Some((p.port_name, u)),
            _ => None,
        })
        .collect())
}

#[tauri::command]
pub async fn daftar_board() -> Result<Daftar, String> {
    let port = port_usb()?
        .into_iter()
        .map(|(port, u)| {
            let n = u.product.unwrap_or_else(|| "USB serial".into());
            let nama = if n.contains(&port) { n } else { format!("{n} ({port})") };
            Port { port, nama }
        })
        .collect();
    Ok(Daftar { pio: true, papan: daftar_papan(), port })
}

/// Desain dengan kepala 16 byte yang dibaca main_mesin.cpp.
fn bungkus(desain: &[u8]) -> Vec<u8> {
    let mut b = Vec::with_capacity(desain.len() + 16);
    b.extend(b"DSMD");
    b.extend(1u32.to_le_bytes());
    b.extend((desain.len() as u32).to_le_bytes());
    b.extend(crc32fast::hash(desain).to_le_bytes());
    b.extend(desain);
    b
}

fn periksa(papan: &Papan, desain: &str) -> Result<(), String> {
    #[derive(Deserialize)]
    struct Kepala {
        ver: String,
        w: u32,
        h: u32,
    }
    let k: Kepala = serde_json::from_str(desain).map_err(|e| format!("desain tidak terbaca: {e}"))?;
    if (&k.ver, k.w, k.h) != (&papan.ver, papan.w, papan.h) {
        return Err(format!("Desain harus LVGL v{} ukuran {}×{} untuk board ini.", papan.ver, papan.w, papan.h));
    }
    if desain.len() > MAKS_DESAIN {
        return Err("Desain terlalu besar untuk board ini.".into());
    }
    Ok(())
}

struct Kemajuan<'a> {
    kanal: &'a Channel<Kabar>,
    /// Nama bagian sesuai urutan penulisan; init() tidak dipanggil untuk bagian yang dilewati.
    nama: Vec<&'static str>,
    ke: usize,
    total: usize,
    persen: u32,
}

impl ProgressCallbacks for Kemajuan<'_> {
    fn init(&mut self, _addr: u32, total: usize) {
        self.total = total.max(1);
        self.persen = 0;
        let _ = self.kanal.send(Kabar { tahap: Some(format!("Menulis {}", self.nama[self.ke])), persen: Some(0), log: None });
    }
    fn update(&mut self, current: usize) {
        let p = (current * 100 / self.total) as u32;
        if p != self.persen {
            self.persen = p;
            let _ = self.kanal.send(Kabar { persen: Some(p), ..Default::default() });
        }
    }
    fn verifying(&mut self) {
        let _ = self.kanal.send(Kabar { tahap: Some(format!("Memeriksa {}", self.nama[self.ke])), ..Default::default() });
    }
    fn finish(&mut self, skipped: bool) {
        let hasil = if skipped { "sudah sama, dilewati" } else { "ditulis dan cocok" };
        let _ = self.kanal.send(Kabar { log: Some(format!("{}: {hasil}", self.nama[self.ke])), ..Default::default() });
        self.ke = (self.ke + 1).min(self.nama.len() - 1);
    }
}

pub fn tulis(id: &str, port: &str, desain: &str, kanal: &Channel<Kabar>) -> Result<(), String> {
    let papan = daftar_papan().remove(id).ok_or("Board tidak dikenal.")?;
    let (_, bagian) = FIRMWARE.iter().find(|f| f.0 == id).ok_or("Firmware board ini tidak ada.")?;
    periksa(&papan, desain)?;
    let (_, info) = port_usb()?
        .into_iter()
        .find(|p| p.0 == port)
        .ok_or_else(|| format!("Port {port} tidak ditemukan. Periksa kabel USB."))?;

    let _ = kanal.send(Kabar { tahap: Some(format!("Menghubungi board di {port}")), ..Default::default() });
    let serial = serialport::new(port, 115_200)
        .flow_control(serialport::FlowControl::None)
        .open_native()
        .map_err(|e| {
            let saran = if cfg!(target_os = "linux") { " atau pengguna belum masuk grup dialout" } else { "" };
            format!("Port {port} tidak bisa dibuka; mungkin sedang dipakai program lain{saran}. ({e})")
        })?;
    let koneksi = Connection::new(serial, info, ResetAfterOperation::HardReset, ResetBeforeOperation::DefaultReset, 115_200);
    // verify = periksa MD5 setelah menulis, skip = lewati bagian yang MD5-nya sudah sama.
    let mut f = Flasher::connect(koneksi, true, true, true, Some(Chip::Esp32s3), Some(460_800))
        .map_err(|e| format!("Board tidak merespons sebagai ESP32-S3. ({e})"))?;

    let data = bungkus(desain.as_bytes());
    let mut segmen: Vec<Segment> = bagian.iter().map(|b| Segment::new(b.0, b.2)).collect();
    segmen.push(Segment::new(ALAMAT_DESAIN, &data));
    let mut nama: Vec<_> = bagian.iter().map(|b| b.1).collect();
    nama.push("desain");
    let mut k = Kemajuan { kanal, nama, ke: 0, total: 1, persen: 0 };
    f.write_bins_to_flash(&segmen, &mut k).map_err(|e| format!("Penulisan gagal: {e}"))?;
    f.connection().reset().map_err(|e| format!("Tertulis, tetapi board tidak bisa di-reset: {e}"))
}

#[tauri::command]
pub async fn unggah(sibuk: State<'_, Sibuk>, papan: String, port: String, desain: String, kanal: Channel<Kabar>) -> Result<(), String> {
    if sibuk.0.swap(true, Ordering::SeqCst) {
        return Err("Upload lain masih berjalan.".into());
    }
    let hasil = tauri::async_runtime::spawn_blocking(move || tulis(&papan, &port, &desain, &kanal)).await;
    sibuk.0.store(false, Ordering::SeqCst);
    hasil.map_err(|e| e.to_string())?
}

#[cfg(test)]
mod uji {
    use super::*;

    #[test]
    fn setiap_papan_punya_firmware() {
        for id in daftar_papan().keys() {
            let f = FIRMWARE.iter().find(|f| f.0 == id).expect(id);
            assert_eq!(f.1[3].2[0], 0xE9, "bukan image ESP");
            assert!(f.1[3].2.len() < (ALAMAT_DESAIN - 0x1_0000) as usize);
        }
    }

    #[test]
    fn kepala_desain() {
        let b = bungkus(b"123456789");
        assert_eq!(&b[..12], b"DSMD\x01\0\0\0\x09\0\0\0");
        assert_eq!(b[12..16], 0xCBF4_3926u32.to_le_bytes()); // nilai uji baku CRC-32
    }

    #[test]
    fn ukuran_salah_ditolak() {
        let p = daftar_papan().remove("esp32s3-800x480").unwrap();
        assert!(periksa(&p, r#"{"ver":"9","w":800,"h":480}"#).is_ok());
        assert!(periksa(&p, r#"{"ver":"9","w":480,"h":320}"#).is_err());
        assert!(periksa(&p, r#"{"ver":"8","w":800,"h":480}"#).is_err());
        assert!(periksa(&p, "{").is_err());
    }

    /// Menulis ke board sungguhan: DSM_PORT=COM8 DSM_DESAIN=desain.json cargo test -- --ignored
    #[test]
    #[ignore]
    fn unggah_ke_board() {
        let desain = std::fs::read_to_string(std::env::var("DSM_DESAIN").unwrap()).unwrap();
        let kanal = Channel::new(|b| {
            println!("{b:?}");
            Ok(())
        });
        tulis("esp32s3-800x480", &std::env::var("DSM_PORT").unwrap(), &desain, &kanal).unwrap();
    }
}
