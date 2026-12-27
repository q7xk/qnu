use std::process::Command;
fn main() {
    let logo = "   ____  _   _ _   _ \n  / __ \\| | | | \\ | |\n | |  | | | | |  \\| |\n | |  | | | | | . ` |\n | |__| | |_| | |\\  |\n  \\___\\_\\\\___/|_| \\_|\n";
    let host = Command::new("hostname")
        .output()
        .map(|o| String::from_utf8_lossy(&o.stdout).trim().to_string())
        .unwrap_or_default();
    let info = [
        ("OS", "QNU 0.2-christmas"),
        ("Host", host.as_str()),
        ("Shell", "fish"),
    ];
    for line in logo.lines() {
        println!("{}", line);
    }
    for (k, v) in info {
        println!("{}: {}", k, v);
    }
}
