use std::thread::sleep;
use std::time::Duration;
fn main() {
    let tree = [
        "        *        ",
        "       ***       ",
        "      *****      ",
        "     *******     ",
        "    *********    ",
        "   ***********   ",
        "  *************  ",
        " *************** ",
        "       |||       ",
        "       |||       ",
    ];
    for l in tree {
        println!("{}", l);
        sleep(Duration::from_millis(80));
    }
    let msg = "Qnu 0.2-christmas";
    for c in msg.chars() {
        print!("{}", c);
        use std::io::Write;
        let _ = std::io::stdout().flush();
        sleep(Duration::from_millis(60));
    }
    println!();
}
