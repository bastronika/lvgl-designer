//! Buka/simpan proyek dan ekspor kode. Halaman tidak pernah menyebut lokasi
//! berkas: lokasinya selalu dipilih pengguna lewat dialog dan diingat di sini.

use std::{fs, io, path::{Path, PathBuf}, sync::Mutex};

use serde::Serialize;
use tauri::{AppHandle, State};
use tauri_plugin_dialog::{DialogExt, MessageDialogButtons};

pub const MAKS_PROYEK: u64 = 16 << 20;

#[derive(Default)]
pub struct Terbuka(Mutex<Option<PathBuf>>);

#[derive(Serialize)]
pub struct Isi {
    nama: String,
    isi: String,
}

pub fn nama(p: &Path) -> String {
    p.file_name().unwrap_or_default().to_string_lossy().into_owned()
}

/// Tulis ke berkas sementara lalu ganti namanya, supaya proyek lama tidak
/// rusak bila penulisan terputus.
pub fn tulis(p: &Path, isi: &str) -> io::Result<()> {
    let mut sementara = p.as_os_str().to_owned();
    sementara.push(".tmp");
    fs::write(&sementara, isi)?;
    fs::rename(&sementara, p)
}

#[tauri::command]
pub async fn buka_proyek(app: AppHandle, terbuka: State<'_, Terbuka>) -> Result<Option<Isi>, String> {
    let Some(p) = app.dialog().file().add_filter("Proyek designer", &["json"]).blocking_pick_file() else {
        return Ok(None);
    };
    let p = p.into_path().map_err(|e| e.to_string())?;
    if fs::metadata(&p).map_err(|e| e.to_string())?.len() > MAKS_PROYEK {
        return Err("berkas terlalu besar".into());
    }
    let isi = fs::read_to_string(&p).map_err(|e| e.to_string())?;
    let isi = isi.trim_start_matches('\u{feff}').to_owned();
    let hasil = Isi { nama: nama(&p), isi };
    *terbuka.0.lock().unwrap() = Some(p);
    Ok(Some(hasil))
}

#[tauri::command]
pub fn lupakan_berkas(terbuka: State<'_, Terbuka>) {
    *terbuka.0.lock().unwrap() = None;
}

#[tauri::command]
pub async fn simpan_proyek(app: AppHandle, terbuka: State<'_, Terbuka>, isi: String, baru: bool) -> Result<Option<String>, String> {
    let lama = terbuka.0.lock().unwrap().clone();
    let p = match lama {
        Some(p) if !baru => p,
        _ => {
            let pilihan = app.dialog().file().add_filter("Proyek designer", &["json"]).set_file_name("desain.json").blocking_save_file();
            let Some(p) = pilihan else { return Ok(None) };
            p.into_path().map_err(|e| e.to_string())?
        }
    };
    tulis(&p, &isi).map_err(|e| e.to_string())?;
    let n = nama(&p);
    *terbuka.0.lock().unwrap() = Some(p);
    Ok(Some(n))
}

pub const BERKAS_KODE: [&str; 8] = ["ui.c", "ui.h", "ui_gambar.c", "ui_hubungan.c", "ui_hubungan.h", "ui_io.cpp", "ui_efek.c", "ui_efek.h"];

#[tauri::command]
pub async fn ekspor_kode(app: AppHandle, berkas: Vec<(String, String)>) -> Result<Option<String>, String> {
    if let Some((n, _)) = berkas.iter().find(|b| !BERKAS_KODE.contains(&b.0.as_str())) {
        return Err(format!("nama berkas tidak dikenal: {n}"));
    }
    let Some(d) = app.dialog().file().blocking_pick_folder() else { return Ok(None) };
    let d = d.into_path().map_err(|e| e.to_string())?;
    let ada: Vec<_> = berkas.iter().map(|b| b.0.as_str()).filter(|n| d.join(n).exists()).collect();
    if !ada.is_empty() {
        let ya = app
            .dialog()
            .message(format!("{} sudah ada di {}. Timpa?", ada.join(", "), d.display()))
            .title("Simpan kode")
            .buttons(MessageDialogButtons::OkCancelCustom("Timpa".into(), "Batal".into()))
            .blocking_show();
        if !ya {
            return Ok(None);
        }
    }
    for (n, isi) in &berkas {
        tulis(&d.join(n), isi).map_err(|e| format!("{n}: {e}"))?;
    }
    Ok(Some(d.display().to_string()))
}

#[cfg(test)]
mod uji {
    use super::*;

    #[test]
    fn tulis_menimpa_tanpa_sisa() {
        let d = std::env::temp_dir().join(format!("bastronika-uji-{}", std::process::id()));
        fs::create_dir_all(&d).unwrap();
        let p = d.join("a.json");
        tulis(&p, "satu").unwrap();
        tulis(&p, "dua").unwrap();
        assert_eq!(fs::read_to_string(&p).unwrap(), "dua");
        assert_eq!(fs::read_dir(&d).unwrap().count(), 1);
        fs::remove_dir_all(&d).unwrap();
    }
}
