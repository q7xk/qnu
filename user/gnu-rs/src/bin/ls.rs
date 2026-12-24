use std::env;
use std::fs;

fn main() {
    let path = env::args().nth(1).unwrap_or_else(|| ".".to_string());
    match fs::read_dir(&path) {
        Ok(entries) => {
            for entry in entries.flatten() {
                if let Some(name) = entry.file_name().to_str() {
                    println!("{}", name);
                }
            }
        }
        Err(e) => {
            eprintln!("ls: {}: {}", path, e);
            std::process::exit(1);
        }
    }
}
