use std::os::unix::process::CommandExt;

fn main() {
    let default_bin = format!("{}/../../bloodfetch", env!("CARGO_MANIFEST_DIR"));
    let bin = std::env::var("BLOODFETCH_BIN").unwrap_or(default_bin);
    let err = std::process::Command::new(&bin)
        .args(std::env::args_os().skip(1))
        .exec();
    eprintln!("exec {bin}: {err}");
    std::process::exit(127);
}
