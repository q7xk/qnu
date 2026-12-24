use std::env;
use std::fs::File;
use std::io::{self, Read, Write};

fn copy_stream<R: Read>(mut reader: R, stdout: &mut io::StdoutLock<'_>) -> io::Result<()> {
    let mut buf = [0u8; 4096];
    loop {
        let n = reader.read(&mut buf)?;
        if n == 0 {
            break;
        }
        stdout.write_all(&buf[..n])?;
    }
    Ok(())
}

fn main() {
    let args: Vec<String> = env::args().skip(1).collect();
    let stdout = io::stdout();
    let mut out = stdout.lock();

    if args.is_empty() {
        let stdin = io::stdin();
        let _ = copy_stream(stdin.lock(), &mut out);
        return;
    }

    for path in args {
        match File::open(&path) {
            Ok(f) => {
                let _ = copy_stream(f, &mut out);
            }
            Err(e) => {
                eprintln!("cat: {}: {}", path, e);
            }
        }
    }
}
