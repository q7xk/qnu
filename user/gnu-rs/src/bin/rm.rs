use std::env;
use std::fs;

fn main() {
    let args: Vec<String> = env::args().skip(1).collect();
    let recursive = args.iter().any(|a| a == "-r" || a == "-rf");
    for path in args.iter().filter(|a| !a.starts_with('-')) {
        let res = if recursive {
            fs::remove_dir_all(path).or_else(|_| fs::remove_file(path))
        } else {
            fs::remove_file(path)
        };
        if let Err(e) = res {
            eprintln!("rm: {}: {}", path, e);
        }
    }
}
