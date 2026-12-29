use std::env;
use std::path::{Path, PathBuf};

fn env_is_true(name: &str) -> bool {
    matches!(
        env::var(name).ok().as_deref(),
        Some("1")
            | Some("true")
            | Some("TRUE")
            | Some("yes")
            | Some("YES")
            | Some("on")
            | Some("ON")
    )
}

fn has_static_lib(dir: &Path) -> bool {
    dir.join("libopenxml.a").is_file() || dir.join("openxml.lib").is_file()
}

fn has_shared_lib(dir: &Path) -> bool {
    dir.join("libopenxml.so").is_file()
        || dir.join("libopenxml.dylib").is_file()
        || dir.join("openxml.dll").is_file()
        || dir.join("openxml.dll.a").is_file()
}

fn candidate_lib_dirs(manifest_dir: &Path) -> Vec<PathBuf> {
    let mut dirs = Vec::new();
    if let Ok(lib_dir) = env::var("OPENXML_LIB_DIR") {
        if !lib_dir.is_empty() {
            dirs.push(PathBuf::from(lib_dir));
        }
        return dirs;
    }
    if let Ok(prefix) = env::var("OPENXML_INSTALL_PREFIX") {
        if !prefix.is_empty() {
            let p = PathBuf::from(prefix);
            dirs.push(p.join("lib"));
            dirs.push(p.join("lib64"));
            dirs.push(p.join("bin"));
        }
        return dirs;
    }
    if let Some(repo_root) = manifest_dir
        .parent()
        .and_then(Path::parent)
        .and_then(Path::parent)
    {
        for rel in [
            "build/engine",
            "build-dev/engine",
            "cmake-build-release-dll/engine",
            "cmake-build-v4-dll/engine",
            "install/lib",
            "install/lib64",
        ] {
            dirs.push(repo_root.join(rel));
        }
    }
    dirs
}

fn main() {
    for var in [
        "OPENXML_LIB_DIR",
        "OPENXML_INSTALL_PREFIX",
        "OPENXML_STATIC",
        "OPENXML_LINK_MODE",
        "OPENXML_STATIC_EXTRA_LIBS",
        "OPENXML_RPATH",
    ] {
        println!("cargo:rerun-if-env-changed={var}");
    }

    let manifest_dir = PathBuf::from(env::var("CARGO_MANIFEST_DIR").unwrap_or_default());
    if let Some(repo_root) = manifest_dir
        .parent()
        .and_then(Path::parent)
        .and_then(Path::parent)
    {
        let include_dir = repo_root.join("include");
        if include_dir.is_dir() {
            println!("cargo:include={}", include_dir.display());
        }
    }

    let candidates = candidate_lib_dirs(&manifest_dir);
    let lib_dir = candidates
        .iter()
        .find(|d| has_static_lib(d) || has_shared_lib(d))
        .cloned()
        .unwrap_or_else(|| {
            panic!(
                "Could not locate OpenXML-CPP C ABI library (`libopenxml.so`/`libopenxml.a`/`openxml.lib`). \
                 Set OPENXML_LIB_DIR or OPENXML_INSTALL_PREFIX. Searched: {candidates:?}"
            )
        });

    println!("cargo:rustc-link-search=native={}", lib_dir.display());
    println!("cargo:lib_dir={}", lib_dir.display());

    let explicit_mode = env::var("OPENXML_LINK_MODE")
        .ok()
        .map(|v| v.to_ascii_lowercase());
    let use_static = match explicit_mode.as_deref() {
        Some("static") => true,
        Some("dylib") | Some("shared") | Some("dynamic") => false,
        _ => {
            env_is_true("OPENXML_STATIC") || (has_static_lib(&lib_dir) && !has_shared_lib(&lib_dir))
        }
    };

    let target_os = env::var("CARGO_CFG_TARGET_OS").unwrap_or_default();
    if use_static {
        println!("cargo:rustc-link-lib=static=openxml");
        if let Ok(extra) = env::var("OPENXML_STATIC_EXTRA_LIBS") {
            for lib in extra.split(',').map(str::trim).filter(|s| !s.is_empty()) {
                println!("cargo:rustc-link-lib={lib}");
            }
        } else {
            match target_os.as_str() {
                "linux" => {
                    for lib in ["stdc++", "pugixml", "expat", "z"] {
                        println!("cargo:rustc-link-lib={lib}");
                    }
                }
                "macos" => {
                    for lib in ["c++", "pugixml", "expat", "z"] {
                        println!("cargo:rustc-link-lib={lib}");
                    }
                }
                "windows" => {
                    println!("cargo:rustc-link-lib=bcrypt");
                }
                _ => {}
            }
        }
    } else {
        println!("cargo:rustc-link-lib=dylib=openxml");
        if env_is_true("OPENXML_RPATH") && matches!(target_os.as_str(), "linux" | "macos") {
            println!("cargo:rustc-link-arg=-Wl,-rpath,{}", lib_dir.display());
        }
    }
}
