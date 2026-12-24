use std::env;
use std::fs::File;
use std::io::{self, Read};

fn count_reader<R: Read>(mut r: R) -> io::Result<(usize, usize, usize)> {
    let mut buf = Vec::new();
    r.read_to_end(&mut buf)?;
    let lines = buf.iter().filter(|&&b| b == b'\n').count();
    let words = buf.split(|b| b.is_ascii_whitespace()).filter(|s| !s.is_empty()).count();
    Ok((lines, words, buf.len()))
}

fn main() {
    let args: Vec<String> = env::args().skip(1).collect();
    if args.is_empty() {
        if let Ok((l, w, b)) = count_reader(io::stdin().lock()) {
            println!("{} {} {}", l, w, b);
        }
        return;
    }
    for path in args {
        match File::open(&path) {
            Ok(f) => {
                if let Ok((l, w, b)) = count_reader(f) {
                    println!("{} {} {} {}", l, w, b, path);
                }
            }
            Err(e) => eprintln!("wc: {}: {}", path, e),
        }
    }
}
