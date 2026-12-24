use std::env;
use std::fs::File;
use std::io::{self, BufRead, BufReader};

fn head_reader<R: BufRead>(reader: R, limit: usize) {
    for (i, line) in reader.lines().enumerate() {
        if i >= limit {
            break;
        }
        if let Ok(l) = line {
            println!("{}", l);
        }
    }
}

fn main() {
    let args: Vec<String> = env::args().skip(1).collect();
    let mut limit = 10usize;
    let mut files = Vec::new();
    let mut i = 0;
    while i < args.len() {
        if args[i] == "-n" && i + 1 < args.len() {
            if let Ok(n) = args[i + 1].parse::<usize>() {
                limit = n;
            }
            i += 2;
        } else {
            files.push(args[i].clone());
            i += 1;
        }
    }
    if files.is_empty() {
        head_reader(BufReader::new(io::stdin().lock()), limit);
    } else {
        for path in files {
            match File::open(&path) {
                Ok(f) => head_reader(BufReader::new(f), limit),
                Err(e) => eprintln!("head: {}: {}", path, e),
            }
        }
    }
}
