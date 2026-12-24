use std::env;

fn main() {
    match env::current_dir() {
        Ok(dir) => println!("{}", dir.display()),
        Err(e) => {
            eprintln!("pwd: {}", e);
            std::process::exit(1);
        }
    }
}
