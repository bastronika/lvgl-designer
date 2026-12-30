fn main() {
    // Perintah yang didaftarkan di sini hanya bisa dipanggil jendela yang diberi izin di capabilities/.
    let perintah = tauri_build::AppManifest::new().commands(&[
        "buka_simulator", "buka_proyek", "simpan_proyek", "lupakan_berkas", "ekspor_kode", "daftar_board", "unggah",
    ]);
    tauri_build::try_build(tauri_build::Attributes::new().app_manifest(perintah)).unwrap();
}
