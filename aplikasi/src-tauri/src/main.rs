#![cfg_attr(not(debug_assertions), windows_subsystem = "windows")]

mod berkas;
mod mcp;
mod papan;

use tauri::{Manager, WebviewUrl, WebviewWindowBuilder};

/// Simulator di jendela sendiri. Halamannya membaca proyek dari localStorage
/// yang sama dengan designer, jadi ikut berubah saat desain diedit.
#[tauri::command]
async fn buka_simulator(app: tauri::AppHandle, ver: String) -> Result<(), String> {
    if let Some(j) = app.get_webview_window("simulator") {
        return j.set_focus().map_err(|e| e.to_string());
    }
    let v = if ver == "8" { "8" } else { "9" };
    WebviewWindowBuilder::new(&app, "simulator", WebviewUrl::App(format!("mesin/{v}/index.html").into()))
        .title("Bastronika LVGL Designer · Simulator")
        .inner_size(840.0, 520.0)
        .build()
        .map(|_| ())
        .map_err(|e| e.to_string())
}

fn main() {
    // Dijalankan Claude Code sebagai server MCP: tanpa jendela, lihat mcp.rs.
    if std::env::args().nth(1).as_deref() == Some("mcp") {
        return mcp::server();
    }
    tauri::Builder::default()
        .plugin(tauri_plugin_dialog::init())
        .plugin(tauri_plugin_opener::init())
        .manage(berkas::Terbuka::default())
        .manage(papan::Sibuk::default())
        .manage(mcp::Jembatan::default())
        .invoke_handler(tauri::generate_handler![
            buka_simulator,
            berkas::buka_proyek,
            berkas::simpan_proyek,
            berkas::lupakan_berkas,
            berkas::ekspor_kode,
            papan::daftar_board,
            papan::unggah,
            mcp::mcp_siap,
            mcp::mcp_atur,
            mcp::mcp_jawab,
        ])
        .build(tauri::generate_context!())
        .expect("aplikasi gagal dijalankan")
        .run(|app, e| {
            if let tauri::RunEvent::Exit = e {
                mcp::matikan(app);
            }
        });
}
