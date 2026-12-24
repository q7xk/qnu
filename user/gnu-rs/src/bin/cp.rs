use std::env;
use std::fs;

fn main() {
    let args: Vec<String> = env::args().skip(1).collect();
    if args.len() != 2 {
        eprintln!("usage: cp <src> <dst>");
        std::process::exit(1);
    }
    if let Err(e) = fs::copy(&args[0], &args[1]) {
        eprintln!("cp: {}: {}", args[0], e);
        std::process::exit(1);
    }
}
