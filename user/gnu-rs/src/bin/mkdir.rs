use std::env;
use std::fs;

fn main() {
    let args: Vec<String> = env::args().skip(1).collect();
    let parents = args.iter().any(|a| a == "-p");
    for path in args.iter().filter(|a| a.as_str() != "-p") {
        let res = if parents {
            fs::create_dir_all(path)
        } else {
            fs::create_dir(path)
        };
        if let Err(e) = res {
            eprintln!("mkdir: {}: {}", path, e);
        }
    }
}
