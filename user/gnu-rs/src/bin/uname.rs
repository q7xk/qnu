use std::env;

fn main() {
    let all = env::args().skip(1).any(|a| a == "-a");
    if all {
        println!("QNU qnu 0.1 QNU 0.1 x86_64");
    } else {
        println!("QNU");
    }
}
