use std::path::PathBuf;

fn main() {
    // The C++ core lives one directory up, outside src-tauri/, on purpose:
    // it has no idea Tauri exists and must stay that way so a future
    // desktop-native or iOS port can link it directly without carrying
    // any Rust/Tauri dependency along for the ride.
    let core_dir = PathBuf::from(env!("CARGO_MANIFEST_DIR"))
        .parent()
        .expect("src-tauri has a parent directory")
        .join("core");

    let mut build = cc::Build::new();
    build
        .cpp(true)
        .std("c++17")
        .include(core_dir.join("include"))
        .file(core_dir.join("src/core.cpp"))
        .file(core_dir.join("src/markdown_render.cpp"))
        .warnings(true);

    // Android NDK cross-compiles: the `cc` crate already reads
    // CARGO_CFG_TARGET_OS / target triple env vars Cargo sets for the
    // active `--target`, and the NDK toolchain itself comes from
    // ANDROID_NDK_HOME, which `cargo tauri android build` sets up before
    // invoking cargo — nothing extra to configure here.
    build.compile("arkdown_core");

    println!("cargo:rerun-if-changed={}", core_dir.join("src").display());
    println!(
        "cargo:rerun-if-changed={}",
        core_dir.join("include").display()
    );

    tauri_build::build();
}
