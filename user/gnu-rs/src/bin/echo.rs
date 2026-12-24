use std::env;

fn main() {
    let args: Vec<String> = env::args().skip(1).collect();
    let (no_newline, items) = match args.first().map(|s| s.as_str()) {
        Some("-n") => (true, &args[1..]),
        _ => (false, &args[..]),
    };
    print!("{}", items.join(" "));
    if !no_newline {
        println!();
    }
}
